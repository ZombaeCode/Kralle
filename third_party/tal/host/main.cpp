// Retro Checkers - PC test harness for the engine core.
//   rcheck perft [depth] [fen]   perft from the start (or fen), per depth
//   rcheck selfplay N [ms]       N engine-vs-engine games, results
//   rcheck go [ms] [fen]         one search, info lines
//   rcheck bench [depth]         fixed-depth search bench
//   rcheck engine                text protocol for tools/match.py (see engine_mode)
//   rcheck opengen [plies]       all positions after N plies (3), "moves;FEN"
//   rcheck texel-extract LOG...  quiet positions + results from match logs
//   rcheck texel FILE [prefixes] [passes]   fit eval parameters (Texel method)
#define NOMINMAX
#include <condition_variable>
#include <deque>
#include <mutex>
#include <thread>
#include <windows.h>
#include <algorithm>
#include <chrono>
#include <math.h>
#include <thread>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <vector>
#ifdef _WIN32
#define strtok_r strtok_s
#endif
#include "../src/engine/board.h"
#include "../src/engine/book.h"
#include "../src/engine/egdb.h"
#include "../src/engine/eval.h"
#include "../src/engine/nnue.h"
#include "../src/engine/search.h"

static auto t_start = std::chrono::steady_clock::now();
u32 engine_now_ms() {
  return u32(std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t_start).count());
}

static const u64 START_PERFT[] = {1, 7, 49, 302, 1469, 7361, 36768, 179740, 845931, 3963680, 18391564, 85242128, 388617999};

static void print_info(const SearchReport& r) {
  char pv[256];
  pv_to_text(r, pv, sizeof pv);
  printf("depth %d score %d nodes %llu time %u pv %s\n", r.depth, r.score, (unsigned long long)r.nodes,
         unsigned(r.ms), pv);
}

// ---------------------------------------------------------------- engine protocol
//
// "rcheck engine": one command per line on stdin, for tools/match.py.
//   new                                   new game (clears the TT)
//   position startpos|fen <FEN> [moves m1 m2 ...]
//   go nodes N | go movetime MS | go depth D   ->  bestmove <move> (full route)
//   analyse nodes N|movetime MS|depth D   ->  "move M score S depth D" per legal move, "analysed"
//   result                                ->  result none|black|white|draw <reason>
//                                             (no moves, repetition, 40-move rule,
//                                              400 plies, 4-piece database)
//   setoption egdb on|off                 database in the search (on)
//   setoption egdbfile PATH               load another database image
//   setoption thinking on|off             a "thinking depth D score S nodes N ms T pv ..." line per iteration (off)
//   stop                                  end the search that is running and play its best move so far
//   setoption tm on|off                   "go movetime T" = an average of T (off)
//   setoption hash MB                     transposition table size (256)
//   setoption threads N                   lazy SMP search threads (1)
//   setoption book on|off                 opening book, data/book.bin (off)
//   setoption bookfile PATH               load another book
//   setoption nnue on|off                 NNUE evaluation, data/nnue.bin (on if the file is there)
//   setoption nnuefile PATH               load another net
//   setoption seed N                      random seed for book choices
//   setoption param NAME VALUE            evaluation weight (see eval.cpp; "params" lists)
//   setoption search NAME VALUE           search switch (lmr, threat, single)
//   isready -> readyok, quit

struct Game {
  Position cur;
  std::vector<u64> keys;  // positions before each ply
  int rev = 0;            // plies since a man move or capture
};

static bool set_position(Game& g, char* args) {
  Game n;
  char* save = nullptr;
  char* tok = strtok_r(args, " ", &save);
  if (!tok) return false;
  if (!strcmp(tok, "startpos")) {
    n.cur.set_start();
  } else if (!strcmp(tok, "fen")) {
    tok = strtok_r(nullptr, " ", &save);
    if (!tok || !n.cur.set_fen(tok)) return false;
  } else {
    return false;
  }
  tok = strtok_r(nullptr, " ", &save);
  if (tok && !strcmp(tok, "moves"))
    while ((tok = strtok_r(nullptr, " ", &save))) {
      Move m;
      if (!parse_move(n.cur, tok, &m)) return false;
      n.keys.push_back(n.cur.key);
      n.rev = n.cur.make(m) ? 0 : n.rev + 1;
    }
  g = n;
  return true;
}

static void result_of(const Game& g, char* out, int size) {
  Move moves[MAX_MOVES];
  const char* stm = g.cur.stm == BLACK ? "black" : "white";
  const char* opp = g.cur.stm == BLACK ? "white" : "black";
  int n = int(g.keys.size()), reps = 0;
  for (int i = n - 2; i >= 0 && i >= n - g.rev; i -= 2) reps += g.keys[i] == g.cur.key;
  int d, r;
  if (!g.cur.gen_moves(moves)) snprintf(out, size, "result %s no-moves", opp);
  else if (reps >= 2) snprintf(out, size, "result draw repetition");
  else if (g.rev >= 80) snprintf(out, size, "result draw 40-moves");
  else if (n >= 400) snprintf(out, size, "result draw length");
  else if ((r = egdb_probe(g.cur, &d)) != EG_NONE)
    snprintf(out, size, "result %s database", r == EG_DRAW ? "draw" : r == EG_WIN ? stm : opp);
  else snprintf(out, size, "result none");
}

static bool use_book;  // setoption book on (off by default: matches from set openings)

// The opening book image (data/book.bin, or setoption bookfile PATH).
static bool load_book(const char* path) {
  static std::vector<u8> image;
  FILE* f = fopen(path, "rb");
  if (!f) return false;
  fseek(f, 0, SEEK_END);
  size_t size = size_t(ftell(f));
  fseek(f, 0, SEEK_SET);
  image.resize(size);
  size_t got = fread(image.data(), 1, size, f);
  fclose(f);
  return got == size && book_open(image.data(), size);
}
static u64 rng_state = 88172645463325252ull;
static int book_margin_override = -1;  // setoption bookmargin N: N at every ply

static u32 next_rand() {  // xorshift64
  rng_state ^= rng_state << 13;
  rng_state ^= rng_state >> 7;
  rng_state ^= rng_state << 17;
  return u32(rng_state >> 32);
}

// A net from a file into memory that stays (one net at a time).
static bool load_net(const char* path) {
  FILE* f = fopen(path, "rb");
  if (!f) return false;
  static std::vector<u8> file, mem;
  fseek(f, 0, SEEK_END);
  file.resize(size_t(ftell(f)));
  fseek(f, 0, SEEK_SET);
  fread(file.data(), 1, file.size(), f);
  fclose(f);
  mem.resize(nnue_bytes(file.data(), file.size()) + 16);
  return nnue_load(file.data(), file.size(), mem.data());
}

static TT tt;
static std::vector<u8> tt_vec;

