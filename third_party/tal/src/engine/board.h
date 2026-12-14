// Retro Checkers - English draughts (American checkers) position and moves.
//
// The 32 playable squares are numbered as in PDN minus one: square s (0..31)
// is PDN square s+1. Row r = s / 4 runs from the top (Black's back row, PDN
// 1-4) to the bottom (White's back row, PDN 29-32); column c = 2*(s%4) + 1 on
// even rows, 2*(s%4) on odd rows (seen with White at the bottom, a1 = PDN 29).
//
// Rules: Black moves first. Men move and capture diagonally forward only,
// kings one square in any diagonal direction. Captures are compulsory and a
// capture must be completed, but any capturing sequence may be chosen (no
// majority rule). A man that reaches the far row during a capture is crowned
// and the move ends there. Jumped pieces leave the board at the end of the
// move (they cannot be jumped twice and block landing until then). A side
// with no legal move loses.
#pragma once
#include <stdint.h>

typedef uint8_t u8;
typedef uint32_t u32;
typedef uint64_t u64;

enum { BLACK = 0, WHITE = 1 };
// Move list capacity. English draughts positions have far fewer moves (the
// known maximum is in the twenties); this leaves room for capture variants.
enum { MAX_MOVES = 64, MAX_ROUTE = 16 };

inline u32 sqbit(int s) { return u32(1) << s; }
inline int row_of(int s) { return s >> 2; }
inline int col_of(int s) { return 2 * (s & 3) + ((s >> 2) & 1 ? 0 : 1); }
inline int lsb(u32 b) { return __builtin_ctz(b); }
inline int popcount(u32 b) { return __builtin_popcount(b); }

// A move: from, to and the set of jumped squares (empty for a plain move).
struct Move {
  u32 captures;
  u8 from, to;
  bool operator==(const Move& o) const { return captures == o.captures && from == o.from && to == o.to; }
  bool operator!=(const Move& o) const { return !(*this == o); }
  bool is_null() const { return from == to && !captures; }
};

// The squares a capture lands on in turn (for showing it and for touch
// input); n = 1 for a plain move (just the destination).
struct Path {
  u8 n;
  u8 sq[MAX_ROUTE];
};

// Neighbour square in direction d (0 up-left, 1 up-right, 2 down-left,
// 3 down-right, "up" = towards row 0), or -1 off the board. The opposite
// direction of d is 3 - d.
extern int8_t NEIGHBOUR[32][4];

// One diagonal step in direction d for every square of a set at once;
// squares that would leave the board drop out. Even rows (0, 2, ..) hold
// columns 1, 3, 5, 7, odd rows columns 0, 2, 4, 6, so the index step
// depends on the row: down-left is +4 from an even row, +3 from an odd one.
inline u32 step_dir(u32 b, int d) {
  switch (d) {
    case 0: return ((b & 0x0F0F0F00u) >> 4) | ((b & 0xE0E0E0E0u) >> 5);  // up-left
    case 1: return ((b & 0x07070700u) >> 3) | ((b & 0xF0F0F0F0u) >> 4);  // up-right
    case 2: return ((b & 0x0F0F0F0Fu) << 4) | ((b & 0x00E0E0E0u) << 3);  // down-left
    default: return ((b & 0x07070707u) << 5) | ((b & 0x00F0F0F0u) << 4);  // down-right
  }
}
extern const u32 PROMO_ROW[2];  // the row each colour's men are crowned on

void board_init();  // tables and Zobrist keys, once at start

struct Position {
  u32 pieces[2];  // by colour
  u32 kings;      // both colours
  int stm;        // side to move
  u64 key;        // Zobrist

  u32 empty() const { return ~(pieces[0] | pieces[1]); }
  u32 men(int c) const { return pieces[c] & ~kings; }
  u32 kings_of(int c) const { return pieces[c] & kings; }

  void set_start();
  // PDN FEN, e.g. "B:W21,22,23,24,25,26,27,28,29,30,31,32:B1,2,3,4,5,6,7,8,9,10,11,12"
  // (K before a square number = king, ranges like 1-12 allowed).
  bool set_fen(const char* fen);
  void to_fen(char* out, int size) const;
  u64 compute_key() const;

  // Legal moves (captures only, if any). Optional paths, one per move.
  int gen_moves(Move* out, Path* paths = nullptr) const;
  bool has_capture() const { return can_capture(stm); }
  bool can_capture(int c) const;  // could colour c capture, if it were to move
  int mobility(int c) const;      // plain (non-capture) moves colour c has
  // The pieces of colour c that move in direction d: men forwards, kings both ways.
  u32 movers(int c, int d) const { return (c == ::BLACK) == (d >= 2) ? pieces[c] : pieces[c] & kings; }
  // Make m (copy-make: callers keep the old position). Returns true if the
  // move is irreversible (a man moved or something was captured).
  bool make(const Move& m);
};

// "11-15", "15x24", multi-jumps "15x24x31" (needs the path), PDN numbers.
void move_to_text(const Move& m, const Path* p, char* out, int size);
// Parse "11-15" / "15x24" / "15x24x31" against the legal moves of pos.
bool parse_move(const Position& pos, const char* text, Move* out);

u64 perft(const Position& pos, int depth);
