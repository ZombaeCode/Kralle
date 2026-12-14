// Retro Checkers - search.
//
// Negamax PVS, iterative deepening. Captures are compulsory, so the
// quiescence search is the main search itself carried on past the horizon
// while the side to move has a capture; a quiet position there is evaluated,
// except that one more ply is searched when the opponent threatens a
// capture (the position is not really quiet). (Not using up depth on a
// forced move is a switch, off: it lost 34 Elo in self-play.) Late quiet moves are searched one ply
// shallower first (LMR). Repetitions inside the search, and 80 plies without
// a man move or capture, score as draws.
#include "search.h"
#include "egdb.h"
#include "eval.h"
#include "nnue.h"
#include <math.h>
#include <atomic>
#include <vector>
#include <memory>
#include <thread>
#include <stdio.h>
#include <string.h>

volatile bool search_stop;

enum { UPPER = 1, LOWER = 2, EXACT = 3, INF = 32000, GAME_KEYS = 1024, NO_EVAL = -32001 };

// Shared by all search threads: the TT, the limits, the helpers' stop.
static TT* tt_;
static u32 t0_, hard_ms_;
static u64 max_nodes_;
static std::atomic<bool> abort_helpers_;
static int threads_ = 1;  // search_set_threads: lazy SMP helpers = threads_ - 1

// Each search thread's own state (lazy SMP: every thread searches the root,
// the TT carries what they find to each other), handed down the search as a
// reference: thread-local variables cost a lookup on every use (about 7% of
// the single-thread speed).
struct ST {
  bool is_main_ = true;
  u64 nodes_ = 0;
  int seldepth_ = 0;         // statistics for the info line: deepest ply,
  u64 ply_sum_ = 0, db_hits_ = 0;  // plies of all nodes, table answers
  u64 leaves_ = 0, leaf_ply_sum_ = 0;  // horizon evaluations and their plies
  bool stopped_ = false;
  int root_depth_ = 0;
  u64 keys_[GAME_KEYS + MAX_PLY + 2];  // game history then the search path
  int base_ = 0;                        // keys_ index of the root
  Move killers_[MAX_PLY][2];
  int history_[2][32][32];
  Move counter_[32][32];  // the quiet move that refuted the previous move
  int cont_[2][32][32][32];  // continuation history: [side][previous move's to][from][to]
  int eval_[MAX_PLY + 2];    // static evaluations along the path (NO_EVAL: not made)
  int corr_[2][16384];       // correction history: [side to move][men's structure], x 256
  int corr_side_[2][2][16384];  // ... and per colour: [side to move][whose men][their structure]
  Move excluded_[MAX_PLY + 2];  // singular test: the move left out at this ply
  // NNUE accumulators along the search path, made lazily: a node records its
  // parent and move; the accumulator is computed (from the parent's, made
  // first if need be) only when a position below needs an evaluation.
  NnueAcc acc_[MAX_PLY + 2];
  bool acc_ok_[MAX_PLY + 2];
  u8 forced_[MAX_PLY + 2];  // forced captures on the path to this ply (switch single 4)
  u8 capused_[MAX_PLY + 2];  // plies of capture-count extension spent on the path to this ply
  u8 crownused_[MAX_PLY + 2];  // plies of crowning extension spent on the path to this ply
  u8 qs_[MAX_PLY + 2];         // exchange offers made at the horizon on the path to this ply
  u64 qs_offers_ = 0;          // statistics: offers searched at the horizon
  const Position* acc_parent_[MAX_PLY + 2];
  Move acc_move_[MAX_PLY + 2];
  ST() {
    memset(keys_, 0, sizeof keys_);
    memset(killers_, 0, sizeof killers_);
    memset(history_, 0, sizeof history_);
    memset(counter_, 0, sizeof counter_);
    memset(cont_, 0, sizeof cont_);
    memset(eval_, 0, sizeof eval_);
    memset(corr_, 0, sizeof corr_);
    memset(corr_side_, 0, sizeof corr_side_);
    memset(excluded_, 0, sizeof excluded_);
    memset(acc_ok_, 0, sizeof acc_ok_);
  }
};
static ST main_st_;  // the main thread's: its history lives across searches

// ---------------------------------------------------------------- TT

static_assert(sizeof(TTEntry) * TT_WAYS <= 64, "a line of entries must fit a cache line");

void TT::init(void* mem, size_t bytes) {
  table = nullptr;
  mask = 0;
  size_t skip = mem ? size_t(-reinterpret_cast<intptr_t>(mem)) & 63 : 0;  // up to the next line boundary
  if (mem && bytes >= skip + 64) {
    table = reinterpret_cast<TTEntry*>(static_cast<char*>(mem) + skip);
    u32 n = 1;
    while (size_t(n) * 2 * 64 <= bytes - skip) n *= 2;
    mask = n - 1;
  }
  clear();
}

void TT::clear() {
  if (table) memset(table, 0, (size_t(mask) + 1) * 64);
  gen = 0;
}

// How full the hash table is, in thousandths, from its first few thousand
// entries: *fresh = written by the current search, *used = holding anything.
static void tt_fullness(int* fresh, int* used) {
  *fresh = *used = 0;
  if (!tt_ || !tt_->table) return;
  u32 lines = tt_->mask + 1 < 800 ? tt_->mask + 1 : 800;
  int f = 0, u = 0;
  for (u32 i = 0; i < lines; i++) {
    const TTEntry* b = tt_->line(i);
    for (int w = 0; w < TT_WAYS; w++) {
      if (!(b[w].flag_gen & 3)) continue;
      u++;
      f += (b[w].flag_gen >> 2) == tt_->gen;
    }
  }
  *fresh = int(1000ull * f / (lines * TT_WAYS));
  *used = int(1000ull * u / (lines * TT_WAYS));
}

static int to_tt(int s, int ply) { return s >= WIN_BOUND ? s + ply : s <= -WIN_BOUND ? s - ply : s; }
static int from_tt(int s, int ply) { return s >= WIN_BOUND ? s - ply : s <= -WIN_BOUND ? s + ply : s; }

// bucket (switch): a position may be in any of the TT_WAYS entries of its
// cache line; off: only the line's first entry (one slot per position).
static int S_BUCKET = 1;  // 4 unaligned ways were +11 over one slot (5 October)

