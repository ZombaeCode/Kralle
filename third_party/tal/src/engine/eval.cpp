// Retro Checkers - static evaluation.
//
// Terms, Black's view (White's squares mirror as 31 - s):
//  - material, man 100, king KING (+ KING_END more as the board empties),
//    plus a bonus for trading down when ahead;
//  - men: centre control while the board is full, advancement as it empties
//    (tables scaled by OPEN / END percent);
//  - the back row (the "bridge", PDN 1 and 3 for Black) while the opponent
//    has no king to come and break it (BACK percent);
//  - kings: centralised is better, edges worse (KPST percent);
//  - runaway men: a man with nothing in front of it that can be stopped;
//  - ending technique: the side ahead brings its kings to the enemy pieces;
//  - mobility (plain moves, 4 per move) and side to move (off).
// Defaults from self-play SPRTs (2026-10-03, 200k nodes/move): mobility 4,
// ending man table off (end 0), trade bonus doubled, bridge doubled -
// together +168 Elo over the first hand-set weights, end 0 another +45.
// Man and king tables and ktrap: Texel fit on 653k quiet positions from
// 8000 self-play games (texel-data/, rcheck texel), +163 +- 57 in SPRT.
// (The king table sits ~35 below zero: a king is worth ~1.0 man, not 1.35.)
// Round 2 (1.29M positions, scalars too, mobility kept at 4): +21.8 +- 14.4.
// Every weight is a named parameter (eval_set_param) so self-play can test
// changes without a rebuild (tools/match.py --o1 "param NAME VALUE").
#include "eval.h"
#include "nnue.h"
#include <stdio.h>
#include <string.h>

