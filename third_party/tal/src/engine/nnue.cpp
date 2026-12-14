// Retro Checkers - NNUE evaluation, see nnue.h. The accumulators are
// computed from scratch for each evaluation (a few thousand additions with
// at most 24 pieces); incremental updates can come later.
#include "nnue.h"
#include <math.h>
#include <string.h>
#include <vector>
#ifdef __AVX2__
#include <immintrin.h>
#endif

#ifdef NNUE_PIE  // the S3's SIMD kernels, nnue_s3.S
extern "C" {
void nn_add_sub(int16_t* dst, const int16_t* src, const int16_t* add, const int16_t* sub, int n);
void nn_sub(int16_t* dst, const int16_t* src, const int16_t* w, int n);
int32_t nn_crelu_dot(const int16_t* x, const int16_t* w, int n, const int16_t* qa8);
}
alignas(16) static int16_t qa8_[8];
#endif

namespace {

int hidden_;
const int16_t* ft_w_;   // [128][H]
const int16_t* ft_b_;   // [H]
const int16_t* out_w_;  // [buckets][2H]
int32_t out_b_[NNUE_MAX_BUCKETS];
int buckets_ = 1;
u8 bucket_of_[NNUE_BUCKET_MAP];  // pieces on the board -> output bucket
int qa_ = 255, qb_ = 64;  // quantisation: transformer x qa, output weights x qb

// Version 4: hidden layers after the transformer, in float, one set per
// bucket: W1t[2H][L1], b1[L1], W2t[L1][L2], b2[L2], W3[L2], b3.
// The first hidden layer is computed in integers straight from the clipped
// accumulators (its weights x Q1, rounded, as int16 rows per output; its
// sums are then exact and the same in vector and plain code); the small
// layers after it in float.
enum { MAX_LAYER = 64, Q1 = 1024 };
int l1_, l2_;
size_t tail_size_;
std::vector<float> tail_;
std::vector<int16_t> l1w_;  // [bucket][L1][2H]
std::vector<int32_t> l1b_;  // [bucket][L1], x QA x Q1
// The same weights by input: [bucket][2H(+2P)][L1]. About seven inputs in
// eight are exactly zero after clipping (measured 10 October: 87%), so the
// first hidden layer is summed over the non-zero inputs only.
std::vector<int16_t> l1c_;
bool sparse_l1_ = true;
bool prefetch_pat_ = true;
// for a byte of "this input is non-zero" bits: the positions of its set bits,
// first ones first (the rest of the eight slots are don't-care)
alignas(16) uint16_t nz_tab_[256][8];
bool nz_tab_ready_ = false;
void nz_tab_init() {
  if (nz_tab_ready_) return;
  for (int m = 0; m < 256; m++) {
    int k = 0;
    for (int b = 0; b < 8; b++)
      if (m >> b & 1) nz_tab_[m][k++] = uint16_t(b);
    for (; k < 8; k++) nz_tab_[m][k] = 0;
  }
  nz_tab_ready_ = true;
}

// Version 5: pattern inputs (docs/PATTERN-INPUTS.md). A region is a few
// squares as the viewing side sees the board; each square is empty / own
// man / own king / other man / other king, the arrangement is the base-5
// number of the squares in order, and every arrangement of every region
// has its own row, added into the accumulator like a piece-square row.
enum { MAX_REGIONS = NNUE_MAX_REGIONS, MAX_REGION_SQ = 6 };  // 5^6 arrangements fit 16 bits
int nreg_;
u8 reg_k_[MAX_REGIONS], reg_sq_[MAX_REGIONS][MAX_REGION_SQ];
u32 reg_off_[MAX_REGIONS];
// for each (view) square: its weight (a power of 5) in every region's
// arrangement number, 0 where it is not in the region. A changed square moves
// all the arrangement numbers at once: numbers += (new - old state) x this.
alignas(32) uint16_t sq_w_[32][MAX_REGIONS];
const int16_t* pt_w_;    // [arrangements][H]
// Version 6: the same regions, but each arrangement has one value for each
// bucket, added straight to the output (of the side to move's view) - no
// first-layer rows, so the accumulator costs what it does without patterns.
bool pat_linear_;
u32 npat_;
// Version 5 only: the arrangements have first-layer rows in the accumulator.
bool pat_rows_;
// Version 7: each arrangement has a short row of pat_dim_ values; a view's
// rows are added up (with a bias) when a position is evaluated, clipped like
// the accumulator, and both views' sums are fed to the first hidden layer
// beside the accumulators. Nothing of it lives in the accumulator.
enum { NNUE_MAX_SIDE = 32 };
int pat_dim_;
const int16_t* pat_b_;  // [pat_dim_]
std::vector<float> lin_;  // [bucket][arrangements]

inline int view_state(const Position& pos, int side, int v) {
  int s = side == BLACK ? v : 31 - v;
  u32 b = u32(1) << s;
  if (pos.pieces[side] & b) return 1 + int((pos.kings >> s) & 1);
  if (pos.pieces[side ^ 1] & b) return 3 + int((pos.kings >> s) & 1);
  return 0;
}

inline u32 region_cfg(const Position& pos, int side, int r) {
  u32 c = 0;
  for (int i = 0; i < reg_k_[r]; i++) c = c * 5 + u32(view_state(pos, side, reg_sq_[r][i]));
  return c;
}

u32 rd32(const u8* p) { return u32(p[0]) | u32(p[1]) << 8 | u32(p[2]) << 16 | u32(p[3]) << 24; }

}  // namespace

