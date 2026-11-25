/* Tiny RLE codec + base64, shared by the compress and decompress binaries.
 * No bugs live here - the vulnerability is in process_input.c. */

#include "codec.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/*
 * RLE format: pairs of (count, byte). count is a single byte, 1..255.
 * e.g. "aaab" -> {3,'a',1,'b'}
 * Both return malloc'd buffers; caller frees. Both set *out_len.
 */
unsigned char *rle_compress(const unsigned char *in, size_t in_len,
                            size_t *out_len) {
    if (in_len == 0) {
        *out_len = 0;
        return NULL;
    }

    /* worst case: no runs, one pair per input byte */
    unsigned char *out = malloc(2 * in_len);
    size_t o = 0, i = 0;

    while (i < in_len) {
        unsigned char c = in[i];
        unsigned char run = 1;
        while (run < 255 && i + run < in_len && in[i + run] == c)
            run++;
        out[o++] = run;
        out[o++] = c;
        i += run;
    }

    *out_len = o;
    return out;
}

unsigned char *rle_decompress(const unsigned char *in, size_t in_len,
                              size_t *out_len) {
    if (in_len % 2 != 0)
        return NULL;

    size_t total = 0;
    for (size_t i = 0; i < in_len; i += 2)
        total += in[i];

    unsigned char *out = malloc(total + 1);
    size_t o = 0;
    for (size_t i = 0; i < in_len; i += 2) {
        memset(out + o, in[i + 1], in[i]);
        o += in[i];
    }
    out[o] = '\0';
    *out_len = o;
    return out;
}

static const char B64[] =
    "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

char *b64_encode(const unsigned char *in, size_t in_len) {
    size_t olen = (in_len + 2) / 3 * 4 + 1;
    char *out = malloc(olen);
    size_t o = 0, i;
    unsigned int acc = 0;
    int bits = 0;

    for (i = 0; i < in_len; i++) {
        acc = (acc << 8) | in[i];
        bits += 8;
        while (bits >= 6) {
            bits -= 6;
            out[o++] = B64[(acc >> bits) & 0x3F];
        }
    }
    if (bits > 0) {
        out[o++] = B64[(acc << (6 - bits)) & 0x3F];
    }
    while (o % 4 != 0)
        out[o++] = '=';
    out[o] = '\0';
    return out;
}

unsigned char *b64_decode(const char *in, size_t *out_len) {
    static int rev[256];
    static int rev_init = 0;

    if (!rev_init) {
        for (int i = 0; i < 256; i++)
            rev[i] = -1;
        for (int i = 0; i < 64; i++)
            rev[(unsigned char)B64[i]] = i;
        rev_init = 1;
    }

    size_t n = strlen(in);
    while (n > 0 && (in[n - 1] == '='))
        n--; /* ignore padding */

    size_t cap = n / 4 * 3 + 3;
    unsigned char *out = malloc(cap);
    size_t o = 0;
    unsigned int acc = 0;
    int bits = 0;

    for (size_t i = 0; i < n; i++) {
        int v = rev[(unsigned char)in[i]];
        if (v < 0) {
            free(out);
            return NULL;
        }
        acc = (acc << 6) | (unsigned)v;
        bits += 6;
        if (bits >= 8) {
            bits -= 8;
            out[o++] = (acc >> bits) & 0xFF;
        }
    }

    *out_len = o;
    return out;
}