namespace {

int P_KING = 135, P_KING_END = -8, P_TRADE = 90, P_OPEN = 100, P_END = 0, P_BACK = 192, P_RUN_BASE = -8,
    P_RUN_ROW = 6, P_KPST = 100, P_HUNT = -11, P_MOB = 4, P_STM = 0, P_DRAWISH = 4, P_KTRAP = -13;

const EvalParam SCALARS[] = {
    {"king", &P_KING},         {"king_end", &P_KING_END}, {"trade", &P_TRADE}, {"open", &P_OPEN},
    {"end", &P_END},           {"back", &P_BACK},         {"run_base", &P_RUN_BASE}, {"run_row", &P_RUN_ROW},
    {"kpst", &P_KPST},         {"hunt", &P_HUNT},         {"mob", &P_MOB},     {"stm", &P_STM},
    {"drawish", &P_DRAWISH},   {"ktrap", &P_KTRAP},
};
enum { NSCALARS = sizeof SCALARS / sizeof SCALARS[0], NPARAMS = NSCALARS + 28 + 32 };

// Men, by square from Black's side (row 0 = Black's back row). Opening:
// centre squares; ending: get to the crowning row.
int MAN_OPEN[32] = {  // params mo1..mo28 (by square, Black's side)
      42,   80,   50,   -4,  //  1- 4 back row (+ the bridge on 1 and 3)
      10,   30,   38,    6,  //  5- 8
      -2,   12,  -10,   -4,  //  9-12
     -10,  -17,   -6,  -26,  // 13-16
     -18,  -37,  -26,  -29,  // 17-20
     -29,   -6,  -17,  -38,  // 21-24
       6,   11,   -3,  -67,  // 25-28
       0,    0,    0,    0,  // 29-32 (crowned, never a man)
};
const int BRIDGE = 10;  // each of PDN 1 and 3 (Black), 30 and 32 (White)
const int MAN_END[32] = {
    0,  0,  0,  0,   //
    4,  4,  4,  4,   //
    8,  8,  8,  8,   //
    12, 12, 12, 12,  //
    18, 18, 18, 18,  //
    26, 26, 26, 26,  //
    36, 36, 36, 36,  //
    0,  0,  0,  0,   //
};
int KING_PST[32] = {  // params kp1..kp32
     -49,  -31,  -44,  -59,  //  1- 4
     -44,  -33,  -31,  -43,  //  5- 8
     -32,  -18,  -23,  -38,  //  9-12
     -32,  -21,  -18,  -32,  // 13-16
     -29,  -23,  -29,  -26,  // 17-20
     -30,  -30,  -27,  -31,  // 21-24
     -33,  -31,  -32,  -29,  // 25-28
     -53,  -28,  -29,  -33,  // 29-32
};

int dist(int a, int b) {
  int dr = row_of(a) - row_of(b), dc = col_of(a) - col_of(b);
  if (dr < 0) dr = -dr;
  if (dc < 0) dc = -dc;
  return dr > dc ? dr : dc;
}

// Squares in front of a man (the rows it still has to cross, within reach
// of the diagonal cone) - for Black men, by square; White's by mirroring.
u32 cone_black[32];
bool cones_ready;

void init_cones() {
  for (int s = 0; s < 32; s++) {
    u32 c = 0;
    for (int t = 0; t < 32; t++) {
      int dr = row_of(t) - row_of(s), dc = col_of(t) - col_of(s);
      if (dc < 0) dc = -dc;
      if (dr > 0 && dc <= dr) c |= sqbit(t);
    }
    cone_black[s] = c;
  }
  cones_ready = true;
}

// Mirror a set of squares: s <-> 31 - s (the board turned round).
inline u32 rev32(u32 x) {
  x = ((x >> 1) & 0x55555555u) | ((x & 0x55555555u) << 1);
  x = ((x >> 2) & 0x33333333u) | ((x & 0x33333333u) << 2);
  x = ((x >> 4) & 0x0F0F0F0Fu) | ((x & 0x0F0F0F0Fu) << 4);
  x = ((x >> 8) & 0x00FF00FFu) | ((x & 0x00FF00FFu) << 8);
  return (x >> 16) | (x << 16);
}

// One side's positional terms, the board seen from that side (its men
// moving towards row 7).
int side_terms(u32 men, u32 kings, u32 opp_all, bool opp_has_kings, int phase /*0 open..24 end*/) {
  int s_open = 0, s_end = 0;
  for (u32 b = men; b; b &= b - 1) {
    int s = lsb(b);
    s_open += MAN_OPEN[s] * P_OPEN / 100;
    s_end += MAN_END[s] * P_END / 100;
    // runaway: nothing of the opponent's in front and the way is clear
    if (!(cone_black[s] & opp_all)) s_end += P_RUN_BASE + P_RUN_ROW * row_of(s);
  }
  int bridge = BRIDGE * P_BACK / 100 * (((men >> 0) & 1) + ((men >> 2) & 1));
  s_open += opp_has_kings ? bridge / 2 : bridge;
  int v = (s_open * (24 - phase) + s_end * phase) / 24;
  for (u32 b = kings; b; b &= b - 1) v += KING_PST[lsb(b)] * P_KPST / 100;
  return v;
}

}  // namespace

// The scalars, then the table entries by square: mo1..mo28 (men, opening
// table, Black's side; White mirrors) and kp1..kp32 (kings).
static EvalParam params_[NPARAMS];
static char table_names_[60][6];

static void init_params() {
  if (params_[0].name) return;
  int n = 0;
  for (const EvalParam& p : SCALARS) params_[n++] = p;
  for (int s = 0; s < 28; s++) {
    snprintf(table_names_[s], 6, "mo%d", s + 1);
    params_[n++] = EvalParam{table_names_[s], &MAN_OPEN[s]};
  }
  for (int s = 0; s < 32; s++) {
    snprintf(table_names_[28 + s], 6, "kp%d", s + 1);
    params_[n++] = EvalParam{table_names_[28 + s], &KING_PST[s]};
  }
}

int eval_param_count() { return NPARAMS; }
const EvalParam& eval_param(int i) {
  init_params();
  return params_[i];
}

bool eval_set_param(const char* name, int value) {
  init_params();
  for (const EvalParam& p : params_)
    if (!strcmp(p.name, name)) {
      *p.value = value;
      return true;
    }
  return false;
}