static size_t header_bytes(const u8* file) {
  u32 v = rd32(file + 4);
  if (v >= 5) return 36 + NNUE_BUCKET_MAP + size_t(8) * rd32(file + 32 + NNUE_BUCKET_MAP) + (v == 7 ? 4 : 0);
  return v == 4 ? 32 + NNUE_BUCKET_MAP : v == 3 ? 24 + NNUE_BUCKET_MAP : v == 2 ? 20 : 12;
}

// The regions of a version 5 file: checked, and the number of arrangements
// (0 if the list is not usable).
static size_t region_features(const u8* file, size_t size) {
  u32 n = rd32(file + 32 + NNUE_BUCKET_MAP);
  if (n > MAX_REGIONS || size < 36 + NNUE_BUCKET_MAP + size_t(8) * n) return 0;
  size_t total = 0;
  for (u32 r = 0; r < n; r++) {
    const u8* p = file + 36 + NNUE_BUCKET_MAP + 8 * r;
    if (!p[0] || p[0] > MAX_REGION_SQ) return 0;
    size_t a = 1;
    for (int i = 0; i < p[0]; i++) {
      if (p[1 + i] > 31) return 0;
      a *= 5;
    }
    total += a;
  }
  return total;
}

// nin: the first hidden layer's inputs (both accumulators, and version 7's pattern sums)
static size_t tail_floats(u32 nin, u32 l1, u32 l2) { return size_t(nin) * l1 + l1 + size_t(l1) * l2 + l2 + l2 + 1; }

size_t nnue_bytes(const u8* file, size_t size) {
  if (size < 36 + NNUE_BUCKET_MAP || memcmp(file, "RCNN", 4) || rd32(file + 4) < 1 || rd32(file + 4) > 7) return 0;
  u32 h = rd32(file + 8);
  u32 nb = rd32(file + 4) >= 3 ? rd32(file + 20) : 1;
  if (!h || h > NNUE_MAX_HIDDEN || !nb || nb > NNUE_MAX_BUCKETS) return 0;
  if (rd32(file + 4) >= 4) {
    u32 l1 = rd32(file + 24 + NNUE_BUCKET_MAP), l2 = rd32(file + 28 + NNUE_BUCKET_MAP);
    if (!l1 || l1 > MAX_LAYER || !l2 || l2 > MAX_LAYER) return 0;
    size_t pat = 0;
    if (rd32(file + 4) >= 5 && rd32(file + 32 + NNUE_BUCKET_MAP)) {
      pat = region_features(file, size);
      if (!pat) return 0;
    }
    if (rd32(file + 4) == 6) {
      size_t ft = (size_t(NNUE_FEATURES) * h + h) * 2;
      return size >= header_bytes(file) + ft + nb * (tail_floats(2 * h, l1, l2) + pat) * 4 ? ft + 4 : 0;
    }
    if (rd32(file + 4) == 7) {
      if (!pat || size < header_bytes(file)) return 0;
      u32 p = rd32(file + header_bytes(file) - 4);
      if (!p || p > NNUE_MAX_SIDE || p % 8) return 0;
      size_t ft = (size_t(NNUE_FEATURES) * h + h + pat * p + p) * 2;
      return size >= header_bytes(file) + ft + nb * tail_floats(2 * h + 2 * p, l1, l2) * 4 ? ft + 4 : 0;
    }
    size_t ft = (size_t(NNUE_FEATURES) * h + h + pat * h) * 2;
    return size >= header_bytes(file) + ft + nb * tail_floats(2 * h, l1, l2) * 4 ? ft + 4 : 0;
  }
  size_t need = (size_t(NNUE_FEATURES) * h + h + 2 * h * nb) * 2 + 4 * nb;
  return size >= header_bytes(file) + need ? need + 4 : 0;
}