// The decoded blocks of the open database as a read-only file mapping
// (PATH.raw, written once): every engine process shares the same pages, so
// a match with a dozen engines holds the 6-piece tables (751 MB) once.
static bool map_decoded(const char* path) {
  static HANDLE file = INVALID_HANDLE_VALUE, mapping = nullptr;
  static const u8* view = nullptr;
  if (view) UnmapViewOfFile(view);
  if (mapping) CloseHandle(mapping);
  if (file != INVALID_HANDLE_VALUE) CloseHandle(file);
  view = nullptr;
  mapping = nullptr;
  file = INVALID_HANDLE_VALUE;
  std::string raw = std::string(path) + ".raw";
  size_t want = egdb_decoded_bytes();
  WIN32_FILE_ATTRIBUTE_DATA info;
  bool have = GetFileAttributesExA(raw.c_str(), GetFileExInfoStandard, &info) &&
              ((u64(info.nFileSizeHigh) << 32) | info.nFileSizeLow) == want;
  if (!have) {
    // decode into a temporary file of our own, then move it into place
    std::vector<u8> all(want, 0);
    if (!egdb_decode_all(all.data())) return false;
    std::string tmp = raw + "." + std::to_string(GetCurrentProcessId());
    FILE* f = fopen(tmp.c_str(), "wb");
    if (!f) return false;
    bool ok = fwrite(all.data(), 1, want, f) == want;
    ok = fclose(f) == 0 && ok;
    if (!ok || !MoveFileExA(tmp.c_str(), raw.c_str(), MOVEFILE_REPLACE_EXISTING)) {
      DeleteFileA(tmp.c_str());
      // another process may have put the file there meanwhile
      if (!(GetFileAttributesExA(raw.c_str(), GetFileExInfoStandard, &info) &&
            ((u64(info.nFileSizeHigh) << 32) | info.nFileSizeLow) == want))
        return false;
    }
  }
  file = CreateFileA(raw.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING,
                     FILE_ATTRIBUTE_NORMAL | FILE_FLAG_RANDOM_ACCESS, nullptr);
  if (file == INVALID_HANDLE_VALUE) return false;
  mapping = CreateFileMappingA(file, nullptr, PAGE_READONLY, 0, 0, nullptr);
  if (!mapping) return false;
  view = static_cast<const u8*>(MapViewOfFile(mapping, FILE_MAP_READ, 0, 0, 0));
  if (!view) return false;
  egdb_use_decoded(view);
  return true;
}

// An endgame database image read into RAM; probes read the decoded blocks
// from a shared file mapping (map_decoded), or, if that cannot be set up
// or RC_EGDB_CACHE is set, unpack blocks into a cache as the boards do.
static bool load_egdb(const char* path) {
  FILE* f = fopen(path, "rb");
  if (!f) return false;
  static std::vector<u8> image, cache;
  fseek(f, 0, SEEK_END);
  size_t size = size_t(ftell(f));
  fseek(f, 0, SEEK_SET);
  image.resize(size);
  fread(image.data(), 1, size, f);
  fclose(f);
  cache.assign(size > (64u << 20) ? 256u << 20 : 32u << 20, 0);
  if (!egdb_open(image.data(), size, cache.data(), cache.size())) return false;
  if (!getenv("RC_EGDB_CACHE") && map_decoded(path)) {
    // neither the cache nor the packed image is read again: give them back
    // (a full-distance 6-piece image is about a gigabyte per process)
    cache.assign(8192, 0);
    cache.shrink_to_fit();
    std::vector<u8>().swap(image);
  }
  return true;
}

// Time management for "go movetime T" (setoption tm on): T is then the
// average for a move. Time a move does not use goes into a bank (up to 8 T);
// each move's usual time is T plus a sixth of the bank, and it may take up
// to twice that when the search is in trouble, but never more than T plus
// the bank - so the average never exceeds T, whatever the search decides.
// setoption thinking on: a line for every finished iteration of a search,
//   thinking depth D score S nodes N ms T pv M1 M2 ...
// (for a front end that shows the search as it goes, e.g. CheckerBoard)
static bool show_thinking;
static void print_thinking(const SearchReport& r) {
  char pv[512];
  pv_to_text(r, pv, sizeof pv);
  printf("thinking depth %d score %d nodes %llu ms %u pv %s\n", r.depth, r.score, (unsigned long long)r.nodes, r.ms, pv);
}

static bool use_tm = true;  // +6.4 +- 5.0 at 100 ms; with the evaluation cache +4.6 +- 5.3
static long long tm_bank;

// The engine's input is read on a thread of its own, so that "stop" can end
// a search that is running (CheckerBoard's "play now"): it sets search_stop
// and is not queued. Everything else is handed to the engine loop in order.
static std::mutex in_mutex_;
static std::condition_variable in_cv_;
static std::deque<std::string> in_lines_;
static bool in_eof_;

static void input_thread() {
  char line[16384];
  while (fgets(line, sizeof line, stdin)) {
    line[strcspn(line, "\r\n")] = 0;
    if (!strcmp(line, "stop")) {
      search_stop = true;
      continue;
    }
    std::lock_guard<std::mutex> lock(in_mutex_);
    in_lines_.push_back(line);
    in_cv_.notify_one();
  }
  std::lock_guard<std::mutex> lock(in_mutex_);
  in_eof_ = true;
  in_cv_.notify_one();
}

static bool next_line(char* line, size_t size) {
  std::unique_lock<std::mutex> lock(in_mutex_);
  in_cv_.wait(lock, [] { return !in_lines_.empty() || in_eof_; });
  if (in_lines_.empty()) return false;
  snprintf(line, size, "%s", in_lines_.front().c_str());
  in_lines_.pop_front();
  return true;
}