int win_progress(const Position& pos, int winner) {
  int loser = winner ^ 1, v = 0;
  // men: every row nearer the crown
  for (u32 b = pos.men(winner); b; b &= b - 1) {
    int r = row_of(lsb(b));
    v += 12 * (winner == BLACK ? r : 7 - r);
  }
  // the loser's men going forward is the loser's progress (towards kings)
  for (u32 b = pos.men(loser); b; b &= b - 1) {
    int r = row_of(lsb(b));
    v -= 6 * (loser == BLACK ? r : 7 - r);
  }
  // hunters close to their prey, prey kept out of the double corners
  // (PDN 1/5 and 28/32 - squares 0, 4, 27, 31)
  u32 hunters = pos.kings_of(winner);
  const u32 DOUBLE_CORNERS = sqbit(0) | sqbit(4) | sqbit(27) | sqbit(31);
  for (u32 p = pos.pieces[loser]; p; p &= p - 1) {
    int s = lsb(p), best = 8;
    for (u32 h = hunters; h; h &= h - 1) {
      int d = dist(lsb(h), s);
      if (d < best) best = d;
    }
    if (hunters) v -= 10 * best;
    if ((pos.kings & sqbit(s)) && (DOUBLE_CORNERS & sqbit(s))) v -= 25;
  }
  for (u32 h = hunters; h; h &= h - 1) v += KING_PST[lsb(h)];
  // more kings = more power; material changes are conversions anyway
  v += 30 * popcount(pos.kings_of(winner));
  if (v > 350) v = 350;
  if (v < -350) v = -350;
  return v;
}

bool eval_use_nnue = false;

int evaluate(const Position& pos) {
  if (eval_use_nnue && nnue_ready()) return nnue_evaluate(pos);
  if (!cones_ready) init_cones();
  u32 bm = pos.men(BLACK), wm = pos.men(WHITE), bk = pos.kings_of(BLACK), wk = pos.kings_of(WHITE);
  int nbm = popcount(bm), nwm = popcount(wm), nbk = popcount(bk), nwk = popcount(wk);
  int n = nbm + nwm + nbk + nwk;
  int phase = 24 - n;  // 0 with all pieces on, 22 with two left
  if (phase < 0) phase = 0;
  int king = P_KING + P_KING_END * phase / 24;
  int b = MAN_VALUE * nbm + king * nbk, w = MAN_VALUE * nwm + king * nwk;
  int v = b - w;
  // trade down when ahead (pieces off favour the bigger army)
  v += (b - w) * (24 - n) * P_TRADE / 1000;

  v += side_terms(bm, bk, pos.pieces[WHITE], nwk > 0, phase);
  v -= side_terms(rev32(wm), rev32(wk), rev32(pos.pieces[BLACK]), nbk > 0, phase);
  if (P_MOB) v += P_MOB * (pos.mobility(BLACK) - pos.mobility(WHITE));
  if (P_KTRAP && (bk | wk)) {  // kings with nowhere to go (no step to an empty square)
    u32 emp = pos.empty(), free_b = 0, free_w = 0;
    for (int d = 0; d < 4; d++) {
      free_b |= step_dir(step_dir(bk, d) & emp, 3 - d);
      free_w |= step_dir(step_dir(wk, d) & emp, 3 - d);
    }
    v -= P_KTRAP * (popcount(bk & ~free_b) - popcount(wk & ~free_w));
  }

  // ending technique: the side ahead hunts with its kings
  if (b != w && n <= 10 && P_HUNT) {
    int strong = b > w ? BLACK : WHITE;
    u32 hunters = pos.kings_of(strong), prey = pos.pieces[strong ^ 1];
    int d = 0, k = 0;
    for (u32 h = hunters; h; h &= h - 1)
      for (u32 p = prey; p; p &= p - 1) {
        d += dist(lsb(h), lsb(p));
        k++;
      }
    if (k) {
      int bonus = P_HUNT - 3 * d / k;
      v += strong == BLACK ? bonus : -bonus;
    }
  }
  // only kings, level material: drawish
  if (!bm && !wm && nbk == nwk && P_DRAWISH > 1) v /= P_DRAWISH;
  v = pos.stm == BLACK ? v : -v;
  return v + P_STM;
}
