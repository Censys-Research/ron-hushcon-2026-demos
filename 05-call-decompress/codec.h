/* Shared helpers for the 07 demo: tiny RLE codec + base64. */

#ifndef CODEC_H
#define CODEC_H

#include <stddef.h>
#include <stdint.h>

unsigned char *rle_compress(const unsigned char *in, size_t in_len,
                            size_t *out_len);
unsigned char *rle_decompress(const unsigned char *in, size_t in_len,
                              size_t *out_len);
char *b64_encode(const unsigned char *in, size_t in_len);
unsigned char *b64_decode(const char *in, size_t *out_len);

#endif