// The entry holding key, or null.
static TTEntry* tt_probe(u64 key) {
  if (!tt_ || !tt_->table) return nullptr;
  u32 check = u32(key >> 32);
  TTEntry* b = tt_->line(key);
  if (!S_BUCKET) return b->check == check ? b : nullptr;
  for (int i = 0; i < TT_WAYS; i++)
    if (b[i].check == check && b[i].flag_gen & 3) return &b[i];
  return nullptr;
}

// Where key goes: its own entry if there is one, else the bucket's least
// valuable (empty, then older searches', then shallowest).
static TTEntry* tt_victim(u64 key) {
  TTEntry* b = tt_->line(key);
  if (!S_BUCKET) return b;
  u32 check = u32(key >> 32);
  TTEntry* worst = nullptr;
  int worst_v = 1 << 30;
  for (int i = 0; i < TT_WAYS; i++) {
    TTEntry& e = b[i];
    if (e.check == check && e.flag_gen & 3) return &e;
    int v = !(e.flag_gen & 3) ? -1000 : e.depth - ((e.flag_gen >> 2) == tt_->gen ? 0 : 64);
    if (v < worst_v) {
      worst_v = v;
      worst = &e;
    }
  }
  return worst;
}

static void tt_store(u64 key, int depth, int score, int flag, const Move& m, int ply) {
  TTEntry* e = tt_ && tt_->table ? tt_victim(key) : nullptr;
  if (!e) return;
  u32 check = u32(key >> 32);
  bool same = e->check == check;
  if (!same && (e->flag_gen >> 2) == tt_->gen && e->depth > depth + 2) return;  // keep deeper current work
  if (same && depth < e->depth - 2 && flag != EXACT) return;
  e->check = check;
  e->score = i16(to_tt(score, ply));
  e->depth = int8_t(depth < 0 ? 0 : depth);
  e->flag_gen = u8(flag | (tt_->gen << 2));
  if (!m.is_null() || !same) {
    e->from = m.from;
    e->to = m.to;
  }
}

// ---------------------------------------------------------------- search

void search_init(TT* tt) {
  tt_ = tt;
  search_new_game();
}

static void eval_cache_resize();

void search_new_game() {
  if (tt_) tt_->clear();
  eval_cache_resize();  // and cleared: another net may be in use now
  ST& st = main_st_;
  memset(st.killers_, 0, sizeof st.killers_);
  memset(st.history_, 0, sizeof st.history_);
  memset(st.counter_, 0, sizeof st.counter_);
  memset(st.cont_, 0, sizeof st.cont_);
  memset(st.corr_, 0, sizeof st.corr_);
  memset(st.corr_side_, 0, sizeof st.corr_side_);
}

static bool check_time(ST& st) {
  if (!st.is_main_) {
    if ((st.nodes_ & 1023) == 0 && abort_helpers_.load(std::memory_order_relaxed)) st.stopped_ = true;
    return st.stopped_;
  }
  if (max_nodes_ && st.nodes_ >= max_nodes_) st.stopped_ = true;
  if ((st.nodes_ & 1023) == 0 && (search_stop || (hard_ms_ && engine_now_ms() - t0_ >= hard_ms_))) st.stopped_ = true;
  return st.stopped_;
}

static bool opponent_threatens(const Position& pos) { return pos.can_capture(pos.stm ^ 1); }

// Order moves: TT move, captures (more pieces first), killers, history.
static void score_moves(ST& st, const Move* moves, int n, int* score, const Move& ttm, int ply, int stm,
                        const Move& counter = Move{0, 0, 0}, int prev_to = -1) {
  for (int i = 0; i < n; i++) {
    const Move& m = moves[i];
    if (m.from == ttm.from && m.to == ttm.to && !ttm.is_null()) score[i] = 1 << 30;
    else if (m.captures) score[i] = (1 << 28) + popcount(m.captures);
    else if (m == st.killers_[ply][0]) score[i] = 1 << 27;
    else if (m == st.killers_[ply][1]) score[i] = (1 << 27) - 1;
    else if (!counter.is_null() && m == counter) score[i] = (1 << 27) - 2;
    else score[i] = st.history_[stm][m.from][m.to] + (prev_to >= 0 ? st.cont_[stm][prev_to][m.from][m.to] : 0);
  }
}

static void pick(Move* moves, int* score, int i, int n) {
  int b = i;
  for (int j = i + 1; j < n; j++)
    if (score[j] > score[b]) b = j;
  if (b != i) {
    Move t = moves[i];
    moves[i] = moves[b];
    moves[b] = t;
    int s = score[i];
    score[i] = score[b];
    score[b] = s;
  }
}

bool search_use_egdb = true;

bool search_nnue_check;  // debug: compare every incremental accumulator with a fresh one
u64 search_nnue_mismatches;

static void acc_child(ST& st, int ply, const Position* parent, const Move& m) {
  st.acc_ok_[ply] = false;
  st.acc_parent_[ply] = parent;
  st.acc_move_[ply] = m;
}

static void acc_make(ST& st, int ply, const Position& pos) {
  if (st.acc_ok_[ply]) return;
  if (ply == 0) {
    nnue_refresh(pos, &st.acc_[0]);
  } else {
    acc_make(st, ply - 1, *st.acc_parent_[ply]);
    nnue_update(st.acc_[ply - 1], *st.acc_parent_[ply], st.acc_move_[ply], &st.acc_[ply]);
    if (search_nnue_check) {
      NnueAcc fresh;
      nnue_refresh(pos, &fresh);
      if (!nnue_acc_equal(fresh, st.acc_[ply])) search_nnue_mismatches++;
    }
  }
  st.acc_ok_[ply] = true;
}

// Evaluation cache (switch "evalcache" = log2 of its entries, 0 off): the
// net's score of a position seen before, by any thread - a hit saves the
// accumulator updates down to this node and the net's layers. An entry is
// the key's upper 48 bits with the score in the lower 16; a torn or stale
// one fails the key test.
static int S_EVALCACHE = 18;  // 2 MB: +4.3 +- 4.9 at 100 ms (the idea from CStal)
static std::vector<std::atomic<u64>> eval_cache_;