static int engine_mode() {
  setvbuf(stdout, nullptr, _IONBF, 0);
  Game g;
  g.cur.set_start();
  char line[16384];
  std::thread(input_thread).detach();
  while (next_line(line, sizeof line)) {
    if (!strcmp(line, "quit")) break;
    if (!strcmp(line, "isready")) {
      printf("readyok\n");
    } else if (!strcmp(line, "new")) {
      search_new_game();
      tm_bank = 0;
    } else if (!strncmp(line, "setoption prefetch ", 19)) {
      nnue_set_prefetch(!strcmp(line + 19, "on"));
    } else if (!strncmp(line, "setoption sparse ", 17)) {
      nnue_set_sparse(!strcmp(line + 17, "on"));  // speed tests: the same results either way
    } else if (!strncmp(line, "setoption thinking ", 19)) {
      show_thinking = !strcmp(line + 19, "on");
    } else if (!strncmp(line, "setoption tm ", 13)) {
      const bool on = !strcmp(line + 13, "on");
      if (on != use_tm) tm_bank = 0;  // (asking for the setting it already has keeps the bank)
      use_tm = on;
    } else if (!strncmp(line, "position ", 9)) {
      if (!set_position(g, line + 9)) printf("error bad position: %s\n", line);
    } else if (!strncmp(line, "go", 2)) {
      Limits lim;
      unsigned long long v = 0;
      if (sscanf(line, "go nodes %llu", &v) == 1) lim.nodes = v;
      else if (sscanf(line, "go movetime %llu", &v) == 1) lim.soft_ms = lim.hard_ms = u32(v);
      else if (sscanf(line, "go depth %llu", &v) == 1) lim.depth = int(v);
      else lim.soft_ms = lim.hard_ms = 1000;
      const bool timed = use_tm && lim.soft_ms && !lim.nodes;
      const long long usual = lim.soft_ms;
      if (timed) {
        // a sixth of the bank goes into this move's usual time, and trouble
        // may take it to twice that - never more than T plus the bank
        lim.manage = true;
        long long soft = usual + tm_bank / 6, hard = 2 * soft;
        if (hard > usual + tm_bank) hard = usual + tm_bank;
        lim.soft_ms = u32(soft);
        lim.hard_ms = u32(hard < soft ? soft : hard);
      }
      const u32 go_t0 = engine_now_ms();
      Move bm;
      int bs;
      if (use_book && book_pick(g.cur, next_rand(), book_margin_override >= 0 ? book_margin_override : book_margin(int(g.keys.size())), &bm, &bs)) {
        Move moves[MAX_MOVES];
        Path paths[MAX_MOVES];
        int n = g.cur.gen_moves(moves, paths);
        char mv[64] = "none";
        for (int i = 0; i < n; i++)
          if (moves[i] == bm) move_to_text(moves[i], &paths[i], mv, sizeof mv);
        printf("info depth 0 score %d nodes 0 book\nbestmove %s\n", bs, mv);
        continue;
      }
      search_stop = false;  // a "stop" that came while nothing was running means nothing
      SearchResult r = search(g.cur, g.keys.data(), int(g.keys.size()), g.rev, lim, show_thinking ? print_thinking : nullptr);
      if (timed) {
        tm_bank += usual - (long long)(engine_now_ms() - go_t0);
        if (tm_bank < 0) tm_bank = 0;
        if (tm_bank > 8 * usual) tm_bank = 8 * usual;
      }
      Move moves[MAX_MOVES];
      Path paths[MAX_MOVES];
      int n = g.cur.gen_moves(moves, paths);
      char mv[64] = "none";
      for (int i = 0; i < n; i++)
        if (moves[i] == r.best) move_to_text(moves[i], &paths[i], mv, sizeof mv);
      printf("info depth %d score %d nodes %llu seldepth %d avgply %.1f dbhits %llu leaves %llu leafply %.1f hashfull %d hashused %d\nbestmove %s\n",
             r.depth, r.score, (unsigned long long)r.nodes, r.seldepth, r.nodes ? double(r.ply_sum) / double(r.nodes) : 0.0,
             (unsigned long long)r.db_hits, (unsigned long long)r.leaves,
             r.leaves ? double(r.leaf_ply_sum) / double(r.leaves) : 0.0, r.hashfull, r.hashused, mv);
    } else if (!strcmp(line, "fen")) {
      char fen[160];
      g.cur.to_fen(fen, sizeof fen);
      printf("fen %s\n", fen);
    } else if (!strncmp(line, "analyse ", 8)) {
      // every legal move searched on its own: "move M score S depth D" (side
      // to move's view), then "analysed" - for the opening book builder
      Limits lim;
      unsigned long long v = 0;
      if (sscanf(line, "analyse nodes %llu", &v) == 1) lim.nodes = v;
      else if (sscanf(line, "analyse movetime %llu", &v) == 1) lim.soft_ms = lim.hard_ms = u32(v);
      else if (sscanf(line, "analyse depth %llu", &v) == 1) lim.depth = int(v);
      Move moves[MAX_MOVES];
      Path paths[MAX_MOVES];
      int n = g.cur.gen_moves(moves, paths);
      std::vector<u64> keys = g.keys;
      keys.push_back(g.cur.key);
      for (int i = 0; i < n; i++) {
        Position c = g.cur;
        int rev = c.make(moves[i]) ? 0 : g.rev + 1;
        std::vector<u64> k2 = keys;
        // forced replies (one legal move) are played out first, so the
        // position after them gets the full search
        int sign = -1;  // c's score, seen from the mover of moves[i]
        Move tmp[MAX_MOVES];
        int nm;
        while ((nm = c.gen_moves(tmp)) == 1 && k2.size() < keys.size() + 40) {
          k2.push_back(c.key);
          rev = c.make(tmp[0]) ? 0 : rev + 1;
          sign = -sign;
        }
        SearchResult r{};
        if (nm) r = search(c, k2.data(), int(k2.size()), rev, lim, nullptr);
        else r.score = -WIN;
        char mv[64], cf[160];
        move_to_text(moves[i], &paths[i], mv, sizeof mv);
        c.to_fen(cf, sizeof cf);
        // fen/sign: the position searched (after any forced replies) and +1
        // if the mover is to move there, -1 if the opponent is - so the
        // mover's value of the move is sign x (that position's own score).
        // For move-ranking training (tools/nnue/rankdata.py).
        // quiet: no capture for either side there - the only kind of position
        // the search asks the net about
        int quiet = nm && !c.has_capture() && !c.can_capture(c.stm ^ 1);
        printf("move %s score %d depth %d fen %s sign %d quiet %d\n", mv, sign * r.score, r.depth, cf, sign, quiet);
      }
      printf("analysed\n");
    } else if (!strcmp(line, "result")) {
      char out[64];
      result_of(g, out, sizeof out);
      printf("%s\n", out);
    } else if (!strncmp(line, "setoption book ", 15)) {
      use_book = !strcmp(line + 15, "on");
      if (use_book && !book_size()) printf("error no book (data/book.bin)\n");
    } else if (!strncmp(line, "setoption bookfile ", 19)) {
      if (!load_book(line + 19)) printf("error cannot load book %s\n", line + 19);
    } else if (!strncmp(line, "setoption bookmargin ", 21)) {
      book_margin_override = atoi(line + 21);
    } else if (!strncmp(line, "setoption seed ", 15)) {
      rng_state = strtoull(line + 15, nullptr, 10) * 2654435761ull + 1;
    } else if (!strncmp(line, "setoption egdbfile ", 19)) {
      if (!load_egdb(line + 19)) printf("error cannot load %s\n", line + 19);
      search_new_game();  // the TT holds scores from the other database
    } else if (!strncmp(line, "setoption egdb ", 15)) {
      search_use_egdb = !strcmp(line + 15, "on");
    } else if (!strncmp(line, "setoption threads ", 18)) {
      search_set_threads(atoi(line + 18));
    } else if (!strncmp(line, "setoption hash ", 15)) {
      int mb = atoi(line + 15);
      if (mb < 1 || mb > 4096) mb = 1;
      tt_vec.assign(size_t(mb) << 20, 0);
      tt.init(tt_vec.data(), tt_vec.size());
      search_init(&tt);
    } else if (!strncmp(line, "setoption nnue ", 15)) {
      eval_use_nnue = !strcmp(line + 15, "on");
      if (eval_use_nnue && !nnue_ready()) printf("error no net (data/nnue.bin)\n");
      search_new_game();  // the TT holds the other evaluation's scores
    } else if (!strncmp(line, "setoption nnuefile ", 19)) {
      if (!load_net(line + 19)) printf("error cannot load net %s\n", line + 19);
      search_new_game();
    } else if (!strncmp(line, "setoption param ", 16)) {
      char name[64];
      int v;
      if (sscanf(line + 16, "%63s %d", name, &v) != 2 || !eval_set_param(name, v))
        printf("error unknown param: %s\n", line + 16);
    } else if (!strncmp(line, "setoption search ", 17)) {
      char name[64];
      int v;
      if (sscanf(line + 17, "%63s %d", name, &v) != 2 || !search_set_param(name, v))
        printf("error unknown search param: %s\n", line + 17);
    } else if (!strcmp(line, "params")) {
      for (int i = 0; i < eval_param_count(); i++)
        printf("param %s %d\n", eval_param(i).name, *eval_param(i).value);
      printf("params done\n");
    } else if (line[0]) {
      printf("error unknown command: %s\n", line);
    }
  }
  return 0;
}

