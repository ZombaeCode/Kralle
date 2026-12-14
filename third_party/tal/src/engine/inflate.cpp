// Retro Checkers - raw deflate (RFC 1951) decoder for the endgame database
// blocks, written after Mark Adler's puff.c: small, no tables beyond the two
// canonical Huffman codes, the same code on the PC and the board.
#include "inflate.h"

namespace {

struct State {
  const u8* in;
  size_t inlen, incnt;
  u8* out;
  size_t outlen, outcnt;
  u32 bitbuf;
  int bitcnt;
  bool error;
};

struct Huffman {
  short count[16];
  short symbol[288];
};

int bits(State& s, int need) {
  u32 val = s.bitbuf;
  while (s.bitcnt < need) {
    if (s.incnt == s.inlen) {
      s.error = true;
      return 0;
    }
    val |= u32(s.in[s.incnt++]) << s.bitcnt;
    s.bitcnt += 8;
  }
  s.bitbuf = val >> need;
  s.bitcnt -= need;
  return int(val & ((1u << need) - 1));
}

int decode(State& s, const Huffman& h) {
  int code = 0, first = 0, index = 0;
  for (int len = 1; len <= 15; len++) {
    code |= bits(s, 1);
    if (s.error) return -1;
    int count = h.count[len];
    if (code - count < first) return h.symbol[index + (code - first)];
    index += count;
    first += count;
    first <<= 1;
    code <<= 1;
  }
  return -1;
}

int construct(Huffman& h, const short* length, int n) {
  for (int len = 0; len <= 15; len++) h.count[len] = 0;
  for (int sym = 0; sym < n; sym++) h.count[length[sym]]++;
  if (h.count[0] == n) return 0;
  int left = 1;
  for (int len = 1; len <= 15; len++) {
    left <<= 1;
    left -= h.count[len];
    if (left < 0) return left;
  }
  short offs[16];
  offs[1] = 0;
  for (int len = 1; len < 15; len++) offs[len + 1] = short(offs[len] + h.count[len]);
  for (int sym = 0; sym < n; sym++)
    if (length[sym]) h.symbol[offs[length[sym]]++] = short(sym);
  return left;
}

const short LBASE[29] = {3,  4,  5,  6,  7,  8,  9,  10, 11,  13,  15,  17,  19,  23, 27,
                         31, 35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258};
const short LEXT[29] = {0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0};
const short DBASE[30] = {1,   2,   3,   4,   5,   7,    9,    13,   17,   25,   33,   49,   65,    97,    129,
                         193, 257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577};
const short DEXT[30] = {0, 0, 0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6, 7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13};

bool codes(State& s, const Huffman& lencode, const Huffman& distcode) {
  for (;;) {
    int sym = decode(s, lencode);
    if (sym < 0) return false;
    if (sym < 256) {
      if (s.outcnt == s.outlen) return false;
      s.out[s.outcnt++] = u8(sym);
    } else if (sym == 256) {
      return true;
    } else {
      sym -= 257;
      if (sym >= 29) return false;
      int len = LBASE[sym] + bits(s, LEXT[sym]);
      int dsym = decode(s, distcode);
      if (dsym < 0 || dsym >= 30) return false;
      size_t dist = size_t(DBASE[dsym]) + size_t(bits(s, DEXT[dsym]));
      if (s.error || dist > s.outcnt || s.outcnt + size_t(len) > s.outlen) return false;
      for (; len; len--, s.outcnt++) s.out[s.outcnt] = s.out[s.outcnt - dist];
    }
  }
}

bool stored(State& s) {
  s.bitbuf = 0;
  s.bitcnt = 0;
  if (s.incnt + 4 > s.inlen) return false;
  unsigned len = s.in[s.incnt] | (s.in[s.incnt + 1] << 8);
  unsigned nlen = s.in[s.incnt + 2] | (s.in[s.incnt + 3] << 8);
  s.incnt += 4;
  if (len != (~nlen & 0xFFFF) || s.incnt + len > s.inlen || s.outcnt + len > s.outlen) return false;
  for (; len; len--) s.out[s.outcnt++] = s.in[s.incnt++];
  return true;
}

bool fixed(State& s) {
  static Huffman lencode, distcode;
  static bool ready;
  if (!ready) {
    short lengths[288];
    int sym = 0;
    for (; sym < 144; sym++) lengths[sym] = 8;
    for (; sym < 256; sym++) lengths[sym] = 9;
    for (; sym < 280; sym++) lengths[sym] = 7;
    for (; sym < 288; sym++) lengths[sym] = 8;
    construct(lencode, lengths, 288);
    for (sym = 0; sym < 30; sym++) lengths[sym] = 5;
    construct(distcode, lengths, 30);
    ready = true;
  }
  return codes(s, lencode, distcode);
}

bool dynamic(State& s) {
  static const short ORDER[19] = {16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15};
  short lengths[320];
  Huffman lencode, distcode;
  int nlen = bits(s, 5) + 257, ndist = bits(s, 5) + 1, ncode = bits(s, 4) + 4;
  if (s.error || nlen > 286 || ndist > 30) return false;
  int index = 0;
  for (; index < ncode; index++) lengths[ORDER[index]] = short(bits(s, 3));
  for (; index < 19; index++) lengths[ORDER[index]] = 0;
  if (s.error || construct(lencode, lengths, 19) != 0) return false;
  index = 0;
  while (index < nlen + ndist) {
    int sym = decode(s, lencode);
    if (sym < 0) return false;
    if (sym < 16) {
      lengths[index++] = short(sym);
    } else {
      short len = 0;
      if (sym == 16) {
        if (!index) return false;
        len = lengths[index - 1];
        sym = 3 + bits(s, 2);
      } else if (sym == 17) {
        sym = 3 + bits(s, 3);
      } else {
        sym = 11 + bits(s, 7);
      }
      if (s.error || index + sym > nlen + ndist) return false;
      while (sym--) lengths[index++] = len;
    }
  }
  if (!lengths[256]) return false;
  int err = construct(lencode, lengths, nlen);
  if (err < 0 || (err > 0 && nlen - lencode.count[0] != 1)) return false;
  err = construct(distcode, lengths + nlen, ndist);
  if (err < 0 || (err > 0 && ndist - distcode.count[0] != 1)) return false;
  return codes(s, lencode, distcode);
}

}  // namespace

size_t inflate_raw(const u8* in, size_t inlen, u8* out, size_t outlen) {
  State s{in, inlen, 0, out, outlen, 0, 0, 0, false};
  int last;
  do {
    last = bits(s, 1);
    int type = bits(s, 2);
    if (s.error) return 0;
    bool ok = type == 0 ? stored(s) : type == 1 ? fixed(s) : type == 2 ? dynamic(s) : false;
    if (!ok || s.error) return 0;
  } while (!last);
  return s.outcnt;
}