static void eval_cache_resize() {
  size_t want = S_EVALCACHE > 0 ? size_t(1) << (S_EVALCACHE > 26 ? 26 : S_EVALCACHE) : 0;
  if (eval_cache_.size() != want) eval_cache_ = std::vector<std::atomic<u64>>(want);
  for (auto& e : eval_cache_) e.store(0, std::memory_order_relaxed);
}

// The evaluation of the node at ply (pos is that node's position).
static int eval_at(ST& st, const Position& pos, int ply) {
  if (!eval_use_nnue || !nnue_ready()) return evaluate(pos);
  std::atomic<u64>* slot = nullptr;
  if (!eval_cache_.empty()) {
    slot = &eval_cache_[(pos.key >> 16) & (eval_cache_.size() - 1)];
    u64 e = slot->load(std::memory_order_relaxed);
    if (((e ^ pos.key) >> 16) == 0 && e) return int16_t(e & 0xFFFF);
  }
  acc_make(st, ply, pos);
  int v = nnue_evaluate_acc(st.acc_[ply], pos.stm, popcount(pos.pieces[0] | pos.pieces[1]));
  if (slot) slot->store((pos.key & ~u64(0xFFFF)) | u64(uint16_t(int16_t(v))), std::memory_order_relaxed);
  return v;
}

// The child's hash-table bucket and evaluation-cache slot, asked for as soon
// as its key is known: the child generates its moves before it looks at
// either, so they arrive meanwhile. (A profile on 10 October had 22% of the
// time waiting in tt_probe and 13% on the evaluation cache's load.)
static int S_PREFETCH = 2;  // 2: both cache lines of the hash bucket (+1 to +3% over 1; 12 October)
static inline void prefetch_node(u64 key) {
  if (!S_PREFETCH) return;
  if (tt_ && tt_->table) __builtin_prefetch(tt_->line(key));  // one cache line holds the whole bucket
  if (!eval_cache_.empty()) __builtin_prefetch(&eval_cache_[(key >> 16) & (eval_cache_.size() - 1)]);
}

// Search switches (self-play tests: setoption search NAME VALUE).
// single: a forced move costs no depth - off since round 3 (+34 Elo without it).
// single 2 (a capture that is the only move costs no depth): +3.3 +- 1.7 at
// 100 ms over 6,000 pairs, the second half on fresh openings (TR2, 11 October)
static int S_LMR = 2, S_THREAT = 1, S_SINGLE = 2, S_FULLTIME = 0;
// Pruning / reduction switches under test (0 = off):
//   rfp N    reverse futility: quiet non-PV node, depth <= 3, eval - N*depth >= beta -> eval
//   razor N  quiet non-PV node, depth <= 2, eval + N*depth <= alpha -> eval
//   lmp N    late-move pruning: quiet non-PV node, depth <= 3, skip moves from N + depth^2 on
//   lmr 2    logarithmic reductions ln(depth) ln(move) / (lmrdiv / 100)
//   asp N    aspiration window +-N at the root from depth 5
// Defaults from SPRTs with the NNUE (2026-10-04): rfp 60 + razor 120 + log LMR /1.5 together +49.
// Values from SPSA (spsa1, 5 October 2026: 15,000 iterations at 100k nodes on the
// 8-ply library): +12.9 at 200k nodes, +9.3 at 100 ms/move over 60 / 120 / 150 and
// ProbCut 60 at depth >= 5 reduced by 4, threat cap 8.
static int S_RFP = 43, S_RAZOR = 124, S_LMP = 0, S_LMRDIV = 160, S_ASP = 0;
//   counter 1   counter-move ordering (after the killers)
//   histred N   LMR: one ply less for history > N, one more for no history
//   probcut M   depth >= 5 non-PV: a 4-ply-shallower search clearing beta + M cuts
// probcut 60: +26.1 +- 16.5 (H1); counter -3.9, histred 500/2000 -31.6/-30.8 (H0).
static int S_COUNTER = 0, S_HISTRED = 0, S_PROBCUT = 29;
// More numbers for tuning (tools/spsa.py): the threat extension's cap beyond
// twice the root depth, ProbCut's minimum depth and reduction, the first
// move LMR reduces.
static int S_THREATCAP = 11, S_PCDEPTH = 9, S_PCRED = 6, S_LMRMOVE = 2;  // pcdepth 9: +3.9 +- 2.3 against Cake 1.89f at one second (TR2, 15 October)
// Time management (Limits::manage): stop at tmeasy % of the usual time when
// the best move has stood for tmstable iterations with a steady score, at
// 60 % normally, and go on to tmhard % (within the move's hard limit) when
// the move changed or the score fell by tmdrop.
static int S_TMEASY = 35, S_TMSTABLE = 5, S_TMDROP = 15, S_TMHARD = 120;
// Under test (0 = off):
//   iir D       no hash move at depth >= D (quiet node): search one ply shallower
//   improving 1 static evaluation up on two plies ago: reverse futility one ply bolder
//   conthist 1  quiet moves also ordered by how they did after the previous move
//   capext 1    a capture on the main line, or answering a capture, costs no depth
// iir 4 (a ply less at depth >= 4 where there is no hash move): +3.7 +- 2.4 against
// Cake 1.89f with 6-piece tables on both sides, 6,000 pairs, the second half on
// fresh openings where it gave +3.8 (TR2 Task 22, 12 October)
static int S_IIR = 4, S_IMPROVING = 0, S_CONTHIST = 0, S_CAPEXT = 0;
//   corr N      correction history: the static evaluation moved by up to N towards
//               what searches of positions with the same men have been returning
//   sing M      singular extension: depth >= 8, a hash move no other move comes
//               within M * depth / 8 of (half-depth search without it) gets a ply more
//   multicut 1  ... and if that search still beats beta, the node is cut
//   cutred 1    late-move reductions one ply deeper at expected cut nodes
static int S_CORR = 0, S_SING = 0, S_MULTICUT = 0, S_CUTRED = 0;
// Their numbers, for tuning (tools/spsa.py --group sing / corr):
//   singdepth D   least depth for the singular test (8)
//   singslack K   the hash entry must be within K plies of the node's depth (3)
//   singpct P     the test search's depth, as a percentage of depth - 1 (50)
//   corrrate R    the update's weight is min(depth + 1, R) / 256 (16)
//   corrdepth D   static scores are computed for it up to this depth (8) - its cost
//   corrclamp C   the largest error learnt from, hundredths of a man (256)
static int S_SINGDEPTH = 8, S_SINGSLACK = 3, S_SINGPCT = 50;
static int S_CORRRATE = 16, S_CORRDEPTH = 8, S_CORRCLAMP = 256;
//   corrside 1  with corr: two more tables, one per colour, each indexed by that
//               colour's men alone (1: added to the joint table; 2: instead of it)
static int S_CORRSIDE = 0;
// capcount (off): a capture is extended by the number of pieces it takes.
//   1: by pieces - 1 (a double jump is free, a triple gains a ply)
//   2: by pieces     (any capture is free, a double jump gains a ply)
//   3: by pieces, but only a capture that is the only move (single 2's rule
//      with a ply more for each further piece)
// caplimit: the explosion limit - at most this many plies of it on one path
// (and it stops at the threat extension's cap). The free forced capture
// (single 2) is not added on top: the larger of the two applies.
static int S_CAPCOUNT = 0, S_CAPLIMIT = 4;
// crownext (off): a man's move towards the crown costs no depth.
//   1: the move that crowns it
//   2: the move onto the row before the crowning row (about to crown)
//   3: both
// crownlimit: at most this many plies of it on one path (the explosion
// limit - in an ending several men may be running at once).
static int S_CROWNEXT = 0, S_CROWNLIMIT = 2;
// Horizon search (qs, off). Depth has run out and the side to move has no
// capture: today the position is evaluated (after one more ply if the
// opponent threatens a capture). With qs N the evaluation is only a floor
// ("stand pat"), and the side to move may also try an EXCHANGE OFFER - a
// quiet move after which the opponent must capture (an exchange, a
// sacrifice, a shot) - whose forced captures are then followed as usual. At
// most N offers on one line.
//   qsdelta D   offers are not tried when the evaluation is more than D below
//               alpha (an offer would have to win about that much)
//   qstable T   T more offers allowed when the position is within 2 pieces of
//               the endgame tables: follow exchanges into them
static int S_QS = 0, S_QSDELTA = 200, S_QSTABLE = 0;

