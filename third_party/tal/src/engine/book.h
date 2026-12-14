// Retro Checkers - opening book (built by tools/book_build.py from deep
// searches of the opening tree, packed by `rcheck bookpack`).
//
// Image "RCBK": u32 version 1, u32 entry count, then 12-byte entries sorted
// by key: u64 Zobrist key, u8 from, u8 to, i16 score (side to move's view,
// hundredths of a man). Read in place (flash), alignment-safe.
#pragma once
#include <stddef.h>
#include "board.h"

bool book_open(const u8* image, size_t size);
int book_size();  // entries, 0 = no book
// The book's moves for pos (legal moves only) with their scores; returns
// how many (0 = out of book).
int book_moves(const Position& pos, Move* moves, int* scores, int max);
// A book move for pos: chosen at random (rnd) among the moves scoring
// within `margin` of the best, better ones more often. False: out of book.
bool book_pick(const Position& pos, u32 rnd, int margin, Move* out, int* score);
// The margin to play with at a given game ply: wide at first (variety),
// then tight (strength).
inline int book_margin(int ply) { return ply < 4 ? 5 : 0; }
