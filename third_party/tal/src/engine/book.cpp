// Retro Checkers - opening book, see book.h.
#include "book.h"
#include <string.h>

namespace {

const u8* entries_;
u32 count_;

u64 key_at(u32 i) {
  u64 k;
  memcpy(&k, entries_ + size_t(i) * 12, 8);  // little endian on both targets
  return k;
}

}  // namespace

bool book_open(const u8* image, size_t size) {
  count_ = 0;
  if (!image || size < 12 || memcmp(image, "RCBK", 4)) return false;
  u32 version, n;
  memcpy(&version, image + 4, 4);
  memcpy(&n, image + 8, 4);
  if (version != 1 || size < 12 + size_t(n) * 12) return false;
  entries_ = image + 12;
  count_ = n;
  return true;
}

int book_size() { return int(count_); }

int book_moves(const Position& pos, Move* moves, int* scores, int max) {
  if (!count_) return 0;
  u32 lo = 0, hi = count_;  // first entry with key >= pos.key
  while (lo < hi) {
    u32 mid = (lo + hi) / 2;
    if (key_at(mid) < pos.key) lo = mid + 1;
    else hi = mid;
  }
  Move legal[MAX_MOVES];
  int nl = pos.gen_moves(legal), n = 0;
  for (u32 i = lo; i < count_ && key_at(i) == pos.key && n < max; i++) {
    const u8* e = entries_ + size_t(i) * 12;
    int16_t s;
    memcpy(&s, e + 10, 2);
    for (int j = 0; j < nl; j++)
      if (legal[j].from == e[8] && legal[j].to == e[9]) {
        moves[n] = legal[j];
        scores[n] = s;
        n++;
        break;
      }
  }
  return n;
}

bool book_pick(const Position& pos, u32 rnd, int margin, Move* out, int* score) {
  Move moves[MAX_MOVES];
  int scores[MAX_MOVES];
  int n = book_moves(pos, moves, scores, MAX_MOVES);
  if (!n) return false;
  int best = scores[0];
  for (int i = 1; i < n; i++)
    if (scores[i] > best) best = scores[i];
  // weight: margin + 1 - (best - score), so the best move is the likeliest
  int total = 0;
  for (int i = 0; i < n; i++)
    if (scores[i] >= best - margin) total += margin + 1 - (best - scores[i]);
  int r = int(rnd % u32(total));
  for (int i = 0; i < n; i++) {
    if (scores[i] < best - margin) continue;
    r -= margin + 1 - (best - scores[i]);
    if (r < 0) {
      *out = moves[i];
      *score = scores[i];
      return true;
    }
  }
  return false;
}
