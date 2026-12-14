// Retro Checkers - endgame database probing, see egdb.h.
#include <string.h>
#include "egdb.h"
#include "inflate.h"

namespace {

enum { KIND_DTW = 0, KIND_WDL = 1, MAXN = 6 };

struct ClassEntry {
  u8 bm, bk, wm, wk, kind, pad[3];
  u32 first_block, nblocks;
};

const u8* image_;
enum { MAX_CLASSES = 128 };
ClassEntry classes_[MAX_CLASSES];  // copied out: the image may be unaligned
const u8* offsets_;                // u32 each, read byte by byte for the same reason
const u8* data_;
u32 nclasses_, block_bytes_, total_blocks_;
int16_t class_at_[MAXN][MAXN][MAXN][MAXN];  // class table index by counts, -1 none
int max_pieces_, dtw_pieces_;

// Decoded-block cache, direct mapped by block number.
u32* tags_;  // block + 1, 0 = empty
u8* lines_;
u32 nlines_;
EgdbStats stats_;
// Every block decoded, one after the other (the PC maps a file of them):
// then a probe is one memory read, with nothing to unpack.
const u8* decoded_;

u32 rd32(const u8* p) { return u32(p[0]) | u32(p[1]) << 8 | u32(p[2]) << 16 | u32(p[3]) << 24; }

const u8* block(u32 b) {
  if (decoded_) return decoded_ + size_t(b) * block_bytes_;
  u32 line = b % nlines_;
  u8* dst = lines_ + size_t(line) * block_bytes_;
  if (tags_[line] != b + 1) {
    u32 a = rd32(offsets_ + 4 * b), e = rd32(offsets_ + 4 * (b + 1));
    stats_.block_loads++;
    if (!inflate_raw(data_ + a, e - a, dst, block_bytes_)) {
      tags_[line] = 0;
      return nullptr;
    }
    tags_[line] = b + 1;
  }
  return dst;
}

// Stored value of a position without a capture for the side to move.
int lookup(const Position& p, int* dtw) {
  EgClass c;
  u64 idx;
  eg_locate(p, &c, &idx);
  if (c.bm >= MAXN || c.bk >= MAXN || c.wm >= MAXN || c.wk >= MAXN) return EG_NONE;
  int ci = class_at_[c.bm][c.bk][c.wm][c.wk];
  if (ci < 0) return EG_NONE;
  const ClassEntry& e = classes_[ci];
  u64 byte = e.kind == KIND_DTW ? idx : idx >> 2;
  u32 b = e.first_block + u32(byte / block_bytes_);
  const u8* blk = block(b);
  if (!blk) return EG_NONE;
  u8 v = blk[byte % block_bytes_];
  if (e.kind == KIND_DTW) {
    if (!v) {
      *dtw = -1;
      return EG_DRAW;
    }
    *dtw = v - 1;
    return (v - 1) & 1 ? EG_WIN : EG_LOSS;
  }
  *dtw = -1;
  return (v >> (2 * (idx & 3))) & 3;
}

int probe(const Position& p, int* dtw) {
  *dtw = -1;
  if (!p.pieces[p.stm]) {
    *dtw = 0;
    return EG_LOSS;
  }
  if (!p.pieces[p.stm ^ 1]) return EG_NONE;
  if (!p.has_capture()) return lookup(p, dtw);
  // captures are compulsory: the best of them decides
  Move moves[MAX_MOVES];
  int n = p.gen_moves(moves);
  int best_win = -1, worst_loss = -1;
  bool draw = false, known = true;
  for (int i = 0; i < n; i++) {
    Position q = p;
    q.make(moves[i]);
    int d;
    int r = probe(q, &d);
    if (r == EG_NONE) return EG_NONE;
    if (r == EG_LOSS) {  // the opponent loses: we win
      if (d < 0) known = false;
      else if (best_win < 0 || d + 1 < best_win) best_win = d + 1;
      if (d < 0 && best_win < 0) best_win = 0x7FFF;
    } else if (r == EG_DRAW) {
      draw = true;
    } else {
      if (d < 0) known = false;
      else if (d + 1 > worst_loss) worst_loss = d + 1;
    }
  }
  if (best_win >= 0) {
    *dtw = best_win == 0x7FFF ? -1 : best_win;
    return EG_WIN;
  }
  if (draw) return EG_DRAW;
  *dtw = known ? worst_loss : -1;
  return EG_LOSS;
}

}  // namespace

