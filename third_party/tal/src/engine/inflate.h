// Retro Checkers - raw deflate decoder (see inflate.cpp).
#pragma once
#include <stddef.h>
#include "board.h"

// Decode a raw deflate stream (no zlib header) into out; returns the number
// of bytes written, 0 on an error.
size_t inflate_raw(const u8* in, size_t inlen, u8* out, size_t outlen);