static inline u32 corr_side_index(u32 men) { return (men * 0x9E3779B1u) >> 18; }

static inline u32 corr_index(const Position& pos) {
  return ((pos.men(BLACK) * 0x9E3779B1u) ^ (pos.men(WHITE) * 0x85EBCA6Bu)) >> 18;
}

// The static evaluation with the correction history applied.
static inline int corrected(const ST& st, const Position& pos, int ev) {
  if (!S_CORR || ev >= DB_BOUND || ev <= -DB_BOUND) return ev;
  int c = S_CORRSIDE == 2 ? 0 : st.corr_[pos.stm][corr_index(pos)];
  if (S_CORRSIDE)
    c += st.corr_side_[pos.stm][0][corr_side_index(pos.men(BLACK))] + st.corr_side_[pos.stm][1][corr_side_index(pos.men(WHITE))];
  c /= 256;
  return ev + (c > S_CORR ? S_CORR : c < -S_CORR ? -S_CORR : c);
}
static int8_t lmr_table_[64][64];
static int lmr_table_div_ = -1;

static void make_lmr_table() {
  if (lmr_table_div_ == S_LMRDIV) return;
  for (int d = 0; d < 64; d++)
    for (int m = 0; m < 64; m++)
      lmr_table_[d][m] = d && m ? int8_t(0.5 + log(double(d)) * log(double(m)) * 100.0 / S_LMRDIV) : 0;
  lmr_table_div_ = S_LMRDIV;
}

bool search_set_param(const char* name, int value) {
  int* p = !strcmp(name, "lmr") ? &S_LMR : !strcmp(name, "threat") ? &S_THREAT : !strcmp(name, "single") ? &S_SINGLE
           : !strcmp(name, "fulltime") ? &S_FULLTIME : !strcmp(name, "rfp") ? &S_RFP
           : !strcmp(name, "razor") ? &S_RAZOR : !strcmp(name, "lmp") ? &S_LMP
           : !strcmp(name, "lmrdiv") ? &S_LMRDIV : !strcmp(name, "asp") ? &S_ASP
           : !strcmp(name, "bucket") ? &S_BUCKET : !strcmp(name, "counter") ? &S_COUNTER
           : !strcmp(name, "histred") ? &S_HISTRED : !strcmp(name, "probcut") ? &S_PROBCUT
           : !strcmp(name, "threatcap") ? &S_THREATCAP : !strcmp(name, "pcdepth") ? &S_PCDEPTH
           : !strcmp(name, "pcred") ? &S_PCRED : !strcmp(name, "lmrmove") ? &S_LMRMOVE
           : !strcmp(name, "qs") ? &S_QS : !strcmp(name, "qsdelta") ? &S_QSDELTA
           : !strcmp(name, "qstable") ? &S_QSTABLE
           : !strcmp(name, "crownext") ? &S_CROWNEXT : !strcmp(name, "crownlimit") ? &S_CROWNLIMIT
           : !strcmp(name, "capcount") ? &S_CAPCOUNT : !strcmp(name, "caplimit") ? &S_CAPLIMIT
           : !strcmp(name, "prefetch") ? &S_PREFETCH : !strcmp(name, "evalcache") ? &S_EVALCACHE :!strcmp(name, "tmeasy") ? &S_TMEASY
           : !strcmp(name, "tmstable") ? &S_TMSTABLE : !strcmp(name, "tmdrop") ? &S_TMDROP
           : !strcmp(name, "tmhard") ? &S_TMHARD : !strcmp(name, "iir") ? &S_IIR
           : !strcmp(name, "improving") ? &S_IMPROVING : !strcmp(name, "conthist") ? &S_CONTHIST
           : !strcmp(name, "capext") ? &S_CAPEXT : !strcmp(name, "corr") ? &S_CORR
           : !strcmp(name, "sing") ? &S_SING : !strcmp(name, "multicut") ? &S_MULTICUT
           : !strcmp(name, "cutred") ? &S_CUTRED : !strcmp(name, "corrside") ? &S_CORRSIDE
           : !strcmp(name, "singdepth") ? &S_SINGDEPTH : !strcmp(name, "singslack") ? &S_SINGSLACK
           : !strcmp(name, "singpct") ? &S_SINGPCT : !strcmp(name, "corrrate") ? &S_CORRRATE
           : !strcmp(name, "corrdepth") ? &S_CORRDEPTH : !strcmp(name, "corrclamp") ? &S_CORRCLAMP : nullptr;
  if (p) *p = value;
  if (p == &S_EVALCACHE) eval_cache_resize();
  return p != nullptr;
}

