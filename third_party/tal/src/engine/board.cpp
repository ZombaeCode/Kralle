// Retro Checkers - position, move generation, make, notation, perft.
#include "board.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int8_t NEIGHBOUR[32][4];
const u32 PROMO_ROW[2] = {0xF0000000u, 0x0000000Fu};  // Black crowns on row 7, White on row 0

static u64 ZOBRIST[2][2][32];  // colour, king, square
static u64 ZOBRIST_SIDE;

static int square_at(int r, int c) {
  if (r < 0 || r > 7 || c < 0 || c > 7 || !((r + c) & 1)) return -1;
  return r * 4 + c / 2;
}

void board_init() {
  static const int DR[4] = {-1, -1, 1, 1}, DC[4] = {-1, 1, -1, 1};
  for (int s = 0; s < 32; s++)
    for (int d = 0; d < 4; d++) NEIGHBOUR[s][d] = int8_t(square_at(row_of(s) + DR[d], col_of(s) + DC[d]));
  u64 x = 0x9E3779B97F4A7C15ull;  // splitmix64
  auto next = [&x]() {
    u64 z = (x += 0x9E3779B97F4A7C15ull);
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
    return z ^ (z >> 31);
  };
  for (int c = 0; c < 2; c++)
    for (int k = 0; k < 2; k++)
      for (int s = 0; s < 32; s++) ZOBRIST[c][k][s] = next();
  ZOBRIST_SIDE = next();
}

u64 Position::compute_key() const {
  u64 k = stm == WHITE ? ZOBRIST_SIDE : 0;
  for (int c = 0; c < 2; c++)
    for (u32 b = pieces[c]; b; b &= b - 1) {
      int s = lsb(b);
      k ^= ZOBRIST[c][(kings >> s) & 1][s];
    }
  return k;
}

void Position::set_start() {
  pieces[BLACK] = 0x00000FFFu;  // PDN 1-12
  pieces[WHITE] = 0xFFF00000u;  // PDN 21-32
  kings = 0;
  stm = BLACK;
  key = compute_key();
}

// ---------------------------------------------------------------- FEN

bool Position::set_fen(const char* fen) {
  Position p{};
  const char* s = fen;
  while (*s == ' ' || *s == '"') s++;
  if (*s == 'B' || *s == 'b') p.stm = BLACK;
  else if (*s == 'W' || *s == 'w') p.stm = WHITE;
  else return false;
  s++;
  while (*s) {
    if (*s != ':') { s++; continue; }
    s++;
    int colour;
    if (*s == 'B' || *s == 'b') colour = BLACK;
    else if (*s == 'W' || *s == 'w') colour = WHITE;
    else return false;
    s++;
    // comma separated squares, K prefix for kings, ranges a-b
    while (*s && *s != ':' && *s != '.' && *s != '"' && *s != ' ') {
      bool king = false;
      if (*s == 'K' || *s == 'k') { king = true; s++; }
      if (*s < '0' || *s > '9') return false;
      int a = int(strtol(s, (char**)&s, 10)), b = a;
      if (*s == '-') { s++; b = int(strtol(s, (char**)&s, 10)); }
      if (a < 1 || b > 32 || a > b) return false;
      for (int q = a; q <= b; q++) {
        p.pieces[colour] |= sqbit(q - 1);
        if (king) p.kings |= sqbit(q - 1);
      }
      if (*s == ',') s++;
    }
  }
  if (p.pieces[0] & p.pieces[1]) return false;
  p.key = p.compute_key();
  *this = p;
  return true;
}

void Position::to_fen(char* out, int size) const {
  int n = snprintf(out, size, "%c", stm == BLACK ? 'B' : 'W');
  for (int c = WHITE; c >= BLACK; c--) {
    n += snprintf(out + n, n < size ? size - n : 0, ":%c", c == BLACK ? 'B' : 'W');
    bool first = true;
    for (u32 b = pieces[c]; b; b &= b - 1) {
      int s = lsb(b);
      n += snprintf(out + n, n < size ? size - n : 0, "%s%s%d", first ? "" : ",", (kings >> s) & 1 ? "K" : "", s + 1);
      first = false;
    }
  }
}

// ---------------------------------------------------------------- move generation

namespace {

struct Gen {
  Move* out;
  Path* paths;
  int n;
  u32 opp, free_sq;  // free_sq: empty squares plus the mover's start square
  int from, colour;
  bool king;
  u8 path[MAX_ROUTE];

  void emit(int to, u32 caps, int len) {
    for (int i = 0; i < n; i++)  // the same capture by another route
      if (out[i].captures == caps && out[i].to == to && out[i].from == from) return;
    if (n >= MAX_MOVES) return;
    out[n] = Move{caps, u8(from), u8(to)};
    if (paths) {
      paths[n].n = u8(len);
      memcpy(paths[n].sq, path, len);
    }
    n++;
  }

