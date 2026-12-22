/******************************************************************************
*
* Notepad2-mod
*
* Base64.c
*   Byte-oriented Base64 encoding and decoding helpers
*
* See README.md for more information about this source code.
* See LICENSE for details about distribution and modification.
*
******************************************************************************/

#include "Base64.h"

static const char Base64EncodingTable[] =
  "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

// -1: invalid, -2: ignored whitespace, -3: padding.
// Both standard (+, /) and URL-safe (-, _) alphabets are accepted.
static const signed char Base64DecodingTable[256] = {
  -1, -1, -1, -1, -1, -1, -1, -1, -1, -2, -2, -1, -1, -2, -1, -1,
  -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1,
  -2, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, 62, -1, 62, -1, 63,
  52, 53, 54, 55, 56, 57, 58, 59, 60, 61, -1, -1, -1, -3, -1, -1,
  -1,  0,  1,  2,  3,  4,  5,  6,  7,  8,  9, 10, 11, 12, 13, 14,
  15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, -1, -1, -1, -1, 63,
  -1, 26, 27, 28, 29, 30, 31, 32, 33, 34, 35, 36, 37, 38, 39, 40,
  41, 42, 43, 44, 45, 46, 47, 48, 49, 50, 51, -1, -1, -1, -1, -1,
  -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1,
  -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1,
  -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1,
  -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1,
  -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1,
  -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1,
  -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1,
  -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1
};

size_t Base64_Encode(const unsigned char *pchSrc, size_t cbSrc,
                     char *pchDst, size_t cbDst)
{
  size_t cbNeeded = Base64_EncodeSize(cbSrc);
  size_t i = 0;
  size_t o = 0;

  if (cbDst < cbNeeded)
    return 0;
  if (cbSrc == 0)
    return 0;

  while (i + 3 <= cbSrc) {
    unsigned int v = ((unsigned int)pchSrc[i] << 16) |
                     ((unsigned int)pchSrc[i + 1] << 8) |
                     (unsigned int)pchSrc[i + 2];
    pchDst[o++] = Base64EncodingTable[(v >> 18) & 0x3F];
    pchDst[o++] = Base64EncodingTable[(v >> 12) & 0x3F];
    pchDst[o++] = Base64EncodingTable[(v >> 6) & 0x3F];
    pchDst[o++] = Base64EncodingTable[v & 0x3F];
    i += 3;
  }

  if (i < cbSrc) {
    unsigned int v = (unsigned int)pchSrc[i] << 16;
    if (i + 1 < cbSrc)
      v |= (unsigned int)pchSrc[i + 1] << 8;
    pchDst[o++] = Base64EncodingTable[(v >> 18) & 0x3F];
    pchDst[o++] = Base64EncodingTable[(v >> 12) & 0x3F];
    pchDst[o++] = (i + 1 < cbSrc) ? Base64EncodingTable[(v >> 6) & 0x3F] : '=';
    pchDst[o++] = '=';
  }

  return o;
}

int Base64_Decode(const char *pchSrc, size_t cchSrc,
                  unsigned char *pchDst, size_t cbDst, size_t *pcbOut)
{
  size_t i;
  size_t o = 0;
  size_t symbols = 0;
  size_t padding = 0;
  unsigned int acc = 0;
  int bits = 0;

  if (pcbOut == NULL)
    return 0;
  *pcbOut = 0;

  for (i = 0; i < cchSrc; i++) {
    signed char v = Base64DecodingTable[(unsigned char)pchSrc[i]];
    if (v == -2)
      continue;
    if (v == -3) {
      padding++;
      continue;
    }
    if (v < 0 || padding > 0)
      return 0;

    acc = (acc << 6) | (unsigned int)v;
    bits += 6;
    symbols++;

    if (bits >= 8) {
      bits -= 8;
      if (o >= cbDst)
        return 0;
      pchDst[o++] = (unsigned char)((acc >> bits) & 0xFF);
    }
  }

  if (symbols % 4 == 1)
    return 0;
  if (padding > 2)
    return 0;
  if (padding > 0 && (symbols + padding) % 4 != 0)
    return 0;

  *pcbOut = o;
  return 1;
}