static int db_score(const Position& pos, int r, int d, int ply) {
  if (r == EG_DRAW) return 0;
  int s;
  if (d >= 0) {
    s = DB_WIN - d - ply;
  } else {  // won, distance unknown: the winner's progress decides
    int winner = r == EG_WIN ? pos.stm : pos.stm ^ 1;
    s = DB_WIN - DB_WDL_GAP + win_progress(pos, winner) - ply;
  }
  return r == EG_WIN ? s : -s;
}

static int pvs(ST& st, const Position& pos, int alpha, int beta, int depth, int ply, int rev, bool pv_node,
               bool cut_node = false);

// The horizon search of a position where the side to move has no capture
// (switch qs): its evaluation, or better if an exchange offer does better.
// moves: its legal moves (all quiet). stand: its evaluation.
static int quiesce(ST& st, const Position& pos, const Move* moves, int n, int stand, int alpha, int beta, int ply,
                   int rev) {
  int best = stand;
  if (best >= beta) return best;
  if (best + S_QSDELTA <= alpha) return best;
  if (best > alpha) alpha = best;
  const int made = ply > 0 ? st.qs_[ply] : 0;
  int budget = S_QS;
  if (S_QSTABLE && popcount(pos.pieces[0] | pos.pieces[1]) <= egdb_max_pieces() + 2) budget += S_QSTABLE;
  if (made >= budget || ply >= MAX_PLY - 2) return best;
  for (int i = 0; i < n; i++) {
    const Move& m = moves[i];
    Position c = pos;
    int r2 = c.make(m) ? 0 : rev + 1;
    if (!c.has_capture()) continue;  // not an offer: the opponent need not take anything
    prefetch_node(c.key);
    acc_child(st, ply + 1, &pos, m);
    st.qs_[ply + 1] = u8(made + 1);
    st.forced_[ply + 1] = ply > 0 ? st.forced_[ply] : 0;
    st.capused_[ply + 1] = ply > 0 ? st.capused_[ply] : 0;
    st.crownused_[ply + 1] = ply > 0 ? st.crownused_[ply] : 0;
    st.qs_offers_++;
    int s = -pvs(st, c, -beta, -alpha, -1, ply + 1, r2, false, false);
    if (st.stopped_) return 0;
    if (s > best) {
      best = s;
      if (s > alpha) {
        alpha = s;
        if (alpha >= beta) break;
      }
    }
  }
  return best;
}

