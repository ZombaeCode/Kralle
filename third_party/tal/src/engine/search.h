// Retro Checkers - alpha-beta search: iterative deepening PVS with a
// transposition table, forced-capture quiescence, killer/history ordering.
#pragma once
#include <stddef.h>
#include "board.h"

typedef int16_t i16;

enum { WIN = 30000, WIN_BOUND = WIN - 1000, MAX_PLY = 80, MAX_DEPTH = 60 };
// Endgame database results: DB_WIN - plies to the end where the database has
// distances; DB_WIN - DB_WDL_GAP (+- a little evaluation) where it only
// knows win/draw/loss, so converting into an exact class is always better:
// exact wins score at least DB_WIN - 255 - MAX_PLY, estimated ones (progress
// within +-350) at most DB_WIN - DB_WDL_GAP + 350, below that.
enum { DB_WIN = 20000, DB_WDL_GAP = 750, DB_BOUND = DB_WIN - 1500 };
extern bool search_nnue_check;      // debug: check incremental NNUE accumulators
extern u64 search_nnue_mismatches;  // ... and count the differences
extern bool search_use_egdb;  // probe the endgame database (if one is open)
bool search_set_param(const char* name, int value);
// Threads per search (lazy SMP; 1 = the single-threaded search).
void search_set_threads(int n);
int search_threads();  // lmr, threat, single (0 off / 1 on)

struct TTEntry {
  u32 check;  // key bits not used for the index
  i16 score;
  int8_t depth;
  u8 flag_gen;  // bound (2 bits) | generation << 2
  u8 from, to;
  u8 pad[2];
};

// The table is made of 64-byte cache lines, each holding TT_WAYS entries: a
// position may be in any entry of its line, so a probe or a store touches
// exactly one line of memory, and a store has five candidates to replace.
enum { TT_WAYS = 5 };
struct TT {
  TTEntry* table = nullptr;  // the first line (64-byte aligned inside the memory given), or null
  u32 mask = 0;              // lines - 1
  u8 gen = 0;
  TTEntry* line(u64 key) const { return reinterpret_cast<TTEntry*>(reinterpret_cast<char*>(table) + (size_t(u32(key) & mask) << 6)); }
  void init(void* mem, size_t bytes);
  void clear();
};

struct Limits {
  int depth = MAX_DEPTH;
  u32 soft_ms = 0, hard_ms = 0;  // 0 = no limit
  u64 nodes = 0;                 // stop after this many nodes (0 = no limit): reproducible
  // Time management: soft_ms is the usual time for a move and hard_ms the
  // most this move may take. The search stops early when its move has been
  // the same for several iterations, and goes on past soft_ms (to hard_ms)
  // when the move changes or its score drops.
  bool manage = false;
};

struct SearchReport {
  int depth, score;
  u64 nodes;
  u32 ms;
  Move pv[24];
  int pv_len;
};

struct SearchResult {
  Move best;
  int score, depth;
  u64 nodes;
  // how far the search reached (main thread): the deepest ply, the plies of
  // all its nodes added up (/ nodes = the average), and the nodes that an
  // endgame table answered
  int seldepth;
  u64 ply_sum, db_hits;
  // the horizon: positions evaluated because depth ran out (not table
  // answers, not pruning's evaluations), and their plies added up
  u64 leaves, leaf_ply_sum;
  // the hash table after the search, in thousandths (sampled, as Stockfish
  // reports it): entries written by THIS search, and entries in use at all
  int hashfull, hashused;
};

extern volatile bool search_stop;
u32 engine_now_ms();  // supplied by the platform

void search_init(TT* tt);
void search_new_game();
// hist: keys of the game's earlier positions (oldest first), reversible:
// plies since the last man move or capture (repetitions need kings).
SearchResult search(const Position& root, const u64* hist, int nhist, int reversible, const Limits& lim,
                    void (*report)(const SearchReport&));
void pv_to_text(const SearchReport& r, char* out, int size);
