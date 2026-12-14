// Retro Checkers - NNUE evaluation (tools/nnue/train.py).
//
// Inputs, per perspective (each side sees the board as if it were Black,
// moving down: White's squares mirror as 31 - s): 4 kinds x 32 squares -
// own man, own king, other man, other king - 128 features, one shared
// feature transformer.
//   acc_side = ft_b + sum of ft_w[feature]          (int16, x QA)
//   out = out_b + out_w . [clamp(acc_stm, 0, QA), clamp(acc_other, 0, QA)]
//   score (hundredths of a man) = out * SCALE / (QA * QB)
// Version 3 has B output layers ("buckets") over the one transformer; the
// number of pieces on the board picks the layer through a table in the file.
// File "RCNN": u32 version, u32 hidden H, [version 2+: u32 QA, u32 QB],
// [version 3: u32 B, u8 bucket[28] indexed by the piece count],
// int16 ft_w[128][H], int16 ft_b[H], int16 out_w[B][2H], int32 out_b[B] -
// little endian. Version 1 files have QA 255, QB 64; versions 1 and 2 B = 1.
// Version 4 (PC): two hidden layers after the transformer, computed in
// float, one set per bucket. Header as version 3, then u32 L1, u32 L2;
// int16 ft_w, ft_b; then per bucket float32 W1t[2H][L1], b1[L1],
// W2t[L1][L2], b2[L2], W3[L2], b3:
//   x = clamp(acc, 0, QA) / QA;  h1 = clamp(b1 + x W1t, 0, 1);
//   h2 = clamp(b2 + h1 W2t, 0, 1);  score = SCALE * (b3 + h2 . W3)
// Version 5: version 4 plus pattern inputs (docs/PATTERN-INPUTS.md). After
// L2: u32 R, then R records of 8 bytes (u8 k, then k view squares, padded);
// int16 ft_w, ft_b, then int16 rows for every arrangement of every region
// (5^k each, in order), then the tails. Each view's accumulator also gets
// the row of the arrangement each region shows.
// Version 6: linear patterns. The version 5 header and regions; int16 ft_w,
// ft_b (no arrangement rows); the tails; then float32 [bucket][arrangements]:
// the value of each region's arrangement in the side to move's view is added
// to the output before the scale.
// Version 7: pattern sums as inputs to the first hidden layer. The version 5
// header and regions, then u32 P; int16 ft_w, ft_b, then int16 [arrangements][P]
// and int16 bias [P]; the tails, whose first layer has 2H + 2P inputs: the
// two accumulators, then each view's clipped sum of its regions' rows.
#pragma once
#include <stddef.h>
#include "board.h"

// The widest net this build takes; it also sizes the search's accumulator
// stack (MAX_PLY + 2 of them, 4 bytes per unit): the board builds with 64.
#ifndef NNUE_MAX_HIDDEN
#define NNUE_MAX_HIDDEN 512
#endif
enum { NNUE_FEATURES = 128, NNUE_SCALE = 400, NNUE_MAX_BUCKETS = 8, NNUE_BUCKET_MAP = 28 };

// Parse the file into mem (nnue_bytes(file) bytes, 4-byte aligned; on the
// board internal SRAM, 16-byte aligned). False if the file is not a usable net.
size_t nnue_bytes(const u8* file, size_t size);
bool nnue_load(const u8* file, size_t size, void* mem);
#ifdef NNUE_PARTS
extern int nnue_parts_stage;
#endif
bool nnue_ready();
void nnue_set_prefetch(bool on);  // version 7: prefetch the pattern rows (default on; same result)
void nnue_set_sparse(bool on);  // first hidden layer over the non-zero inputs only (default on; same result)
int nnue_hidden();
int nnue_evaluate(const Position& pos);  // side to move's view (from scratch)

// Incremental use: the transformer outputs of both perspectives (indexed by
// colour). A child's come from its parent's: the moving piece leaves its
// square and lands (crowned or not), captured pieces leave - int16 adds
// that wrap exactly as the from-scratch sum would.
enum { NNUE_MAX_REGIONS = 64 };
struct alignas(16) NnueAcc {  // 16-byte aligned for the S3 SIMD kernels
  int16_t v[2][NNUE_MAX_HIDDEN];
  // pattern inputs (version 5): the arrangement each region shows, per view -
  // a child's come from its parent's by adding the changed squares' weights
  uint16_t cfg[2][NNUE_MAX_REGIONS];
};
void nnue_refresh(const Position& pos, NnueAcc* acc);
// parent: the position before m; acc_parent its accumulator.
void nnue_update(const NnueAcc& acc_parent, const Position& parent, const Move& m, NnueAcc* acc);
int nnue_evaluate_acc(const NnueAcc& acc, int stm, int pieces);  // pieces on the board
bool nnue_acc_equal(const NnueAcc& a, const NnueAcc& b);