static int pvs(ST& st, const Position& pos, int alpha, int beta, int depth, int ply, int rev, bool pv_node,
               bool cut_node) {
  st.nodes_++;
  st.ply_sum_ += u64(ply);
  if (ply > st.seldepth_) st.seldepth_ = ply;
  if (check_time(st)) return 0;
  if (rev >= 80) return 0;
  int idx = st.base_ + ply;
  for (int i = idx - 2; i >= 0 && i >= idx - rev; i -= 2)
    if (st.keys_[i] == pos.key) return 0;
  st.keys_[idx] = pos.key;
  st.eval_[ply] = NO_EVAL;
  // Endgame database: a draw or a distance ends the search here. A win
  // without a distance only replaces the evaluation at the horizon - the
  // search above it must still see the loser steering into a repetition
  // and find the winner's way to convert.
  bool db_leaf = false;
  int db_value = 0;
  if (search_use_egdb && popcount(pos.pieces[0] | pos.pieces[1]) <= egdb_max_pieces()) {
    int d, r = egdb_probe(pos, &d);
    if (r != EG_NONE) {
      st.db_hits_++;
      db_value = db_score(pos, r, d, ply);
      if (r == EG_DRAW || d >= 0) return db_value;
      db_leaf = true;
    }
  }
  if (ply >= MAX_PLY - 1) return db_leaf ? db_value : corrected(st, pos, eval_at(st, pos, ply));

  // mate distance pruning
  if (alpha < -(WIN - ply)) alpha = -(WIN - ply);
  if (beta > WIN - ply - 1) beta = WIN - ply - 1;
  if (alpha >= beta) return alpha;

  Move moves[MAX_MOVES];
  int n = pos.gen_moves(moves);
  if (!n) return -(WIN - ply);
  bool capture = moves[0].captures != 0;
  if (depth <= 0 && db_leaf) return db_value;
  const bool at_horizon = depth <= 0;  // (before the threat extension below lifts it)
  if (depth <= 0 && !capture) {
    if (S_THREAT && depth == 0 && ply < 2 * st.root_depth_ + S_THREATCAP && opponent_threatens(pos)) depth = 1;
    else {
      st.leaves_++;
      st.leaf_ply_sum_ += u64(ply);
      const int stand = corrected(st, pos, eval_at(st, pos, ply));
      return S_QS ? quiesce(st, pos, moves, n, stand, alpha, beta, ply, rev) : stand;
    }
  }

  const Move excl = st.excluded_[ply];  // set: this is a singular test, without that move
  const bool has_excl = !excl.is_null();
  Move ttm{0, 0, 0};
  TTEntry* e = tt_probe(pos.key);
  if (e) {
    ttm = Move{0, e->from, e->to};
    int flag = e->flag_gen & 3;
    if (!pv_node && !has_excl && e->depth >= depth && flag) {
      int s = from_tt(e->score, ply);
      if (flag == EXACT || (flag == LOWER && s >= beta) || (flag == UPPER && s <= alpha)) return s;
    }
  }

  // Singular extension: is the hash move the only one that holds up?
  int ext = 0;
  if (S_SING && !has_excl && ply > 0 && depth >= S_SINGDEPTH && depth >= 2 && n > 1 && e && !ttm.is_null() &&
      (e->flag_gen & LOWER) && e->depth >= depth - S_SINGSLACK) {
    int ts = from_tt(e->score, ply);
    if (ts > -DB_BOUND && ts < DB_BOUND) {
      int sb = ts - S_SING * depth / 8;
      st.excluded_[ply] = ttm;
      int v = pvs(st, pos, sb - 1, sb, (depth - 1) * S_SINGPCT / 100, ply, rev, false, cut_node);
      st.excluded_[ply] = Move{0, 0, 0};
      if (st.stopped_) return 0;
      if (v < sb) ext = 1;
      else if (S_MULTICUT && sb >= beta) return sb;
    }
  }

  // no hash move to try first: this node is probably not worth full depth
  if (S_IIR && depth >= S_IIR && ttm.is_null() && !capture) depth--;

  // shallow quiet non-PV nodes: prune on the static evaluation (not when
  // the opponent threatens a capture - the position is not really quiet)
  bool quiet_np = !pv_node && !capture && !db_leaf && beta < DB_BOUND && alpha > -DB_BOUND;
  bool prunable = quiet_np && depth <= 3;
  if (quiet_np && depth <= (S_CORR ? (S_CORRDEPTH > 3 ? S_CORRDEPTH : 3) : S_IMPROVING ? 5 : 3) && (S_RFP || S_RAZOR) &&
      !opponent_threatens(pos)) {
    int ev = eval_at(st, pos, ply);
    st.eval_[ply] = ev;  // as the net gave it: what the correction history learns from
    ev = corrected(st, pos, ev);
    int improving = S_IMPROVING && ply >= 2 && st.eval_[ply - 2] != NO_EVAL && ev > st.eval_[ply - 2];
    if (prunable) {
      if (S_RFP && ev - S_RFP * (depth - improving) >= beta) return ev;
      if (S_RAZOR && depth <= 2 && ev + S_RAZOR * depth <= alpha) return ev;
    }
  }

  // ProbCut: a shallower search that clears beta by a margin predicts a cut
  if (S_PROBCUT && !pv_node && !db_leaf && depth >= S_PCDEPTH && depth > S_PCRED && beta > -DB_BOUND && beta < DB_BOUND) {
    int rb = beta + S_PROBCUT;
    int v = pvs(st, pos, rb - 1, rb, depth - S_PCRED, ply, rev, false, cut_node);
    if (st.stopped_) return 0;
    if (v >= rb) return v;
  }

  Move prev = ply > 0 ? st.acc_move_[ply] : Move{0, 0, 0};  // the move that led here
  Move counter = S_COUNTER && ply > 0 ? st.counter_[prev.from][prev.to] : Move{0, 0, 0};
  int score[MAX_MOVES];
  const int prev_to = S_CONTHIST && ply > 0 ? prev.to : -1;
  score_moves(st, moves, n, score, ttm, ply, pos.stm, counter, prev_to);
  // single (switch, off): a forced move costs no depth. 1: any only move (the
  // original engine's; -34 Elo on 2 October's engine). 2: only a capture that
  // is the only move. 3: the same, but not after a capture. 4: half a ply -
  // every second forced capture on the path is free. 2-4 are capped like the
  // threat extension so a forced sequence cannot run away.
  bool free_move = false, extra_half = false;
  int forced = ply > 0 ? st.forced_[ply] : 0;
  if (n == 1 && S_SINGLE) {
    const bool capped = ply < 2 * st.root_depth_ + S_THREATCAP;
    if (capture && forced < 255) forced++;
    free_move = S_SINGLE == 1 || (S_SINGLE == 2 && capture && capped) ||
                (S_SINGLE == 3 && capture && capped && !(ply > 0 && st.acc_move_[ply].captures)) ||
                (S_SINGLE == 4 && capture && capped && forced % 2 == 0) ||
                (S_SINGLE == 5 && capture && capped);
    // 5: a ply and a half - free, and every second one on the path gains a ply as well
    extra_half = S_SINGLE == 5 && capture && capped && forced % 2 == 0;
  }
  st.forced_[ply + 1] = u8(forced);
  int new_depth = (free_move ? depth : depth - 1) + (extra_half ? 1 : 0);
  const int cap_used = ply > 0 ? st.capused_[ply] : 0;
  const int crown_used = ply > 0 ? st.crownused_[ply] : 0;
  const u32 crown_row = PROMO_ROW[pos.stm];
  const u32 before_row = pos.stm == BLACK ? crown_row >> 4 : crown_row << 4;
  const bool cap_ok = S_CAPCOUNT && capture && ply < 2 * st.root_depth_ + S_THREATCAP && cap_used < S_CAPLIMIT;
  if (S_CAPEXT && capture && ply > 0 && (pv_node || prev.captures) && ply < 2 * st.root_depth_ + S_THREATCAP) new_depth = depth;
  int orig_alpha = alpha, best = -INF;
  Move best_move{0, 0, 0};
  for (int i = 0; i < n; i++) {
    pick(moves, score, i, n);
    const Move& m = moves[i];
    if (has_excl && m.from == excl.from && m.to == excl.to) continue;
    if (S_LMP && prunable && i >= S_LMP + depth * depth && best > -WIN_BOUND) break;  // moves are ordered
    Position c = pos;
    int r2 = c.make(m) ? 0 : rev + 1;
    prefetch_node(c.key);
    acc_child(st, ply + 1, &pos, m);
    st.qs_[ply + 1] = at_horizon && ply > 0 ? st.qs_[ply] : 0;  // the horizon's offers so far carry down its captures
    int nd = new_depth;  // this move's depth: the node's, or more for the pieces it takes
    int spent = 0;
    if (cap_ok) {
      int e = popcount(m.captures) - (S_CAPCOUNT == 1 ? 1 : 0);
      if (S_CAPCOUNT == 3 && n != 1) e = 0;  // 3: only where the capture is the only move
      if (e > S_CAPLIMIT - cap_used) e = S_CAPLIMIT - cap_used;
      if (depth - 1 + e > nd) {
        spent = depth - 1 + e - nd;
        nd = depth - 1 + e;
      }
    }
    st.capused_[ply + 1] = u8(cap_used + spent);
    int crown_spent = 0;
    if (S_CROWNEXT && crown_used < S_CROWNLIMIT && nd < depth && !((pos.kings >> m.from) & 1)) {
      const u32 to = sqbit(m.to);
      if (((S_CROWNEXT & 1) && (to & crown_row)) || ((S_CROWNEXT & 2) && (to & before_row))) {
        nd = depth;
        crown_spent = 1;
      }
    }
    st.crownused_[ply + 1] = u8(crown_used + crown_spent);
    int s;
    if (i == 0) {
      s = -pvs(st, c, -beta, -alpha, nd + ext, ply + 1, r2, pv_node, pv_node ? false : !cut_node);
    } else {
      int red = 0;
      if (S_LMR == 2) {
        if (!capture && depth >= 3 && i >= S_LMRMOVE && score[i] < (1 << 27)) {
          red = lmr_table_[depth < 63 ? depth : 63][i < 63 ? i : 63] - (pv_node ? 1 : 0);
          if (S_HISTRED) {
            int h = st.history_[pos.stm][m.from][m.to];
            red += h > S_HISTRED ? -1 : h == 0 ? 1 : 0;
          }
          if (S_CUTRED && cut_node) red++;
          if (red > nd - 1) red = nd - 1;
          if (red < 0) red = 0;
        }
      } else if (S_LMR && !capture && depth >= 3 && i >= 3 && score[i] < (1 << 27)) {
        red = (depth >= 6 && i >= 8) ? 2 : 1;
      }
      s = -pvs(st, c, -alpha - 1, -alpha, nd - red, ply + 1, r2, false, true);
      if (s > alpha && red) s = -pvs(st, c, -alpha - 1, -alpha, nd, ply + 1, r2, false, !cut_node);
      if (s > alpha && s < beta) s = -pvs(st, c, -beta, -alpha, nd, ply + 1, r2, true, false);
    }
    if (st.stopped_) return 0;
    if (s > best) {
      best = s;
      best_move = m;
      if (s > alpha) {
        alpha = s;
        if (alpha >= beta) {
          if (!m.captures) {
            if (st.killers_[ply][0] != m) {
              st.killers_[ply][1] = st.killers_[ply][0];
              st.killers_[ply][0] = m;
            }
            if (S_COUNTER && ply > 0) st.counter_[prev.from][prev.to] = m;
            if (prev_to >= 0) {
              int& ch = st.cont_[pos.stm][prev_to][m.from][m.to];
              ch += depth * depth;
              if (ch > (1 << 20))
                for (auto& a : st.cont_[pos.stm][prev_to])
                  for (int& x : a) x >>= 1;
            }
            int& h = st.history_[pos.stm][m.from][m.to];
            h += depth * depth;
            if (h > (1 << 20)) {
              for (auto& a : st.history_)
                for (auto& b : a)
                  for (int& x : b) x >>= 1;
            }
          }
          break;
        }
      }
    }
  }
  if (has_excl) return best == -INF ? alpha : best;  // a singular test: nothing is kept
  int flag = best <= orig_alpha ? UPPER : best >= beta ? LOWER : EXACT;
  if (S_CORR && st.eval_[ply] != NO_EVAL && !capture && best > -DB_BOUND && best < DB_BOUND) {
    int raw = st.eval_[ply];
    if (flag == EXACT || (flag == LOWER && best > raw) || (flag == UPPER && best < raw)) {
      int diff = best - raw;
      diff = diff > S_CORRCLAMP ? S_CORRCLAMP : diff < -S_CORRCLAMP ? -S_CORRCLAMP : diff;
      int w = depth + 1 > S_CORRRATE ? S_CORRRATE : depth + 1;
      if (w < 1) w = 1;
      int& c = st.corr_[pos.stm][corr_index(pos)];
      c += (diff * 256 - c) * w / 256;
      if (S_CORRSIDE)
        for (int side = 0; side < 2; side++) {
          int& cs = st.corr_side_[pos.stm][side][corr_side_index(pos.men(side))];
          cs += (diff * 256 - cs) * w / 256;
        }
    }
  }
  tt_store(pos.key, depth, best, flag, best_move, ply);
  return best;
}

