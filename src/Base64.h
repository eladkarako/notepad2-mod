/******************************************************************************
*
* Notepad2-mod
*
* Base64.h
*   Byte-oriented Base64 encoding and decoding helpers
*
* See README.md for more information about this source code.
* See LICENSE for details about distribution and modification.
*
******************************************************************************/

#ifndef NOTEPAD2_BASE64_H
#define NOTEPAD2_BASE64_H

#include <stddef.h>

// Encoded size for an input of cbSrc bytes, including padding.
static __inline size_t Base64_EncodeSize(size_t cbSrc)
{
  return ((cbSrc + 2) / 3) * 4;
}

// Upper bound for the decoded size of cchSrc Base64 characters.
static __inline size_t Base64_DecodeSizeMax(size_t cchSrc)
{
  return ((cchSrc + 3) / 4) * 3;
}

// Encodes raw bytes with the standard Base64 alphabet and padding.
// Returns the number of characters written, or 0 if the buffer is too small.
size_t Base64_Encode(const unsigned char *pchSrc, size_t cbSrc,
                     char *pchDst, size_t cbDst);

// Decodes standard or URL-safe Base64 text. ASCII whitespace is ignored and
// padding is optional. Output may contain NUL bytes. Returns 1 on success and
// stores the decoded length in *pcbOut, or returns 0 on invalid input or when
// the destination buffer is too small.
int Base64_Decode(const char *pchSrc, size_t cchSrc,
                  unsigned char *pchDst, size_t cbDst, size_t *pcbOut);

#endif // NOTEPAD2_BASE64_H