// Every distinct position after `plies` plies from the start, with the moves
// that reach it (the first route found): "m1 m2 ...;FEN" per line - the
// material for the opening libraries (tools/make_openings.py).
static void opengen_walk(const Position& p, int left, std::vector<std::string>& line, std::vector<u64>& seen,
                         int* count) {
  if (!left) {
    if (std::find(seen.begin(), seen.end(), p.key) != seen.end()) return;
    seen.push_back(p.key);
    char fen[160];
    p.to_fen(fen, sizeof fen);
    for (size_t i = 0; i < line.size(); i++) printf("%s%s", i ? " " : "", line[i].c_str());
    printf(";%s\n", fen);
    ++*count;
    return;
  }
  Move m[MAX_MOVES];
  Path path[MAX_MOVES];
  int n = p.gen_moves(m, path);
  for (int i = 0; i < n; i++) {
    Position c = p;
    c.make(m[i]);
    char t[48];
    move_to_text(m[i], &path[i], t, sizeof t);
    line.push_back(t);
    opengen_walk(c, left - 1, line, seen, count);
    line.pop_back();
  }
}

static int opengen(int plies) {
  Position start;
  start.set_start();
  std::vector<std::string> line;
  std::vector<u64> seen;
  int count = 0;
  opengen_walk(start, plies, line, seen, &count);
  fprintf(stderr, "%d positions after %d plies\n", count, plies);
  return 0;
}