// The principal variation, read back from the TT.
static void extract_pv(const Position& root, const Move& first, SearchReport& r) {
  Position p = root;
  r.pv_len = 0;
  Move m = first;
  u64 seen[24];
  for (;;) {
    r.pv[r.pv_len++] = m;
    p.make(m);
    seen[r.pv_len - 1] = p.key;
    if (r.pv_len >= 24) break;
    TTEntry* e = tt_probe(p.key);
    if (!e) break;
    Move moves[MAX_MOVES];
    int n = p.gen_moves(moves), k = -1;
    for (int i = 0; i < n; i++)
      if (moves[i].from == e->from && moves[i].to == e->to) { k = i; break; }
    if (k < 0) break;
    bool loop = false;
    for (int i = 0; i < r.pv_len; i++) loop |= seen[i] == p.key && i < r.pv_len - 1;
    if (loop) break;
    m = moves[k];
  }
}

void pv_to_text(const SearchReport& r, char* out, int size) {
  int n = 0;
  out[0] = 0;
  for (int i = 0; i < r.pv_len && n < size - 12; i++) {
    char mv[48];
    move_to_text(r.pv[i], nullptr, mv, sizeof mv);
    n += snprintf(out + n, size - n, "%s%s", i ? " " : "", mv);
  }
}

// A thread's own state for a new search from root.
static void thread_setup(ST& st, const Position& root, const u64* hist, int nhist) {
  st.nodes_ = 0;
  st.seldepth_ = 0;
  st.ply_sum_ = st.db_hits_ = 0;
  st.leaves_ = st.leaf_ply_sum_ = 0;
  st.qs_offers_ = 0;
  st.stopped_ = false;
  if (hist && nhist) memcpy(st.keys_, hist, nhist * sizeof(u64));
  st.base_ = nhist;
  st.keys_[st.base_] = root.key;
  st.acc_ok_[0] = false;  // the root's accumulator, made on first use
  memset(st.killers_, 0, sizeof st.killers_);
}

