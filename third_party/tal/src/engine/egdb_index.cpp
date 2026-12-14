// Retro Checkers - endgame database indexing, see egdb.h.
#include "egdb.h"

static u32 BINOM[33][13];

void egdb_index_init() {
  for (int n = 0; n <= 32; n++)
    for (int k = 0; k <= 12; k++)
      BINOM[n][k] = k == 0 ? 1 : n == 0 ? 0 : BINOM[n - 1][k - 1] + BINOM[n - 1][k];
}

static inline u32 rev32(u32 x) {
  x = ((x >> 1) & 0x55555555u) | ((x & 0x55555555u) << 1);
  x = ((x >> 2) & 0x33333333u) | ((x & 0x33333333u) << 2);
  x = ((x >> 4) & 0x0F0F0F0Fu) | ((x & 0x0F0F0F0Fu) << 4);
  x = ((x >> 8) & 0x00FF00FFu) | ((x & 0x00FF00FFu) << 8);
  return (x >> 16) | (x << 16);
}

EgClass eg_class_of(const Position& p) {
  return EgClass{u8(popcount(p.men(BLACK))), u8(popcount(p.kings_of(BLACK))), u8(popcount(p.men(WHITE))),
                 u8(popcount(p.kings_of(WHITE)))};
}

EgClass eg_swap(const EgClass& c) { return EgClass{c.wm, c.wk, c.bm, c.bk}; }

bool eg_canonical(const EgClass& c) {
  if (c.bm + c.bk != c.wm + c.wk) return c.bm + c.bk > c.wm + c.wk;
  if (c.bm != c.wm) return c.bm > c.wm;
  return true;  // its own twin
}

Position eg_turn_round(const Position& p) {
  Position q;
  q.pieces[BLACK] = rev32(p.pieces[WHITE]);
  q.pieces[WHITE] = rev32(p.pieces[BLACK]);
  q.kings = rev32(p.kings);
  q.stm = p.stm ^ 1;
  q.key = q.compute_key();
  return q;
}

u64 eg_class_size(const EgClass& c) {
  int free = 32 - c.bm - c.wm;
  return u64(BINOM[28][c.bm]) * BINOM[28][c.wm] * BINOM[free][c.bk] * BINOM[free - c.bk][c.wk] * 2;
}

// Colex rank of a set of k "ranks" (bit positions of b).
static u32 colex(u32 b) {
  u32 idx = 0;
  for (int i = 1; b; b &= b - 1, i++) idx += BINOM[lsb(b)][i];
  return idx;
}

// The set of k ranks with colex rank idx.
static u32 uncolex(u32 idx, int k) {
  u32 b = 0;
  for (int i = k; i >= 1; i--) {
    int r = i - 1;
    while (BINOM[r + 1][i] <= idx) r++;
    idx -= BINOM[r][i];
    b |= sqbit(r);
  }
  return b;
}

// Squares of `set` as ranks among the squares of `among`.
static u32 compress(u32 set, u32 among) {
  u32 out = 0;
  for (; set; set &= set - 1) out |= sqbit(popcount(among & (lsb(set) ? (sqbit(lsb(set)) - 1) : 0)));
  return out;
}

static u32 expand(u32 ranks, u32 among) {
  u32 out = 0;
  int r = 0;
  for (; among; among &= among - 1, r++)
    if (ranks & sqbit(r)) out |= sqbit(lsb(among));
  return out;
}

u64 eg_index(const Position& p, const EgClass& c) {
  u32 bm = p.men(BLACK), wm = p.men(WHITE);
  u32 free = ~(bm | wm);
  u32 bk_free = free, wk_free = free & ~p.kings_of(BLACK);
  int nfree = 32 - c.bm - c.wm;
  u64 i = colex(bm);  // black men on 0..27
  i = i * BINOM[28][c.wm] + colex(wm >> 4);  // white men on 4..31
  i = i * BINOM[nfree][c.bk] + colex(compress(p.kings_of(BLACK), bk_free));
  i = i * BINOM[nfree - c.bk][c.wk] + colex(compress(p.kings_of(WHITE), wk_free));
  return i * 2 + p.stm;
}

bool eg_unindex(const EgClass& c, u64 idx, Position* p) {
  int nfree = 32 - c.bm - c.wm;
  int stm = int(idx & 1);
  idx >>= 1;
  u32 n_wk = BINOM[nfree - c.bk][c.wk], n_bk = BINOM[nfree][c.bk], n_wm = BINOM[28][c.wm];
  u32 iwk = u32(idx % n_wk);
  idx /= n_wk;
  u32 ibk = u32(idx % n_bk);
  idx /= n_bk;
  u32 iwm = u32(idx % n_wm);
  u32 ibm = u32(idx / n_wm);
  u32 bm = uncolex(ibm, c.bm), wm = uncolex(iwm, c.wm) << 4;
  if (bm & wm) return false;
  u32 free = ~(bm | wm);
  u32 bk = expand(uncolex(ibk, c.bk), free);
  u32 wk = expand(uncolex(iwk, c.wk), free & ~bk);
  p->pieces[BLACK] = bm | bk;
  p->pieces[WHITE] = wm | wk;
  p->kings = bk | wk;
  p->stm = stm;
  p->key = p->compute_key();
  return true;
}

void eg_locate(const Position& p, EgClass* c, u64* idx) {
  EgClass k = eg_class_of(p);
  if (eg_canonical(k)) {
    *c = k;
    *idx = eg_index(p, k);
  } else {
    Position q = eg_turn_round(p);
    *c = eg_swap(k);
    *idx = eg_index(q, *c);
  }
}