  void jumps(int cur, u32 caps, int len) {
    bool any = false;
    int d0 = king ? 0 : (colour == BLACK ? 2 : 0), d1 = king ? 4 : d0 + 2;
    for (int d = d0; d < d1; d++) {
      int mid = NEIGHBOUR[cur][d];
      if (mid < 0 || !(opp & sqbit(mid)) || (caps & sqbit(mid))) continue;
      int land = NEIGHBOUR[mid][d];
      if (land < 0 || !(free_sq & sqbit(land)) || len >= MAX_ROUTE) continue;
      any = true;
      path[len] = u8(land);
      u32 c2 = caps | sqbit(mid);
      if (!king && (PROMO_ROW[colour] & sqbit(land))) emit(land, c2, len + 1);  // crowned: the move ends
      else jumps(land, c2, len + 1);
    }
    if (!any && caps) emit(cur, caps, len);
  }
};

}  // namespace

// Whole-board tests by direction: a capture is an enemy piece one step away
// with an empty square one step beyond it.
bool Position::can_capture(int c) const {
  u32 opp = pieces[c ^ 1], emp = empty();
  for (int d = 0; d < 4; d++)
    if (step_dir(step_dir(movers(c, d), d) & opp, d) & emp) return true;
  return false;
}

int Position::mobility(int c) const {
  u32 emp = empty();
  int n = 0;
  for (int d = 0; d < 4; d++) n += popcount(step_dir(movers(c, d), d) & emp);
  return n;
}

int Position::gen_moves(Move* out, Path* paths) const {
  int us = stm;
  u32 emp = empty();
  if (has_capture()) {  // captures only, with all their routes
    Gen g;
    g.out = out;
    g.paths = paths;
    g.n = 0;
    g.opp = pieces[us ^ 1];
    g.colour = us;
    for (u32 b = pieces[us]; b; b &= b - 1) {
      int s = lsb(b);
      g.from = s;
      g.king = (kings >> s) & 1;
      g.free_sq = emp | sqbit(s);
      g.jumps(s, 0, 0);
    }
    return g.n;
  }
  int n = 0;
  for (int d = 0; d < 4; d++)
    for (u32 t = step_dir(movers(us, d), d) & emp; t && n < MAX_MOVES; t &= t - 1) {
      int to = lsb(t);
      out[n] = Move{0, u8(NEIGHBOUR[to][3 - d]), u8(to)};
      if (paths) {
        paths[n].n = 1;
        paths[n].sq[0] = u8(to);
      }
      n++;
    }
  return n;
}

bool Position::make(const Move& m) {
  int us = stm, them = us ^ 1;
  u32 fb = sqbit(m.from), tb = sqbit(m.to);
  bool king = kings & fb;
  // (a king can jump round a closed loop back to its own square: from == to)
  pieces[us] = (pieces[us] & ~fb) | tb;
  key ^= ZOBRIST[us][king][m.from] ^ ZOBRIST[us][king][m.to];
  if (king) {
    kings = (kings & ~fb) | tb;
  } else if (tb & PROMO_ROW[us]) {
    kings |= tb;
    key ^= ZOBRIST[us][0][m.to] ^ ZOBRIST[us][1][m.to];
  }
  for (u32 c = m.captures; c; c &= c - 1) {
    int s = lsb(c);
    key ^= ZOBRIST[them][(kings >> s) & 1][s];
  }
  pieces[them] &= ~m.captures;
  kings &= ~m.captures;
  stm = them;
  key ^= ZOBRIST_SIDE;
  return !king || m.captures;
}

// ---------------------------------------------------------------- notation

void move_to_text(const Move& m, const Path* p, char* out, int size) {
  if (!m.captures) {
    snprintf(out, size, "%d-%d", m.from + 1, m.to + 1);
    return;
  }
  int n = snprintf(out, size, "%d", m.from + 1);
  if (p && p->n > 1) {
    for (int i = 0; i < p->n && n < size; i++) n += snprintf(out + n, size - n, "x%d", p->sq[i] + 1);
  } else {
    snprintf(out + n, n < size ? size - n : 0, "x%d", m.to + 1);
  }
}

bool parse_move(const Position& pos, const char* text, Move* out) {
  Move moves[MAX_MOVES];
  Path paths[MAX_MOVES];
  int n = pos.gen_moves(moves, paths);
  char buf[64];
  for (int i = 0; i < n; i++) {  // full path first, then the short form
    move_to_text(moves[i], &paths[i], buf, sizeof buf);
    if (!strcmp(buf, text)) { *out = moves[i]; return true; }
  }
  for (int i = 0; i < n; i++) {
    move_to_text(moves[i], nullptr, buf, sizeof buf);
    if (!strcmp(buf, text)) { *out = moves[i]; return true; }
  }
  return false;
}

// ---------------------------------------------------------------- perft

u64 perft(const Position& pos, int depth) {
  Move moves[MAX_MOVES];
  int n = pos.gen_moves(moves);
  if (depth <= 1) return depth <= 0 ? 1 : u64(n);
  u64 total = 0;
  for (int i = 0; i < n; i++) {
    Position p = pos;
    p.make(moves[i]);
    total += perft(p, depth - 1);
  }
  return total;
}