// Iterative deepening from root - the main thread's (reported, timed) or a
// helper's (tid > 0: starting a depth later on odd tids, until stopped).
static SearchResult iterate(ST& st, const Position& root, int reversible, const Limits& lim,
                            void (*report)(const SearchReport&), int tid) {
  SearchResult res{{0, 0, 0}, 0, 0, 0};
  Move moves[MAX_MOVES];
  int n = root.gen_moves(moves);
  if (!n) {
    res.score = -WIN;
    return res;
  }
  res.best = moves[0];
  // One legal move: nothing to choose, but a short search says what it
  // leads to (the score shown and kept with the move).
  int max_depth = n == 1 ? (lim.depth < 6 ? lim.depth : 6) : lim.depth;
  // root order: captures first, then by a shallow look
  int order[MAX_MOVES];
  score_moves(st, moves, n, order, Move{0, 0, 0}, 0, root.stm);
  for (int i = 0; i < n; i++) pick(moves, order, i, n);
  const bool manage = lim.manage && lim.soft_ms && tid == 0;
  int stable = 0;  // iterations the best move has stood

  for (int d = 1 + (tid & 1); d <= max_depth && d <= MAX_DEPTH; d++) {
    st.root_depth_ = d;
    // aspiration: a window round the last score; a fail opens it fully
    int window = S_ASP && d >= 5 && res.score > -DB_BOUND && res.score < DB_BOUND ? S_ASP : 0;
    int lo = window ? res.score - window : -INF, hi = window ? res.score + window : INF;
    int alpha, beta, best, bi;
    for (;;) {
      alpha = lo;
      beta = hi;
      best = -INF;
      bi = -1;
      for (int i = 0; i < n; i++) {
        Position c = root;
        int r2 = c.make(moves[i]) ? 0 : reversible + 1;
        acc_child(st, 1, &root, moves[i]);
        int s;
        if (i == 0) {
          s = -pvs(st, c, -beta, -alpha, d - 1, 1, r2, true);
          // the move we were going to play has just got worse: this move may
          // now take up to its hard limit
          if (manage && d >= 6 && !st.stopped_ && s < res.score - S_TMDROP) hard_ms_ = lim.hard_ms;
        } else {
          s = -pvs(st, c, -alpha - 1, -alpha, d - 1, 1, r2, false, true);
          if (s > alpha && !st.stopped_) s = -pvs(st, c, -beta, -alpha, d - 1, 1, r2, true);
        }
        if (st.stopped_) break;
        if (s > best) {
          best = s;
          bi = i;
          if (s > alpha) alpha = s;
        }
        if (best >= beta) break;  // fail high (only with a window)
      }
      if (st.stopped_ || (best > lo && best < hi)) break;
      if (best <= lo) lo = -INF;
      if (best >= hi) hi = INF;
      if (lo == -INF && hi == INF && !window) break;
      window = 0;
    }
    if (bi < 0) break;  // stopped before the first move was done: keep the last iteration
    // a move found better in a cut-short iteration is still better
    Move bm = moves[bi];
    for (int i = bi; i > 0; i--) moves[i] = moves[i - 1];
    moves[0] = bm;
    const bool changed = d > 1 && bm != res.best;
    const int drop = d > 1 ? res.score - best : 0;
    stable = changed ? 0 : stable + 1;
    res.best = bm;
    res.score = best;
    res.depth = d;
    tt_store(root.key, d, best, EXACT, bm, 0);
    if (report && tid == 0) {
      SearchReport r;
      r.depth = d;
      r.score = best;
      r.nodes = st.nodes_;
      r.ms = engine_now_ms() - t0_;
      extract_pv(root, bm, r);
      report(r);
    }
    if (st.stopped_ || tid) {
      if (st.stopped_) break;
      continue;  // helpers: no time decisions, they run until stopped
    }
    u32 el = engine_now_ms() - t0_;
    // A fixed time per move (soft == hard): with "fulltime" keep iterating
    // until the hard stop - a cut-short iteration still gives a move.
    bool fixed = lim.soft_ms == lim.hard_ms;
    if (manage) {
      bool trouble = d >= 6 && (changed || drop >= S_TMDROP);
      if (trouble) hard_ms_ = lim.hard_ms;
      int pct = trouble ? S_TMHARD : stable >= S_TMSTABLE && drop > -S_TMDROP && drop < S_TMDROP ? S_TMEASY : 60;
      if (el >= u32(u64(lim.soft_ms) * pct / 100)) break;
    } else if (lim.soft_ms && el >= lim.soft_ms * (S_FULLTIME && fixed ? 10 : 6) / 10) break;
    if ((best >= WIN_BOUND || best <= -WIN_BOUND) && d >= WIN - (best < 0 ? -best : best) + 2) break;
  }
  res.nodes = st.nodes_;
  res.seldepth = st.seldepth_;
  res.ply_sum = st.ply_sum_;
  res.db_hits = st.db_hits_;
  res.leaves = st.leaves_;
  res.leaf_ply_sum = st.leaf_ply_sum_;
  tt_fullness(&res.hashfull, &res.hashused);
  return res;
}

void search_set_threads(int n) { threads_ = n < 1 ? 1 : n > 64 ? 64 : n; }
int search_threads() { return threads_; }

SearchResult search(const Position& root, const u64* hist, int nhist, int reversible, const Limits& lim,
                    void (*report)(const SearchReport&)) {
  t0_ = engine_now_ms();
  // managed time: the usual time is also the cap, until the search finds
  // trouble (iterate() then raises it to the move's hard limit)
  hard_ms_ = lim.manage && lim.soft_ms ? lim.soft_ms : lim.hard_ms;
  max_nodes_ = lim.nodes;
  if (tt_) tt_->gen = u8((tt_->gen + 1) & 63);
  if (nhist > GAME_KEYS) {
    hist += nhist - GAME_KEYS;
    nhist = GAME_KEYS;
  }
  make_lmr_table();
  // helpers (lazy SMP): the same search on their own threads and state,
  // sharing the TT
  abort_helpers_ = false;
  std::vector<std::thread> helpers;
  std::atomic<u64> helper_nodes{0};
  for (int t = 1; t < threads_; t++)
    helpers.emplace_back([&, t] {
      std::unique_ptr<ST> hs(new ST());
      hs->is_main_ = false;
      thread_setup(*hs, root, hist, nhist);
      Limits hl = lim;
      hl.nodes = 0;
      iterate(*hs, root, reversible, hl, nullptr, t);
      helper_nodes += hs->nodes_;
    });
  ST& st = main_st_;
  st.is_main_ = true;
  thread_setup(st, root, hist, nhist);
  SearchResult res = iterate(st, root, reversible, lim, report, 0);
  abort_helpers_ = true;
  for (auto& h : helpers) h.join();
  res.nodes += helper_nodes;
  return res;
}