bool nnue_load(const u8* file, size_t size, void* mem) {
  hidden_ = 0;
  nz_tab_init();
  size_t n = nnue_bytes(file, size);
  if (!n || !mem) return false;
  int h = int(rd32(file + 8));
  qa_ = 255;
  qb_ = 64;
  buckets_ = 1;
  memset(bucket_of_, 0, sizeof bucket_of_);
  if (rd32(file + 4) >= 2) {
    qa_ = int(rd32(file + 12));
    qb_ = int(rd32(file + 16));
  }
  l1_ = l2_ = 0;
  nreg_ = 0;
  pat_linear_ = pat_rows_ = false;
  npat_ = 0;
  pat_dim_ = 0;
  if (rd32(file + 4) >= 3) {
    buckets_ = int(rd32(file + 20));
    for (int i = 0; i < NNUE_BUCKET_MAP; i++) bucket_of_[i] = file[24 + i] < buckets_ ? file[24 + i] : 0;
  }
  memcpy(mem, file + header_bytes(file), n - 4);  // the int16 arrays and out_b
  ft_w_ = static_cast<const int16_t*>(mem);
  ft_b_ = ft_w_ + size_t(NNUE_FEATURES) * h;
  out_w_ = ft_b_ + h;
  if (rd32(file + 4) >= 5) {
    pt_w_ = ft_b_ + h;
    nreg_ = int(rd32(file + 32 + NNUE_BUCKET_MAP));
    memset(sq_w_, 0, sizeof sq_w_);
    u32 off = 0;
    for (int r = 0; r < nreg_; r++) {
      const u8* p = file + 36 + NNUE_BUCKET_MAP + 8 * r;
      reg_k_[r] = p[0];
      reg_off_[r] = off;
      u32 a = 1;
      for (int i = 0; i < p[0]; i++) a *= 5;
      u32 w = a;
      for (int i = 0; i < p[0]; i++) {
        w /= 5;  // the first square is the most significant digit
        int sq = p[1 + i];
        reg_sq_[r][i] = u8(sq);
        sq_w_[sq][r] = uint16_t(w);
      }
      off += a;
    }
    npat_ = off;
    pat_linear_ = rd32(file + 4) == 6 && nreg_ > 0;
    pat_rows_ = rd32(file + 4) == 5;
    if (rd32(file + 4) == 7) {
      pat_dim_ = int(rd32(file + header_bytes(file) - 4));
      pat_b_ = pt_w_ + size_t(npat_) * pat_dim_;
    }
  }
  if (rd32(file + 4) >= 4) {
    l1_ = int(rd32(file + 24 + NNUE_BUCKET_MAP));
    l2_ = int(rd32(file + 28 + NNUE_BUCKET_MAP));
    const int nin = 2 * h + 2 * pat_dim_;
    tail_size_ = tail_floats(u32(nin), u32(l1_), u32(l2_));
    tail_.resize(tail_size_ * size_t(buckets_));
    memcpy(tail_.data(), file + header_bytes(file) + (n - 4), tail_.size() * 4);
    if (pat_linear_) {
      lin_.resize(size_t(buckets_) * npat_);
      memcpy(lin_.data(), file + header_bytes(file) + (n - 4) + tail_.size() * 4, lin_.size() * 4);
    }
    l1w_.assign(size_t(buckets_) * l1_ * nin, 0);
    l1b_.assign(size_t(buckets_) * l1_, 0);
    for (int b = 0; b < buckets_; b++) {
      const float* w1 = tail_.data() + tail_size_ * size_t(b);  // [2H][L1]
      const float* b1 = w1 + size_t(nin) * l1_;
      for (int j = 0; j < l1_; j++) {
        for (int i = 0; i < nin; i++) {
          long q = lrintf(w1[size_t(i) * l1_ + j] * Q1);
          l1w_[(size_t(b) * l1_ + j) * nin + i] = int16_t(q > 32767 ? 32767 : q < -32768 ? -32768 : q);
        }
        l1b_[size_t(b) * l1_ + j] = int32_t(lrintf(b1[j] * float(qa_ * Q1)));
      }
    }
  } else {
    memcpy(out_b_, out_w_ + size_t(2) * h * buckets_, 4 * size_t(buckets_));
  }
  if (l1_) {
    const size_t nin = size_t(2) * h + 2 * pat_dim_;
    l1c_.assign(size_t(buckets_) * nin * l1_, 0);
    for (int b = 0; b < buckets_; b++)
      for (int j = 0; j < l1_; j++)
        for (size_t i = 0; i < nin; i++)
          l1c_[(size_t(b) * nin + i) * l1_ + j] = l1w_[(size_t(b) * l1_ + j) * nin + i];
  }
  hidden_ = h;
#ifdef NNUE_PIE
  for (int16_t& q : qa8_) q = int16_t(qa_);
  if (h % 8 || uintptr_t(mem) % 16) hidden_ = 0;  // the kernels need both
#endif
  return true;
}

#ifdef NNUE_PARTS  // timing build only: the evaluation stops after a stage (nnbench)
int nnue_parts_stage = 0;
#endif
bool nnue_ready() { return hidden_ > 0; }
void nnue_set_sparse(bool on) { sparse_l1_ = on; }
void nnue_set_prefetch(bool on) { prefetch_pat_ = on; }
int nnue_hidden() { return hidden_; }

static inline int feature(int colour, bool king, int s, int side) {
  return ((colour == side ? 0 : 2) + int(king)) * 32 + (side == BLACK ? s : 31 - s);
}

void nnue_refresh(const Position& pos, NnueAcc* acc) {
  int h = hidden_;
  for (int side = 0; side < 2; side++) {
    int16_t* a = acc->v[side];
    for (int i = 0; i < h; i++) a[i] = ft_b_[i];
    for (int c = 0; c < 2; c++)
      for (u32 b = pos.pieces[c]; b; b &= b - 1) {
        int s = lsb(b);
        const int16_t* w = ft_w_ + size_t(feature(c, (pos.kings >> s) & 1, s, side)) * h;
        for (int i = 0; i < h; i++) a[i] = int16_t(a[i] + w[i]);
      }
    for (int r = nreg_; r < MAX_REGIONS && nreg_; r++) acc->cfg[side][r] = 0;
    for (int r = 0; r < nreg_; r++) {
      u32 c = region_cfg(pos, side, r);
      acc->cfg[side][r] = uint16_t(c);
      if (!pat_rows_) continue;
      const int16_t* w = pt_w_ + size_t(reg_off_[r] + c) * h;
      for (int i = 0; i < h; i++) a[i] = int16_t(a[i] + w[i]);
    }
  }
}

