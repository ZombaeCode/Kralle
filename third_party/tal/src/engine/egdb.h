// Retro Checkers - endgame database: indexing of material classes.
//
// A class is (black men, black kings, white men, white kings). Only
// "canonical" classes are stored: a position in the other class of a pair is
// turned round (rotated 180 degrees, colours swapped, side to move swapped)
// into its canonical twin first. Within a class a position's index is
//   ((bm * C(28,wm) + wm) * C(free,bk) + bk) * C(free-bk,wk) + wk, times 2 + stm
// with men indexed among the 28 squares they can stand on (combinatorial
// number system) - positions where men overlap are unused slots - and kings
// among the squares the men leave free.
#pragma once
#include <stddef.h>
#include "board.h"

struct EgClass {
  u8 bm, bk, wm, wk;
  int pieces() const { return bm + bk + wm + wk; }
  bool operator==(const EgClass& o) const { return bm == o.bm && bk == o.bk && wm == o.wm && wk == o.wk; }
};

void egdb_index_init();
EgClass eg_class_of(const Position& p);
bool eg_canonical(const EgClass& c);
EgClass eg_swap(const EgClass& c);
Position eg_turn_round(const Position& p);  // rotate 180, swap colours and side to move
u64 eg_class_size(const EgClass& c);        // index slots, both sides to move
// Index of a position whose class is canonical (and is its own class).
u64 eg_index(const Position& p, const EgClass& c);
// The position at idx, or false for an unused slot (overlapping men).
bool eg_unindex(const EgClass& c, u64 idx, Position* p);
// Canonical class and index of any position (turning it round if needed).
void eg_locate(const Position& p, EgClass* c, u64* idx);

// ---- probing (egdb_probe.cpp)
//
// The image (tools/egdb_pack.py, "RCEG"): header, class table, block
// offsets, then raw-deflate blocks of 4 KB decoded. A class is stored either
// as distance to win, one byte per position (0 draw, else plies + 1: odd
// plies = win, even = loss), or as win/draw/loss, 2 bits per position
// (0 draw, 1 win, 2 loss). Positions where the side to move can capture are
// not stored (the probe plays the captures out), nor are unused slots.
enum { EG_DRAW = 0, EG_WIN = 1, EG_LOSS = 2, EG_NONE = 3 };

// image: the whole file, readable in place (memory-mapped flash / RAM);
// cache: memory for decoded blocks. False if the image is not usable.
bool egdb_open(const u8* image, size_t size, void* cache, size_t cache_bytes);
// For a machine with memory to spare: all blocks decoded into
// egdb_decoded_bytes() bytes (egdb_decode_all), then handed back with
// egdb_use_decoded - probes read that memory and the cache is not used.
size_t egdb_decoded_bytes();
bool egdb_decode_all(u8* dst);
void egdb_use_decoded(const u8* all);
int egdb_max_pieces();  // 0 when no database is open
int egdb_dtw_pieces();  // classes up to this many pieces have distances
// The result for the side to move, EG_NONE outside the database; *dtw gets
// the plies to the end (winner fastest, loser slowest) or -1 if unknown.
int egdb_probe(const Position& p, int* dtw);
// Probe every step-th slot of every class; a checksum of the results to
// compare between the PC and the board. *count gets the positions probed.
u32 egdb_checksum(u32 step, u64* count);
struct EgdbStats {
  u64 probes, block_loads;
};
EgdbStats egdb_stats();