int main(int argc, char** argv) {
  board_init();
  // 256 MB (setoption hash MB). At one second a move against Cake 1.89f: 4 MB -4.8, 16 MB -2.3,
  // 64 MB -1.4, 256 MB -0.3 - a game writes about a million entries a move and never clears
  // the table. At 100 ms a table this size costs nothing measurable (TR2, 12 October).
  tt_vec.resize(size_t(256) << 20);
  tt.init(tt_vec.data(), tt_vec.size());
  search_init(&tt);
  // the endgame database, read whole into RAM: the PC's 5-piece image
  // (data/egdb5.bin: distances to 4 pieces, win/draw/loss for 5) if it is
  // there, else the board's 4-piece one (data/egdb.bin)
  egdb_index_init();
  // (setoption egdbfile data/egdb6.bin: the 6-piece image, 140 MB)
  // The environment variable RC_EGDB names another image for the test commands.
  const char* eg_env = getenv("RC_EGDB");
  if (!(eg_env && load_egdb(eg_env)) && !load_egdb("data/egdb5.bin")) load_egdb("data/egdb.bin");
  load_book("data/book.bin");
  // the net, if there is one, is the default evaluation (setoption nnue off: the hand one)
  eval_use_nnue = load_net("data/nnue.bin");
  const char* cmd = argc > 1 ? argv[1] : "perft";
  Position pos;
  pos.set_start();
  if (!strcmp(cmd, "engine")) return engine_mode();
  if (!strcmp(cmd, "opengen")) return opengen(argc > 2 ? atoi(argv[2]) : 3);

  if (!strcmp(cmd, "perft")) {
    int depth = argc > 2 ? atoi(argv[2]) : 10;
    bool start = argc <= 3;
    if (!start && !pos.set_fen(argv[3])) return printf("bad fen\n"), 1;
    int fails = 0;
    for (int d = 1; d <= depth; d++) {
      u32 t0 = engine_now_ms();
      u64 n = perft(pos, d);
      u32 ms = engine_now_ms() - t0;
      bool known = start && d < int(sizeof START_PERFT / sizeof START_PERFT[0]);
      bool ok = !known || n == START_PERFT[d];
      fails += !ok;
      printf("perft %2d %12llu %6u ms %s\n", d, (unsigned long long)n, unsigned(ms), known ? (ok ? "ok" : "WRONG") : "");
    }
    return fails ? 1 : 0;
  }

  if (!strcmp(cmd, "go")) {
    u32 ms = argc > 2 ? u32(atoi(argv[2])) : 1000;
    if (argc > 3 && !pos.set_fen(argv[3])) return printf("bad fen\n"), 1;
    Limits lim;
    lim.soft_ms = lim.hard_ms = ms;
    SearchResult r = search(pos, nullptr, 0, 0, lim, print_info);
    char mv[64];
    move_to_text(r.best, nullptr, mv, sizeof mv);
    printf("bestmove %s score %d\n", mv, r.score);
    return 0;
  }

  if (!strcmp(cmd, "bench")) {
    int depth = argc > 2 ? atoi(argv[2]) : 14;
    Limits lim;
    lim.depth = depth;
    u32 t0 = engine_now_ms();
    SearchResult r = search(pos, nullptr, 0, 0, lim, print_info);
    u32 ms = engine_now_ms() - t0;
    printf("bench depth %d: %llu nodes %u ms %llu knps\n", depth, (unsigned long long)r.nodes, unsigned(ms),
           (unsigned long long)(r.nodes / (ms ? ms : 1)));
    return 0;
  }

  if (!strcmp(cmd, "selfplay")) {
    int games = argc > 2 ? atoi(argv[2]) : 2;
    u32 ms = argc > 3 ? u32(atoi(argv[3])) : 100;
    int score[3] = {0, 0, 0};  // black wins, white wins, draws
    for (int g = 0; g < games; g++) {
      Position p;
      p.set_start();
      search_new_game();
      static u64 hist[1024];
      int nh = 0, rev = 0;
      int result = 2;
      for (int ply = 0; ply < 400; ply++) {
        Move moves[MAX_MOVES];
        if (!p.gen_moves(moves)) { result = p.stm ^ 1; break; }
        int reps = 0;
        for (int i = nh - 2; i >= 0 && i >= nh - rev; i -= 2) reps += hist[i] == p.key;
        if (reps >= 2 || rev >= 80) break;
        hist[nh++] = p.key;
        Limits lim;
        lim.soft_ms = lim.hard_ms = ms;
        // a random first move per game for variety
        Move m;
        if (ply == 0) m = moves[g % p.gen_moves(moves)];
        else m = search(p, hist, nh - 1, rev, lim, nullptr).best;
        char mv[64];
        move_to_text(m, nullptr, mv, sizeof mv);
        printf("%s ", mv);
        rev = p.make(m) ? 0 : rev + 1;
      }
      score[result]++;
      printf("\ngame %d: %s\n", g + 1, result == 2 ? "draw" : result == BLACK ? "Black wins" : "White wins");
    }
    printf("Black %d  White %d  draws %d\n", score[0], score[1], score[2]);
    return 0;
  }
  if (!strcmp(cmd, "bookpack")) {
    // openings/book.txt (FEN|move|score) -> the sorted binary book
    if (argc < 4) return printf("bookpack book.txt out.bin\n"), 1;
    FILE* f = fopen(argv[2], "r");
    if (!f) return printf("cannot read %s\n", argv[2]), 1;
    struct Entry {
      u64 key;
      u8 from, to;
      int16_t score;
    };
    std::vector<Entry> v;
    char line[512];
    int bad = 0;
    while (fgets(line, sizeof line, f)) {
      char* a = strchr(line, '|');
      char* b = a ? strchr(a + 1, '|') : nullptr;
      if (!b) continue;
      *a = *b = 0;
      Position q;
      Move m;
      if (!q.set_fen(line) || !parse_move(q, a + 1, &m)) {
        bad++;
        continue;
      }
      v.push_back(Entry{q.key, m.from, m.to, int16_t(atoi(b + 1))});
    }
    fclose(f);
    std::sort(v.begin(), v.end(), [](const Entry& x, const Entry& y) {
      return x.key != y.key ? x.key < y.key : x.score > y.score;
    });
    FILE* o = fopen(argv[3], "wb");
    if (!o) return printf("cannot write %s\n", argv[3]), 1;
    u32 hdr[2] = {1, u32(v.size())};
    fwrite("RCBK", 1, 4, o);
    fwrite(hdr, 4, 2, o);
    for (const Entry& e : v) {
      fwrite(&e.key, 8, 1, o);
      fwrite(&e.from, 1, 1, o);
      fwrite(&e.to, 1, 1, o);
      fwrite(&e.score, 2, 1, o);
    }
    fclose(o);
    printf("%zu book entries -> %s (%zu bytes)%s\n", v.size(), argv[3], 12 + v.size() * 12, bad ? ", some lines bad" : "");
    return bad ? 1 : 0;
  }
  if (!strcmp(cmd, "nncheck")) {
    // searches with the NNUE, every incremental accumulator compared with
    // one made from scratch
    if (argc < 4 || !load_net(argv[2])) return printf("nncheck NET FENFILE [positions] [nodes]\n"), 1;
    int count = argc > 4 ? atoi(argv[4]) : 300;
    u64 nodes = argc > 5 ? strtoull(argv[5], nullptr, 10) : 200000;
    eval_use_nnue = search_nnue_check = true;
    FILE* f = fopen(argv[3], "r");
    if (!f) return printf("cannot read %s\n", argv[3]), 1;
    char line[256];
    int done = 0;
    u64 total = 0;
    while (done < count && fgets(line, sizeof line, f)) {
      char* semi = strchr(line, ';');
      if (semi) *semi = 0;
      Position q;
      if (!q.set_fen(line)) continue;
      Limits lim;
      lim.nodes = nodes;
      total += search(q, nullptr, 0, 0, lim, nullptr).nodes;
      done++;
    }
    fclose(f);
    printf("nncheck: %d searches, %llu nodes, %llu accumulator mismatches\n", done, (unsigned long long)total,
           (unsigned long long)search_nnue_mismatches);
    return search_nnue_mismatches ? 1 : 0;
  }

  if (!strcmp(cmd, "nnbench")) {
    // nanoseconds per net operation: refresh, incremental update, and the
    // evaluation from finished accumulators - over positions of a FEN file
    if (argc < 4 || !load_net(argv[2])) return printf("nnbench NET FENFILE [dense]\n"), 1;
    if (argc > 4 && !strcmp(argv[4], "dense")) nnue_set_sparse(false);  // the first hidden layer over every input
    FILE* f = fopen(argv[3], "r");
    if (!f) return printf("cannot read %s\n", argv[3]), 1;
    std::vector<Position> ps;
    char line[256];
    while (ps.size() < 64 && fgets(line, sizeof line, f)) {
      line[strcspn(line, ";\r\n")] = 0;
      Position q;
      Move m[MAX_MOVES];
      if (q.set_fen(line) && q.gen_moves(m)) ps.push_back(q);
    }
    fclose(f);
    if (ps.empty()) return printf("no positions\n"), 1;
    using clk = std::chrono::steady_clock;
    auto ns = [](clk::time_point a, u64 n) { return std::chrono::duration<double, std::nano>(clk::now() - a).count() / double(n); };
    std::vector<NnueAcc> accs(ps.size()), kids(ps.size());
    std::vector<Move> mv(ps.size());
    const int reps = 40000;
    auto t = clk::now();
    for (int r = 0; r < reps / 8; r++)
      for (size_t i = 0; i < ps.size(); i++) nnue_refresh(ps[i], &accs[i]);
    double refresh = ns(t, u64(reps / 8) * ps.size());
    for (size_t i = 0; i < ps.size(); i++) {
      Move m[MAX_MOVES];
      ps[i].gen_moves(m);
      mv[i] = m[0];
    }
    t = clk::now();
    for (int r = 0; r < reps; r++)
      for (size_t i = 0; i < ps.size(); i++) nnue_update(accs[i], ps[i], mv[i], &kids[i]);
    double update = ns(t, u64(reps) * ps.size());
    long long sum = 0;
    t = clk::now();
    for (int r = 0; r < reps; r++)
      for (size_t i = 0; i < ps.size(); i++)
        sum += nnue_evaluate_acc(accs[i], ps[i].stm, popcount(ps[i].pieces[0] | ps[i].pieces[1]));
    double eval = ns(t, u64(reps) * ps.size());
    printf("%s: hidden %d, %zu positions: refresh %.0f ns, update %.0f ns, evaluate %.0f ns (checksum %lld)\n", argv[2],
           nnue_hidden(), ps.size(), refresh, update, eval, sum);
#ifdef NNUE_PARTS
    {
      double at[5] = {0, 0, 0, 0, eval};
      for (int stage = 1; stage <= 3; stage++) {
        nnue_parts_stage = stage;
        t = clk::now();
        for (int r = 0; r < reps; r++)
          for (size_t i = 0; i < ps.size(); i++)
            sum += nnue_evaluate_acc(accs[i], ps[i].stm, popcount(ps[i].pieces[0] | ps[i].pieces[1]));
        at[stage] = ns(t, u64(reps) * ps.size());
      }
      nnue_parts_stage = 0;
      printf("  evaluate in parts: pattern sums %.0f ns, clip and list non-zero %.0f ns, first hidden layer %.0f ns, "
             "second layer and output %.0f ns (%lld)\n",
             at[1], at[2] - at[1], at[3] - at[2], at[4] - at[3], sum);
    }
#endif
    return 0;
  }

  if (!strcmp(cmd, "nneval")) {
    // the net's score for each FEN line of a file (parity with train.py)
    if (argc < 4 || !load_net(argv[2])) return printf("nneval NET FENFILE\n"), 1;
    FILE* f = fopen(argv[3], "r");
    if (!f) return printf("cannot read %s\n", argv[3]), 1;
    char line[256];
    while (fgets(line, sizeof line, f)) {
      char* semi = strchr(line, ';');
      if (semi) *semi = 0;
      line[strcspn(line, "\r\n")] = 0;
      Position q;
      if (q.set_fen(line)) printf("%d\n", nnue_evaluate(q));
    }
    fclose(f);
    return 0;
  }

  if (!strcmp(cmd, "label")) {
    // NNUE training labels: "FEN;result" lines (Black's view, from
    // texel-extract) -> "FEN;result;score", both from the side to move's
    // view, score from a search of N nodes. Shard K of S: every S-th line.
    if (argc < 5) return printf("label IN OUT NODES [K S]\n"), 1;
    u64 nodes = strtoull(argv[4], nullptr, 10);
    int k = argc > 5 ? atoi(argv[5]) : 0, shards = argc > 6 ? atoi(argv[6]) : 1;
    FILE* in = fopen(argv[2], "r");
    FILE* out = fopen(argv[3], "w");
    if (!in || !out) return printf("cannot open files\n"), 1;
    // Every position is searched from a clean slate (hash table, history,
    // killers), so a label does not depend on which positions the same
    // process searched before it - i.e. on the number of shards (TR2, 15
    // October: carried-over hash changed labels about as much as the 6-piece
    // tables did). 8 MB is ample for one search of this size and cheap to clear.
    tt_vec.assign(size_t(8) << 20, 0);
    tt.init(tt_vec.data(), tt_vec.size());
    search_init(&tt);
    char line[256];
    u64 n = 0, done = 0;
    while (fgets(line, sizeof line, in)) {
      if (int(n++ % u64(shards)) != k) continue;
      char* semi = strchr(line, ';');
      if (!semi) continue;
      *semi = 0;
      Position q;
      if (!q.set_fen(line)) continue;
      double res = atof(semi + 1);
      if (res >= 0 && q.stm == WHITE) res = 1.0 - res;  // a negative result = none (rcheck perturb)
      search_new_game();
      Limits lim;
      lim.nodes = nodes;
      SearchResult r = search(q, nullptr, 0, 0, lim, nullptr);
      int s = r.score;
      if (s > 2000) s = 2000;  // database / found wins: saturated anyway
      if (s < -2000) s = -2000;
      fprintf(out, "%s;%g;%d\n", line, res, s);
      done++;
    }
    fclose(in);
    fclose(out);
    fprintf(stderr, "shard %d/%d: %llu positions\n", k, shards, (unsigned long long)done);
    return 0;
  }

  if (!strcmp(cmd, "perturb")) {
    // Positions off the games' paths, like those a search evaluates: from
    // every EVERY-th "FEN;..." line play PLIES random legal moves and keep
    // the position if it is quiet with more than four pieces -> "FEN;-1"
    // (no game result: the trainer uses the search score alone for these).
    if (argc < 5) return printf("perturb IN OUT PLIES [EVERY] [SEED]\n"), 1;
    int plies = atoi(argv[4]), every = argc > 5 ? atoi(argv[5]) : 1;
    u64 rng = argc > 6 ? strtoull(argv[6], nullptr, 10) : 1;
    FILE* in = fopen(argv[2], "r");
    FILE* out = fopen(argv[3], "w");
    if (!in || !out) return printf("cannot open files\n"), 1;
    char line[256];
    u64 n = 0, kept = 0;
    while (fgets(line, sizeof line, in)) {
      if (n++ % u64(every)) continue;
      char* semi = strchr(line, ';');
      if (semi) *semi = 0;
      Position q;
      if (!q.set_fen(line)) continue;
      bool ok = true;
      for (int i = 0; i < plies && ok; i++) {
        Move m[MAX_MOVES];
        int k = q.gen_moves(m);
        if (!k) { ok = false; break; }
        rng = rng * 6364136223846793005ULL + 1442695040888963407ULL;
        q.make(m[(rng >> 33) % u64(k)]);
      }
      Move m[MAX_MOVES];
      if (!ok || popcount(q.pieces[0] | q.pieces[1]) <= 4 || q.has_capture() || q.can_capture(q.stm ^ 1) || !q.gen_moves(m))
        continue;
      char qf[160];
      q.to_fen(qf, sizeof qf);
      fprintf(out, "%s;-1\n", qf);
      kept++;
    }
    fclose(in);
    fclose(out);
    fprintf(stderr, "%llu positions kept\n", (unsigned long long)kept);
    return 0;
  }

  if (!strcmp(cmd, "texel-extract")) {
    // match logs -> quiet positions with the game's result (Black's view):
    // "FEN;1" / ";0.5" / ";0". Quiet = no capture for either side; more than
    // four pieces (the database knows those).
    u64 games = 0, out = 0;
    for (int i = 2; i < argc; i++) {
      FILE* f = fopen(argv[i], "r");
      if (!f) return printf("cannot read %s\n", argv[i]), 1;
      static char line[65536];
      while (fgets(line, sizeof line, f)) {
        if (line[0] != '[') continue;
        char* p = strchr(line, ']');
        if (!p) continue;
        char res[16], fen[160];
        if (sscanf(p + 2, "%15s", res) != 1) continue;
        char* e1 = strstr(p, " e1=");
        char* colon = strstr(p, " : ");
        if (!e1 || !colon) continue;
        if (sscanf(strchr(e1 + 4, ' ') + 1, "%159s", fen) != 1) continue;
        const char* score = !strcmp(res, "black") ? "1" : !strcmp(res, "white") ? "0" : "0.5";
        Position q;
        if (!q.set_fen(fen)) continue;
        games++;
        char* save = nullptr;
        for (char* tok = strtok_r(colon + 3, " \r\n", &save);; tok = strtok_r(nullptr, " \r\n", &save)) {
          if (popcount(q.pieces[0] | q.pieces[1]) > 4 && !q.has_capture() && !q.can_capture(q.stm ^ 1)) {
            char qf[160];
            q.to_fen(qf, sizeof qf);
            printf("%s;%s\n", qf, score);
            out++;
          }
          Move m;
          if (!tok || !parse_move(q, tok, &m)) break;
          q.make(m);
        }
      }
      fclose(f);
    }
    fprintf(stderr, "%llu games, %llu positions\n", (unsigned long long)games, (unsigned long long)out);
    return 0;
  }

  if (!strcmp(cmd, "texel")) {
    // Fit evaluation parameters to game results: minimise the mean squared
    // error between the result and 1/(1+10^(-K*eval/400)) by coordinate
    // descent (+-step per parameter, steps 8, 4, 2, 1). argv[3]: the
    // parameters to tune, comma separated name prefixes ("mo,kp,mob").
    if (argc < 3) return printf("texel positions.txt [prefixes] [passes]\n"), 1;
    std::vector<Position> pos_v;
    std::vector<float> res_v;
    {
      FILE* f = fopen(argv[2], "r");
      if (!f) return printf("cannot read %s\n", argv[2]), 1;
      char line[256];
      while (fgets(line, sizeof line, f)) {
        char* semi = strchr(line, ';');
        if (!semi) continue;
        *semi = 0;
        Position q;
        if (!q.set_fen(line)) continue;
        pos_v.push_back(q);
        res_v.push_back(float(atof(semi + 1)));
      }
      fclose(f);
    }
    const char* prefixes = argc > 3 ? argv[3] : "king,trade,back,run_,hunt,mob,ktrap,king_end,mo,kp";
    int passes = argc > 4 ? atoi(argv[4]) : 6;
    std::vector<int> tune;
    for (int i = 0; i < eval_param_count(); i++) {
      const char* name = eval_param(i).name;
      char list[512];
      snprintf(list, sizeof list, "%s", prefixes);
      char* save = nullptr;
      for (char* t = strtok_r(list, ",", &save); t; t = strtok_r(nullptr, ",", &save)) {
        size_t n = strlen(t);
        // "king" means exactly king; "mo"/"kp"/"run_" are prefixes of numbered/suffixed names
        bool prefix = t[n - 1] == '_' || !strcmp(t, "mo") || !strcmp(t, "kp");
        if (prefix ? !strncmp(name, t, n) && (t[n - 1] == '_' || (name[n] >= '0' && name[n] <= '9'))
                   : !strcmp(name, t)) {
          tune.push_back(i);
          break;
        }
      }
    }
    printf("%zu positions, tuning %zu parameters\n", pos_v.size(), tune.size());
    evaluate(pos_v[0]);  // one-time tables before the threads
    int nt = int(std::max(1u, std::thread::hardware_concurrency()));
    double K = 1.0;
    auto error = [&](double k) {
      std::vector<double> part(nt, 0.0);
      std::vector<std::thread> th;
      for (int t = 0; t < nt; t++)
        th.emplace_back([&, t] {
          double e = 0;
          for (size_t i = size_t(t); i < pos_v.size(); i += size_t(nt)) {
            int v = evaluate(pos_v[i]);
            if (pos_v[i].stm == WHITE) v = -v;
            double p = 1.0 / (1.0 + pow(10.0, -k * v / 400.0));
            e += (res_v[i] - p) * (res_v[i] - p);
          }
          part[t] = e;
        });
      for (auto& x : th) x.join();
      double e = 0;
      for (double x : part) e += x;
      return e / double(pos_v.size());
    };
    // K: the scale that fits best with the starting weights
    double best_e = 1e9;
    for (double k = 0.2; k <= 4.0; k += 0.05) {
      double e = error(k);
      if (e < best_e) { best_e = e; K = k; }
    }
    printf("K %.2f, error %.6f\n", K, best_e);
    std::vector<int> start(eval_param_count());
    for (int i = 0; i < eval_param_count(); i++) start[i] = *eval_param(i).value;
    for (int step : {8, 4, 2, 1})
      for (int pass = 0; pass < passes; pass++) {
        int improved = 0;
        for (int i : tune) {
          int* v = eval_param(i).value;
          int orig = *v;
          for (int dir : {+1, -1}) {
            *v = orig + dir * step;
            double e = error(K);
            if (e < best_e) {
              best_e = e;
              improved++;
              break;
            }
            *v = orig;
          }
        }
        printf("step %d pass %d: error %.6f, %d changed\n", step, pass + 1, best_e, improved);
        fflush(stdout);
        if (!improved) break;
      }
    printf("changed parameters (setoption form):\n");
    for (int i = 0; i < eval_param_count(); i++)
      if (*eval_param(i).value != start[i]) printf("param %s %d   (was %d)\n", eval_param(i).name, *eval_param(i).value, start[i]);
    return 0;
  }

  if (!strcmp(cmd, "bbtest")) {
    // the shift-based board code against plain neighbour-table loops
    int bad = 0;
    for (int s = 0; s < 32; s++)
      for (int d = 0; d < 4; d++) {
        int t = NEIGHBOUR[s][d];
        if (step_dir(sqbit(s), d) != (t < 0 ? 0u : sqbit(t))) bad++, printf("step %d dir %d wrong\n", s + 1, d);
      }
    u64 rng = 99;
    auto rnd = [&rng]() { return u32((rng = rng * 6364136223846793005ull + 1442695040888963407ull) >> 33); };
    for (int k = 0; k < 2000000; k++) {
      Position p{};
      u32 occ = rnd() & rnd();  // ~quarter of the squares
      for (u32 b = occ; b; b &= b - 1) {
        int s = lsb(b), c = rnd() & 1;
        p.pieces[c] |= sqbit(s);
        if ((rnd() & 3) == 0 || (c == BLACK && s >= 28) || (c == WHITE && s < 4)) p.kings |= sqbit(s);
      }
      p.stm = rnd() & 1;
      p.key = p.compute_key();
      for (int c = 0; c < 2; c++) {
        int mob = 0;
        bool cap = false;
        for (u32 b = p.pieces[c]; b; b &= b - 1) {
          int s = lsb(b);
          bool king = (p.kings >> s) & 1;
          int d0 = king ? 0 : (c == BLACK ? 2 : 0), d1 = king ? 4 : d0 + 2;
          for (int d = d0; d < d1; d++) {
            int t = NEIGHBOUR[s][d];
            if (t < 0) continue;
            if (p.empty() & sqbit(t)) mob++;
            else if (p.pieces[c ^ 1] & sqbit(t)) {
              int l = NEIGHBOUR[t][d];
              cap |= l >= 0 && (p.empty() & sqbit(l));
            }
          }
        }
        if (mob != p.mobility(c) || cap != p.can_capture(c)) {
          if (bad++ < 5) {
            char fen[128];
            p.to_fen(fen, sizeof fen);
            printf("%s colour %d: mobility %d/%d capture %d/%d\n", fen, c, p.mobility(c), mob, p.can_capture(c), cap);
          }
        }
      }
    }
    printf("bbtest: %d wrong\n", bad);
    return bad ? 1 : 0;
  }
  if (!strcmp(cmd, "egcheck")) {  // same as the board's serial "egcheck N"
    u32 step = argc > 2 ? u32(atoi(argv[2])) : 97;
    u64 n;
    u32 t0 = engine_now_ms();
    u32 h = egdb_checksum(step, &n);
    printf("egcheck step %u: %llu probes, checksum %08x, %u ms\n", step, (unsigned long long)n, h,
           unsigned(engine_now_ms() - t0));
    return 0;
  }
  if (!strcmp(cmd, "convtest")) {
    // random won database positions (5 pieces if present), played out
    // engine v engine under the game's rules (repetition, 40 moves): does
    // the winner actually win?
    int games = argc > 2 ? atoi(argv[2]) : 50;
    u32 ms = argc > 3 ? u32(atoi(argv[3])) : 100;
    int pieces = argc > 4 ? atoi(argv[4]) : egdb_max_pieces();
    u64 rng = 12345;
    auto rnd = [&rng]() { return (rng = rng * 6364136223846793005ull + 1442695040888963407ull) >> 33; };
    int won = 0, played = 0, total_plies = 0;
    while (played < games) {
      Position p{};  // random placement of `pieces` pieces
      u32 used = 0;
      int nb = 1 + int(rnd() % (pieces - 1));
      for (int k = 0; k < pieces; k++) {
        int s;
        do s = int(rnd() % 32); while (used & sqbit(s));
        used |= sqbit(s);
        int c = k < nb ? BLACK : WHITE;
        bool king = rnd() % 2 || (c == BLACK && s >= 28) || (c == WHITE && s < 4);
        p.pieces[c] |= sqbit(s);
        if (king) p.kings |= sqbit(s);
      }
      p.stm = int(rnd() % 2);
      p.key = p.compute_key();
      int d, r = egdb_probe(p, &d);
      if (r != EG_WIN || p.has_capture()) continue;
      int winner = p.stm;
      Position start = p;
      search_new_game();
      static u64 hist[1024];
      int nh = 0, rev = 0, result = 2, ply = 0;
      for (; ply < 400; ply++) {
        Move moves[MAX_MOVES];
        if (!p.gen_moves(moves)) { result = p.stm ^ 1; break; }
        int reps = 0;
        for (int i = nh - 2; i >= 0 && i >= nh - rev; i -= 2) reps += hist[i] == p.key;
        if (reps >= 2 || rev >= 80) break;
        hist[nh++] = p.key;
        Limits lim;
        lim.soft_ms = lim.hard_ms = ms;
        SearchResult sr = search(p, hist, nh - 1, rev, lim, nullptr);
        if (getenv("CONV_VERBOSE")) {
          char mv[64], fen[128];
          move_to_text(sr.best, nullptr, mv, sizeof mv);
          p.to_fen(fen, sizeof fen);
          int dd, rr = egdb_probe(p, &dd);
          printf("  %s  db %d/%d  plays %s score %d depth %d\n", fen, rr, dd, mv, sr.score, sr.depth);
        }
        rev = p.make(sr.best) ? 0 : rev + 1;
      }
      if (getenv("CONV_VERBOSE")) {
        char fen[128];
        start.to_fen(fen, sizeof fen);
        printf("start %s\n", fen);
      }
      played++;
      if (result == winner) won++, total_plies += ply;
      else {
        char fen[128];
        p.to_fen(fen, sizeof fen);
        printf("not converted (%s after %d plies): ends %s\n", result == 2 ? "draw" : "lost", ply, fen);
      }
    }
    printf("convtest %d pieces: %d / %d won, %.1f plies average\n", pieces, won, played,
           won ? double(total_plies) / won : 0.0);
    return 0;
  }
  if (!strcmp(cmd, "egtest")) {
    // every k-th slot of every class: the probe against the builder's raw values
    int step = argc > 2 ? atoi(argv[2]) : 7;
    const char* dir = argc > 3 ? argv[3] : "egdb-data";
    if (!egdb_max_pieces()) return printf("no egdb\n"), 1;
    u64 checked = 0, bad = 0;
    for (int bm = 0; bm <= 6; bm++)
      for (int bk = 0; bm + bk <= 6; bk++)
        for (int wm = 0; bm + bk + wm <= 6; wm++)
          for (int wk = 0; bm + bk + wm + wk <= 6; wk++) {
            EgClass c{u8(bm), u8(bk), u8(wm), u8(wk)};
            if (bm + bk == 0 || wm + wk == 0 || !eg_canonical(c) || c.pieces() > egdb_max_pieces()) continue;
            char path[256];
            snprintf(path, sizeof path, "%s/%d%d%d%d.raw", dir, bm, bk, wm, wk);
            FILE* f = fopen(path, "rb");
            if (!f) return printf("missing %s\n", path), 1;
            u64 n = eg_class_size(c);
            std::vector<int16_t> v(n);
            fread(v.data(), 2, n, f);
            fclose(f);
            u64 cb = 0;
            for (u64 i = u64(bm * 3 + wk) % step; i < n; i += step) {
              Position p;
              if (v[i] == INT16_MIN || !eg_unindex(c, i, &p)) continue;
              int want = v[i] > 0 ? EG_WIN : v[i] < 0 ? EG_LOSS : EG_DRAW;
              int want_d = v[i] > 0 ? v[i] : v[i] < 0 ? -v[i] - 1 : -1;
              int d, got = egdb_probe(p, &d);
              bool dtw = c.pieces() <= egdb_dtw_pieces();
              checked++;
              if (got != want || (dtw && d != want_d)) {
                if (cb++ < 3) {
                  char fen[128];
                  p.to_fen(fen, sizeof fen);
                  printf("MISMATCH %s: want %d/%d got %d/%d\n", fen, want, want_d, got, d);
                }
              }
            }
            bad += cb;
          }
    EgdbStats st = egdb_stats();
    printf("egtest: %llu positions checked, %llu wrong (%llu block loads)\n", (unsigned long long)checked,
           (unsigned long long)bad, (unsigned long long)st.block_loads);
    return bad ? 1 : 0;
  }
  printf("commands: perft [d] [fen] | go [ms] [fen] | bench [d] | selfplay N [ms] | egtest [step]\n");
  return 1;
}