// a = src - (the rows of sub) + (the rows of add). One pass: each stretch of
// the accumulator is loaded once, takes every row, and is stored once.
static inline void apply_rows(int16_t* a, const int16_t* src, const int16_t* const* sub, int ns,
                              const int16_t* const* add, int na, int h) {
#ifdef NNUE_PIE
  nn_add_sub(a, src, add[0], sub[0], h);
  for (int k = 1; k < ns; k++) nn_sub(a, a, sub[k], h);
  for (int k = 1; k < na; k++)
    for (int i = 0; i < h; i++) a[i] = int16_t(a[i] + add[k][i]);
#else
  // the common moves, as plain loops the compiler unrolls well: a quiet move
  // (one row out, one in) and a single capture (two out, one in)
  if (ns == 1 && na == 1) {
    const int16_t *s0 = sub[0], *a0 = add[0];
    for (int i = 0; i < h; i++) a[i] = int16_t(src[i] - s0[i] + a0[i]);
    return;
  }
  if (ns == 2 && na == 1) {
    const int16_t *s0 = sub[0], *s1 = sub[1], *a0 = add[0];
    for (int i = 0; i < h; i++) a[i] = int16_t(src[i] - s0[i] - s1[i] + a0[i]);
    return;
  }
  int i = 0;
#ifdef __AVX2__
  for (; i + 32 <= h; i += 32) {
    __m256i v0 = _mm256_loadu_si256((const __m256i*)(src + i));
    __m256i v1 = _mm256_loadu_si256((const __m256i*)(src + i + 16));
    for (int k = 0; k < ns; k++) {
      v0 = _mm256_sub_epi16(v0, _mm256_loadu_si256((const __m256i*)(sub[k] + i)));
      v1 = _mm256_sub_epi16(v1, _mm256_loadu_si256((const __m256i*)(sub[k] + i + 16)));
    }
    for (int k = 0; k < na; k++) {
      v0 = _mm256_add_epi16(v0, _mm256_loadu_si256((const __m256i*)(add[k] + i)));
      v1 = _mm256_add_epi16(v1, _mm256_loadu_si256((const __m256i*)(add[k] + i + 16)));
    }
    _mm256_storeu_si256((__m256i*)(a + i), v0);
    _mm256_storeu_si256((__m256i*)(a + i + 16), v1);
  }
#endif
  for (; i < h; i++) {
    int v = src[i];
    for (int k = 0; k < ns; k++) v -= sub[k][i];
    for (int k = 0; k < na; k++) v += add[k][i];
    a[i] = int16_t(v);
  }
#endif
}

void nnue_update(const NnueAcc& parent_acc, const Position& parent, const Move& m, NnueAcc* acc) {
  int h = hidden_, us = parent.stm, them = us ^ 1;
  bool king = (parent.kings >> m.from) & 1;
  bool king_after = king || (PROMO_ROW[us] & sqbit(m.to));
  const int man = king ? 2 : 1, man_after = king_after ? 2 : 1;
  for (int side = 0; side < 2; side++) {
    const int16_t *sub[16 + MAX_REGIONS], *add[1 + MAX_REGIONS];
    int ns = 0, na = 0;
    sub[ns++] = ft_w_ + size_t(feature(us, king, m.from, side)) * h;
    add[na++] = ft_w_ + size_t(feature(us, king_after, m.to, side)) * h;
    for (u32 c = m.captures; c; c &= c - 1) {
      int s = lsb(c);
      sub[ns++] = ft_w_ + size_t(feature(them, (parent.kings >> s) & 1, s, side)) * h;
    }
    if (nreg_) {
      // The regions the move touched: each changed square moves its regions'
      // arrangement numbers by (new state - old state) x its weight; then a
      // changed region's old row goes out and its new one comes in.
      const uint16_t* pc = parent_acc.cfg[side];
      uint16_t* cc = acc->cfg[side];
      const int own = side == us ? 0 : 2;  // the mover's pieces: own (1, 2) or other (3, 4) in this view
      const int opp = side == us ? 2 : 0;
#ifdef __AVX2__
      const bool wide = nreg_ > 32, mid = nreg_ > 16;
      __m256i c0 = _mm256_loadu_si256((const __m256i*)pc), c1 = _mm256_loadu_si256((const __m256i*)(pc + 16));
      __m256i c2 = _mm256_loadu_si256((const __m256i*)(pc + 32)), c3 = _mm256_loadu_si256((const __m256i*)(pc + 48));
      auto change = [&](int s, int delta) {
        const uint16_t* w = sq_w_[side == BLACK ? s : 31 - s];
        const __m256i d = _mm256_set1_epi16(short(delta));
        c0 = _mm256_add_epi16(c0, _mm256_mullo_epi16(d, _mm256_load_si256((const __m256i*)w)));
        if (mid) c1 = _mm256_add_epi16(c1, _mm256_mullo_epi16(d, _mm256_load_si256((const __m256i*)(w + 16))));
        if (wide) {
          c2 = _mm256_add_epi16(c2, _mm256_mullo_epi16(d, _mm256_load_si256((const __m256i*)(w + 32))));
          c3 = _mm256_add_epi16(c3, _mm256_mullo_epi16(d, _mm256_load_si256((const __m256i*)(w + 48))));
        }
      };
#else
      for (int r = 0; r < MAX_REGIONS; r++) cc[r] = pc[r];
      auto change = [&](int s, int delta) {
        const uint16_t* w = sq_w_[side == BLACK ? s : 31 - s];
        for (int r = 0; r < MAX_REGIONS; r++) cc[r] = uint16_t(cc[r] + delta * int(w[r]));
      };
#endif
      if (m.from != m.to) {
        change(m.from, -(own + man));
        change(m.to, own + man_after);
      }
      for (u32 c = m.captures; c; c &= c - 1) {
        int s = lsb(c);
        change(s, -(opp + 1 + int((parent.kings >> s) & 1)));
      }
#ifdef __AVX2__
      _mm256_storeu_si256((__m256i*)cc, c0);
      _mm256_storeu_si256((__m256i*)(cc + 16), c1);
      _mm256_storeu_si256((__m256i*)(cc + 32), c2);
      _mm256_storeu_si256((__m256i*)(cc + 48), c3);
#endif
      u64 seen = 0;  // version 5 only: the regions whose rows change in the accumulator
      if (pat_rows_)
        for (int r = 0; r < nreg_; r++) seen |= u64(cc[r] != pc[r]) << r;
      for (; seen; seen &= seen - 1) {
        int r = __builtin_ctzll(seen);
        if (cc[r] == pc[r]) continue;
        sub[ns++] = pt_w_ + size_t(reg_off_[r] + pc[r]) * h;
        add[na++] = pt_w_ + size_t(reg_off_[r] + cc[r]) * h;
      }
    }
    apply_rows(acc->v[side], parent_acc.v[side], sub, ns, add, na, h);
  }
}