bool egdb_open(const u8* image, size_t size, void* cache, size_t cache_bytes) {
  max_pieces_ = dtw_pieces_ = 0;
  decoded_ = nullptr;
  if (!image || size < 16 || memcmp(image, "RCEG", 4) || rd32(image + 4) != 1) return false;
  nclasses_ = rd32(image + 8);
  block_bytes_ = rd32(image + 12);
  if (!block_bytes_ || nclasses_ > MAX_CLASSES || size < 16 + size_t(nclasses_) * sizeof(ClassEntry)) return false;
  image_ = image;
  memcpy(classes_, image + 16, nclasses_ * sizeof(ClassEntry));
  total_blocks_ = 0;
  memset(class_at_, 0xFF, sizeof class_at_);
  for (u32 i = 0; i < nclasses_; i++) {
    const ClassEntry& e = classes_[i];
    if (e.bm >= MAXN || e.bk >= MAXN || e.wm >= MAXN || e.wk >= MAXN) return false;
    class_at_[e.bm][e.bk][e.wm][e.wk] = int16_t(i);
    total_blocks_ += e.nblocks;
    int n = e.bm + e.bk + e.wm + e.wk;
    if (n > max_pieces_) max_pieces_ = n;
  }
  // distances are kept for every piece count all of whose classes have them
  dtw_pieces_ = max_pieces_;
  for (u32 i = 0; i < nclasses_; i++) {
    const ClassEntry& e = classes_[i];
    int n = e.bm + e.bk + e.wm + e.wk;
    if (e.kind != KIND_DTW && n - 1 < dtw_pieces_) dtw_pieces_ = n - 1;
  }
  offsets_ = image + 16 + nclasses_ * sizeof(ClassEntry);
  data_ = offsets_ + 4 * (total_blocks_ + 1);
  if (size_t(data_ - image) + rd32(offsets_ + 4 * total_blocks_) > size) {
    max_pieces_ = 0;
    return false;
  }
  nlines_ = u32(cache_bytes / (block_bytes_ + sizeof(u32)));
  if (!nlines_) {
    max_pieces_ = 0;
    return false;
  }
  tags_ = static_cast<u32*>(cache);
  lines_ = static_cast<u8*>(cache) + nlines_ * sizeof(u32);
  memset(tags_, 0, nlines_ * sizeof(u32));
  stats_ = EgdbStats{0, 0};
  return true;
}

size_t egdb_decoded_bytes() { return size_t(total_blocks_) * block_bytes_; }

bool egdb_decode_all(u8* dst) {
  for (u32 b = 0; b < total_blocks_; b++) {
    u32 a = rd32(offsets_ + 4 * b), e = rd32(offsets_ + 4 * (b + 1));
    if (!inflate_raw(data_ + a, e - a, dst + size_t(b) * block_bytes_, block_bytes_)) return false;
  }
  return true;
}

void egdb_use_decoded(const u8* all) { decoded_ = all; }

u32 egdb_checksum(u32 step, u64* count) {
  u32 h = 2166136261u;
  *count = 0;
  for (u32 ci = 0; ci < nclasses_; ci++) {
    const ClassEntry& e = classes_[ci];
    EgClass c{e.bm, e.bk, e.wm, e.wk};
    u64 n = eg_class_size(c);
    for (u64 i = ci % step; i < n; i += step) {
      Position p;
      if (!eg_unindex(c, i, &p)) continue;
      int d, r = egdb_probe(p, &d);
      h = (h ^ u32(r * 1000 + d + 1)) * 16777619u;
      ++*count;
    }
  }
  return h;
}

int egdb_max_pieces() { return max_pieces_; }
int egdb_dtw_pieces() { return dtw_pieces_; }
EgdbStats egdb_stats() { return stats_; }

int egdb_probe(const Position& p, int* dtw) {
  *dtw = -1;
  if (!max_pieces_ || popcount(p.pieces[0] | p.pieces[1]) > max_pieces_) return EG_NONE;
  stats_.probes++;
  return probe(p, dtw);
}