int nnue_evaluate_acc(const NnueAcc& acc, int stm, int pieces) {
  int h = hidden_;
  int bucket = bucket_of_[pieces < NNUE_BUCKET_MAP ? pieces : NNUE_BUCKET_MAP - 1];
  const int16_t* x[2] = {acc.v[stm], acc.v[stm ^ 1]};
  if (l1_) {
    // No branches on the data anywhere: they were mispredicted half the
    // time and cost more than the arithmetic.
    const int n = 2 * h + 2 * pat_dim_;
    alignas(32) int16_t xin[2 * NNUE_MAX_HIDDEN + 2 * NNUE_MAX_SIDE];
    const int16_t qa = int16_t(qa_);
#ifdef __AVX2__
    // the usual case: the clipped inputs are bytes (0..255), made, stored and
    // tested for zero in one pass further down
    const bool fast = sparse_l1_ && qa_ == 255 && h % 32 == 0 && n % 16 == 0 && l1_ % 16 == 0;
#else
    const bool fast = false;
#endif
    if (!fast)
      for (int k = 0; k < 2; k++)
        for (int i = 0; i < h; i++) {
          int16_t v = x[k][i];
          v = v < 0 ? int16_t(0) : v;
          xin[k * h + i] = v > qa ? qa : v;
        }
    auto pattern_sums = [&]() {
      const int p = pat_dim_;
      for (int k = 0; k < 2; k++) {
        const uint16_t* c = acc.cfg[stm ^ k];
        int16_t* o = xin + 2 * h + k * p;
#ifdef __AVX2__
        if (p == 16) {
          // 16-bit sums, as the accumulator's are; two chains
          __m256i s0 = _mm256_loadu_si256((const __m256i*)pat_b_), s1 = _mm256_setzero_si256();
          int r = 0;
          for (; r + 2 <= nreg_; r += 2) {
            s0 = _mm256_add_epi16(s0, _mm256_loadu_si256((const __m256i*)(pt_w_ + size_t(reg_off_[r] + c[r]) * 16)));
            s1 = _mm256_add_epi16(s1, _mm256_loadu_si256((const __m256i*)(pt_w_ + size_t(reg_off_[r + 1] + c[r + 1]) * 16)));
          }
          if (r < nreg_) s0 = _mm256_add_epi16(s0, _mm256_loadu_si256((const __m256i*)(pt_w_ + size_t(reg_off_[r] + c[r]) * 16)));
          s0 = _mm256_add_epi16(s0, s1);
          s0 = _mm256_min_epi16(_mm256_max_epi16(s0, _mm256_setzero_si256()), _mm256_set1_epi16(qa));
          _mm256_storeu_si256((__m256i*)o, s0);
          continue;
        }
#endif
        int16_t s[NNUE_MAX_SIDE];
        for (int i = 0; i < p; i++) s[i] = pat_b_[i];
        for (int r = 0; r < nreg_; r++) {
          const int16_t* w = pt_w_ + size_t(reg_off_[r] + c[r]) * p;
          for (int i = 0; i < p; i++) s[i] = int16_t(s[i] + w[i]);
        }
        for (int i = 0; i < p; i++) o[i] = int16_t(s[i] < 0 ? 0 : s[i] > qa ? qa : s[i]);
      }
    };
    if (pat_dim_) {
      if (fast && prefetch_pat_) {
        // the rows are spread over a table far bigger than the cache: ask for
        // them now, and add them up after the pass over the accumulators
        for (int k = 0; k < 2; k++) {
          const uint16_t* c = acc.cfg[stm ^ k];
          for (int r = 0; r < nreg_; r++)
            _mm_prefetch((const char*)(pt_w_ + size_t(reg_off_[r] + c[r]) * pat_dim_), _MM_HINT_T0);
        }
      } else {
        pattern_sums();
      }
    }
#ifdef NNUE_PARTS
    if (nnue_parts_stage == 1) return xin[n - 1] + x[0][0];  // the pattern sums (and the clip, on the slow path)
#endif
    const int16_t* wq = l1w_.data() + size_t(bucket) * l1_ * n;
    const int32_t* bq = l1b_.data() + size_t(bucket) * l1_;
    alignas(32) float h1[MAX_LAYER], h2[MAX_LAYER];
    const int32_t one = qa_ * Q1;
    const float inv = 1.0f / float(one);
    int j0 = 0;
#ifdef __AVX2__
    if (fast) {
      // One pass over the accumulators, 32 values at a time: saturating to
      // bytes is the clip; the bytes are stored; their "non-zero" bits list
      // the inputs to use. No loop over the bits: each byte of the mask looks
      // up its eight slots, all eight are written, and the count moves on by
      // the bits set. Then the non-zero inputs two at a time: their two
      // weight rows interleaved, so one multiply-add gives x_a w_a + x_b w_b.
      alignas(32) uint8_t xv[2 * NNUE_MAX_HIDDEN + 2 * NNUE_MAX_SIDE + 32];
      uint16_t idx[2 * NNUE_MAX_HIDDEN + 2 * NNUE_MAX_SIDE + 8];
      int cnt = 0;
      const __m256i zero = _mm256_setzero_si256();
      auto list8 = [&](u32 m, int base) {
        _mm_storeu_si128((__m128i*)(idx + cnt),
                         _mm_add_epi16(_mm_load_si128((const __m128i*)nz_tab_[m]), _mm_set1_epi16(short(base))));
        cnt += __builtin_popcount(m);
      };
      for (int k = 0; k < 2; k++)
        for (int i = 0; i < h; i += 32) {
          const __m256i p = _mm256_permute4x64_epi64(
              _mm256_packus_epi16(_mm256_loadu_si256((const __m256i*)(x[k] + i)),
                                  _mm256_loadu_si256((const __m256i*)(x[k] + i + 16))), 0xD8);
          const int base = k * h + i;
          _mm256_store_si256((__m256i*)(xv + base), p);
          const u32 m = ~u32(_mm256_movemask_epi8(_mm256_cmpeq_epi8(p, zero)));
          list8(m & 0xff, base);
          list8((m >> 8) & 0xff, base + 8);
          list8((m >> 16) & 0xff, base + 16);
          list8(m >> 24, base + 24);
        }
      if (pat_dim_ && prefetch_pat_) pattern_sums();
      for (int i = 2 * h; i < n; i += 16) {  // the pattern sums, already clipped
        const __m256i t = _mm256_load_si256((const __m256i*)(xin + i));
        const __m256i p = _mm256_permute4x64_epi64(_mm256_packus_epi16(t, zero), 0xD8);
        _mm_store_si128((__m128i*)(xv + i), _mm256_castsi256_si128(p));
        const u32 m = ~u32(_mm_movemask_epi8(_mm_cmpeq_epi8(_mm256_castsi256_si128(p), _mm_setzero_si128())));
        list8(m & 0xff, i);
        list8((m >> 8) & 0xff, i + 8);
      }
#ifdef NNUE_PARTS
      if (nnue_parts_stage == 2) return cnt + idx[0];  // + listing the non-zero inputs
#endif
      const int16_t* wc = l1c_.data() + size_t(bucket) * n * l1_;
      const __m256i lim = _mm256_set1_epi32(one);
      const __m256 vinv = _mm256_set1_ps(inv);
      for (int c = 0; c < l1_; c += 16) {
        __m256i lo = zero, hi = zero;  // outputs c+0..3, c+8..11 and c+4..7, c+12..15
        int k = 0;
        for (; k + 2 <= cnt; k += 2) {
          const int a = idx[k], b = idx[k + 1];
          const __m256i wa = _mm256_loadu_si256((const __m256i*)(wc + size_t(a) * l1_ + c));
          const __m256i wb = _mm256_loadu_si256((const __m256i*)(wc + size_t(b) * l1_ + c));
          const __m256i xx = _mm256_set1_epi32(int(u32(xv[a]) | u32(xv[b]) << 16));
          lo = _mm256_add_epi32(lo, _mm256_madd_epi16(_mm256_unpacklo_epi16(wa, wb), xx));
          hi = _mm256_add_epi32(hi, _mm256_madd_epi16(_mm256_unpackhi_epi16(wa, wb), xx));
        }
        if (k < cnt) {
          const int a = idx[k];
          const __m256i wa = _mm256_loadu_si256((const __m256i*)(wc + size_t(a) * l1_ + c));
          const __m256i xx = _mm256_set1_epi32(int(u32(xv[a])));
          lo = _mm256_add_epi32(lo, _mm256_madd_epi16(_mm256_unpacklo_epi16(wa, zero), xx));
          hi = _mm256_add_epi32(hi, _mm256_madd_epi16(_mm256_unpackhi_epi16(wa, zero), xx));
        }
        __m256i s0 = _mm256_permute2x128_si256(lo, hi, 0x20), s1 = _mm256_permute2x128_si256(lo, hi, 0x31);
        s0 = _mm256_add_epi32(s0, _mm256_loadu_si256((const __m256i*)(bq + c)));
        s1 = _mm256_add_epi32(s1, _mm256_loadu_si256((const __m256i*)(bq + c + 8)));
        s0 = _mm256_min_epi32(_mm256_max_epi32(s0, zero), lim);
        s1 = _mm256_min_epi32(_mm256_max_epi32(s1, zero), lim);
        _mm256_store_ps(h1 + c, _mm256_mul_ps(_mm256_cvtepi32_ps(s0), vinv));
        _mm256_store_ps(h1 + c + 8, _mm256_mul_ps(_mm256_cvtepi32_ps(s1), vinv));
      }
      j0 = l1_;
    }
    if (n % 16 == 0 && l1_ % 4 == 0) {
      // four outputs at a time: four independent sums, one shared reduction
      const __m128i lim = _mm_set1_epi32(one);
      const __m128 vinv = _mm_set1_ps(inv);
      for (; j0 < l1_; j0 += 4) {
        const int16_t* w = wq + size_t(j0) * n;
        __m256i s0 = _mm256_setzero_si256(), s1 = s0, s2 = s0, s3 = s0;
        for (int i = 0; i < n; i += 16) {
          const __m256i xv = _mm256_load_si256((const __m256i*)(xin + i));
          s0 = _mm256_add_epi32(s0, _mm256_madd_epi16(xv, _mm256_loadu_si256((const __m256i*)(w + i))));
          s1 = _mm256_add_epi32(s1, _mm256_madd_epi16(xv, _mm256_loadu_si256((const __m256i*)(w + n + i))));
          s2 = _mm256_add_epi32(s2, _mm256_madd_epi16(xv, _mm256_loadu_si256((const __m256i*)(w + 2 * n + i))));
          s3 = _mm256_add_epi32(s3, _mm256_madd_epi16(xv, _mm256_loadu_si256((const __m256i*)(w + 3 * n + i))));
        }
        const __m256i h = _mm256_hadd_epi32(_mm256_hadd_epi32(s0, s1), _mm256_hadd_epi32(s2, s3));
        __m128i v = _mm_add_epi32(_mm256_castsi256_si128(h), _mm256_extracti128_si256(h, 1));
        v = _mm_add_epi32(v, _mm_loadu_si128((const __m128i*)(bq + j0)));
        v = _mm_min_epi32(_mm_max_epi32(v, _mm_setzero_si128()), lim);
        _mm_store_ps(h1 + j0, _mm_mul_ps(_mm_cvtepi32_ps(v), vinv));
      }
    }
#endif
    for (int j = j0; j < l1_; j++) {
      const int16_t* w = wq + size_t(j) * n;
      int32_t s = bq[j];
      for (int i = 0; i < n; i++) s += int32_t(xin[i]) * w[i];
      s = s < 0 ? 0 : s > one ? one : s;
      h1[j] = float(s) * inv;
    }
#ifdef NNUE_PARTS
    if (nnue_parts_stage == 3) return int(h1[0] * 1000 + h1[l1_ - 1]);  // + the first hidden layer
#endif
    const float* w2 = tail_.data() + tail_size_ * size_t(bucket) + size_t(n) * l1_ + l1_;
    const float* b2 = w2 + size_t(l1_) * l2_;
    const float* w3 = b2 + l2_;
    float out = w3[l2_];
#ifdef __AVX2__
    if (l2_ == 32) {
      // the usual size, with its four sums held in registers
      __m256 a0 = _mm256_loadu_ps(b2), a1 = _mm256_loadu_ps(b2 + 8), a2 = _mm256_loadu_ps(b2 + 16), a3 = _mm256_loadu_ps(b2 + 24);
      for (int i = 0; i < l1_; i++) {
        const __m256 xv = _mm256_set1_ps(h1[i]);
        const float* w = w2 + size_t(i) * 32;
        a0 = _mm256_add_ps(a0, _mm256_mul_ps(xv, _mm256_loadu_ps(w)));
        a1 = _mm256_add_ps(a1, _mm256_mul_ps(xv, _mm256_loadu_ps(w + 8)));
        a2 = _mm256_add_ps(a2, _mm256_mul_ps(xv, _mm256_loadu_ps(w + 16)));
        a3 = _mm256_add_ps(a3, _mm256_mul_ps(xv, _mm256_loadu_ps(w + 24)));
      }
      const __m256 zero = _mm256_setzero_ps(), ones = _mm256_set1_ps(1.0f);
      a0 = _mm256_mul_ps(_mm256_min_ps(_mm256_max_ps(a0, zero), ones), _mm256_loadu_ps(w3));
      a1 = _mm256_mul_ps(_mm256_min_ps(_mm256_max_ps(a1, zero), ones), _mm256_loadu_ps(w3 + 8));
      a2 = _mm256_mul_ps(_mm256_min_ps(_mm256_max_ps(a2, zero), ones), _mm256_loadu_ps(w3 + 16));
      a3 = _mm256_mul_ps(_mm256_min_ps(_mm256_max_ps(a3, zero), ones), _mm256_loadu_ps(w3 + 24));
      const __m256 sum = _mm256_add_ps(_mm256_add_ps(a0, a1), _mm256_add_ps(a2, a3));
      __m128 lo = _mm_add_ps(_mm256_castps256_ps128(sum), _mm256_extractf128_ps(sum, 1));
      lo = _mm_add_ps(lo, _mm_movehl_ps(lo, lo));
      lo = _mm_add_ss(lo, _mm_shuffle_ps(lo, lo, 1));
      out += _mm_cvtss_f32(lo);
    } else if (l2_ % 8 == 0) {
      // the second layer's sums in registers, then clamp, weigh and add up
      const int chunks = l2_ / 8;
      __m256 acc2[MAX_LAYER / 8];
      for (int c = 0; c < chunks; c++) acc2[c] = _mm256_loadu_ps(b2 + 8 * c);
      for (int i = 0; i < l1_; i++) {
        const __m256 xv = _mm256_set1_ps(h1[i]);
        const float* w = w2 + size_t(i) * l2_;
        for (int c = 0; c < chunks; c++)
          acc2[c] = _mm256_add_ps(acc2[c], _mm256_mul_ps(xv, _mm256_loadu_ps(w + 8 * c)));
      }
      __m256 sum = _mm256_setzero_ps();
      const __m256 zero = _mm256_setzero_ps(), ones = _mm256_set1_ps(1.0f);
      for (int c = 0; c < chunks; c++)
        sum = _mm256_add_ps(sum, _mm256_mul_ps(_mm256_min_ps(_mm256_max_ps(acc2[c], zero), ones), _mm256_loadu_ps(w3 + 8 * c)));
      __m128 lo = _mm_add_ps(_mm256_castps256_ps128(sum), _mm256_extractf128_ps(sum, 1));
      lo = _mm_add_ps(lo, _mm_movehl_ps(lo, lo));
      lo = _mm_add_ss(lo, _mm_shuffle_ps(lo, lo, 1));
      out += _mm_cvtss_f32(lo);
    } else
#endif
    {
      for (int j = 0; j < l2_; j++) h2[j] = b2[j];
      for (int i = 0; i < l1_; i++) {
        const float xv = h1[i];
        const float* w = w2 + size_t(i) * l2_;
        for (int j = 0; j < l2_; j++) h2[j] += xv * w[j];
      }
      for (int j = 0; j < l2_; j++) {
        float xv = h2[j] < 0 ? 0 : h2[j] > 1 ? 1 : h2[j];
        out += xv * w3[j];
      }
    }
    if (pat_linear_) {
      const float* t = lin_.data() + size_t(bucket) * npat_;
      const uint16_t* c = acc.cfg[stm];
      float p0 = 0, p1 = 0;
      int r = 0;
      for (; r + 2 <= nreg_; r += 2) {
        p0 += t[reg_off_[r] + c[r]];
        p1 += t[reg_off_[r + 1] + c[r + 1]];
      }
      if (r < nreg_) p0 += t[reg_off_[r] + c[r]];
      out += p0 + p1;
    }
    out *= float(NNUE_SCALE);
    return int(out > 9000 ? 9000 : out < -9000 ? -9000 : out);
  }
  const int16_t* ow = out_w_ + size_t(2) * h * bucket;
  int64_t sum = out_b_[bucket];
#ifdef NNUE_PIE
  sum += nn_crelu_dot(x[0], ow, h, qa8_) + int64_t(nn_crelu_dot(x[1], ow + h, h, qa8_));
  return int(sum * NNUE_SCALE / (qa_ * qb_));
#endif
  for (int k = 0; k < 2; k++)
    for (int i = 0; i < h; i++) {
      int32_t v = x[k][i] < 0 ? 0 : x[k][i] > qa_ ? qa_ : x[k][i];
      sum += int64_t(v) * ow[k * h + i];
    }
  return int(sum * NNUE_SCALE / (qa_ * qb_));
}

bool nnue_acc_equal(const NnueAcc& a, const NnueAcc& b) {
  for (int side = 0; side < 2; side++)
    for (int i = 0; i < hidden_; i++)
      if (a.v[side][i] != b.v[side][i]) return false;
  for (int side = 0; side < 2; side++)
    for (int r = 0; r < nreg_; r++)
      if (a.cfg[side][r] != b.cfg[side][r]) return false;
  return true;
}

int nnue_evaluate(const Position& pos) {
  NnueAcc acc;
  nnue_refresh(pos, &acc);
  return nnue_evaluate_acc(acc, pos.stm, popcount(pos.pieces[0] | pos.pieces[1]));
}
