/* compressr - one binary, two modes, for the 07 demo.
 *
 *   ./compressr compress    plaintext on stdin  -> base64 blob on stdout
 *   ./compressr decompress  base64 blob on stdin -> plaintext on stdout
 *
 * The decompress path has the deliberate bug: the blob's 2-byte header
 * declares the output size, the buffer is malloc'd from that declaration,
 * and the RLE copy writes whatever the data expands to. Shrink the header
 * and the copy overflows the heap chunk - glibc aborts loudly at free().
 *
 * The whole pipeline is ordinary functions so gdb can `call` each stage:
 *
 *   bin_compress(data, len, *out_len) -> heap buffer
 *     [header with declared len][RLE pairs]  (raw binary, no base64)
 *   bin_decompress(bin, bin_len, *out_len) -> heap buffer
 *     [header][RLE pairs] -> malloc(header) + copy <- the bug
 *
 *   heap_compress / heap_decompress: same wire, but wrapped in base64
 *   (the text-safe transport for the stdin/stdout modes).
 */

#include "codec.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define WIRE_HEADER 2

/*
 * THE function to call from gdb.
 *
 *   (gdb) call (unsigned char *) heap_compress("my secret data", 14, (size_t *)($rsp-8))
 *   (gdb) x/s $1
 *
 * Compresses raw data, prepends the 2-byte LE declared length (== the
 * real length here), base64-encodes the whole wire, and returns a NUL-
 * terminated heap buffer. *out_len gets the blob length (not counting
 * the NUL).
 */
/*
 * The raw-binary core: no base64 anywhere. THE function to call from gdb
 * when the data has bytes base64 would complicate (NULs, arbitrary binary).
 *
 *   (gdb) call (unsigned char *) bin_compress("my secret data", 14, (size_t *)($rsp-8))
 *   (gdb) x/16xb $1
 *
 * Compresses raw data and returns the wire format directly:
 *   [2-byte LE declared length (== real length here)][RLE pairs]
 * NUL-terminated heap buffer; *out_len gets the wire length (not counting
 * the NUL).
 */
unsigned char *bin_compress(const unsigned char *data, size_t len,
                            size_t *out_len) {
    unsigned char *rle;
    size_t rle_len;

    if (len == 0 || data == NULL) {
        *out_len = 0;
        return NULL;
    }

    rle = rle_compress(data, len, &rle_len);
    if (rle == NULL) {
        *out_len = 0;
        return NULL;
    }

    unsigned char *wire = malloc(WIRE_HEADER + rle_len + 1);
    if (wire == NULL) {
        free(rle);
        *out_len = 0;
        return NULL;
    }
    wire[0] = (unsigned char)(len & 0xFF);
    wire[1] = (unsigned char)((len >> 8) & 0xFF);
    memcpy(wire + WIRE_HEADER, rle, rle_len);
    wire[WIRE_HEADER + rle_len] = '\0';
    free(rle);

    *out_len = WIRE_HEADER + rle_len;
    return wire;
}

/*
 * The vulnerable raw-binary counterpart: read the DECLARED length, malloc
 * that, copy the REAL decompressed size into it. Same bug as
 * heap_decompress, minus the base64 wrapper. *bin_len is the length of
 * the raw wire input.
 */
unsigned char *bin_decompress(const unsigned char *bin, size_t bin_len,
                              size_t *out_len) {
    if (bin == NULL || bin_len < WIRE_HEADER + 2) {
        *out_len = 0;
        return NULL;
    }

    size_t declared = bin[0] | (bin[1] << 8);
    const unsigned char *rle = bin + WIRE_HEADER;
    size_t rle_len = bin_len - WIRE_HEADER;

    if (rle_len % 2 != 0) {
        *out_len = 0;
        return NULL;
    }

    /* the bug: allocation sized from the header... */
    unsigned char *out = malloc(declared + 1);
    if (out == NULL) {
        *out_len = 0;
        return NULL;
    }

    /* ...copy sized by the data */
    size_t o = 0;
    for (size_t i = 0; i < rle_len; i += 2) {
        unsigned char count = rle[i];
        unsigned char value = rle[i + 1];
        for (unsigned char n = 0; n < count; n++)
            out[o++] = value;
    }
    out[o] = '\0';
    *out_len = o;

    /* NOTE: out is intentionally returned still-owned (caller frees); the
     * overflow damage is done by the copy loop above */
    return out;
}

unsigned char *heap_compress(const unsigned char *data, size_t len,
                             size_t *out_len) {
    unsigned char *rle;
    size_t rle_len;

    if (len == 0 || data == NULL) {
        *out_len = 0;
        return NULL;
    }

    rle = rle_compress(data, len, &rle_len);
    if (rle == NULL) {
        *out_len = 0;
        return NULL;
    }

    unsigned char *wire = malloc(WIRE_HEADER + rle_len);
    if (wire == NULL) {
        free(rle);
        *out_len = 0;
        return NULL;
    }
    wire[0] = (unsigned char)(len & 0xFF);
    wire[1] = (unsigned char)((len >> 8) & 0xFF);
    memcpy(wire + WIRE_HEADER, rle, rle_len);
    free(rle);

    char *b64 = b64_encode(wire, WIRE_HEADER + rle_len);
    free(wire);

    *out_len = strlen(b64);
    return (unsigned char *)b64;
}

/*
 * The vulnerable counterpart: decode, read the DECLARED length, malloc
 * that, copy the REAL decompressed size into it. Returns heap buffer +
 * actual decompressed length through *out_len.
 */
unsigned char *heap_decompress(const unsigned char *b64, size_t *out_len) {
    size_t raw_len;
    unsigned char *raw = b64_decode((const char *)b64, &raw_len);
    if (raw == NULL || raw_len < WIRE_HEADER + 2) {
        free(raw);
        *out_len = 0;
        return NULL;
    }

    size_t declared = raw[0] | (raw[1] << 8);
    const unsigned char *rle = raw + WIRE_HEADER;
    size_t rle_len = raw_len - WIRE_HEADER;

    if (rle_len % 2 != 0) {
        free(raw);
        *out_len = 0;
        return NULL;
    }

    /* the bug: allocation sized from the header... */
    unsigned char *out = malloc(declared + 1);
    if (out == NULL) {
        free(raw);
        *out_len = 0;
        return NULL;
    }

    /* ...copy sized by the data */
    size_t o = 0;
    for (size_t i = 0; i < rle_len; i += 2) {
        unsigned char count = rle[i];
        unsigned char value = rle[i + 1];
        for (unsigned char n = 0; n < count; n++)
            out[o++] = value;
    }
    out[o] = '\0';
    *out_len = o;

    free(raw);
    /* NOTE: out is intentionally returned still-owned (caller frees); the
     * overflow damage is done by the copy loop above */
    return out;
}

static int do_compress(void) {
    unsigned char *data = NULL;
    size_t cap = 0, len = 0;

    /* read all of stdin (multi-line friendly) */
    size_t n;
    cap = 1 << 16;
    data = malloc(cap);
    while ((n = fread(data + len, 1, cap - len, stdin)) > 0) {
        len += n;
        if (len == cap) {
            cap *= 2;
            unsigned char *tmp = realloc(data, cap);
            if (tmp == NULL) {
                free(data);
                return 1;
            }
            data = tmp;
        }
    }
    if (len == 0) {
        fprintf(stderr, "no input\n");
        free(data);
        return 1;
    }

    size_t blob_len;
    unsigned char *blob = heap_compress(data, len, &blob_len);
    if (blob == NULL) {
        fprintf(stderr, "compress failed\n");
        free(data);
        return 1;
    }
    fwrite(blob, 1, blob_len, stdout);
    putchar('\n');

    free(blob);
    free(data);
    return 0;
}

static int do_decompress(void) {
    char *line = NULL;
    size_t cap = 0;

    if (getline(&line, &cap, stdin) < 0) {
        fprintf(stderr, "no input\n");
        free(line);
        return 1;
    }
    line[strcspn(line, "\r\n")] = '\0';

    size_t out_len;
    unsigned char *out = heap_decompress((unsigned char *)line, &out_len);
    if (out == NULL) {
        fprintf(stderr, "malformed blob\n");
        free(line);
        return 1;
    }

    fwrite(out, 1, out_len, stdout);
    putchar('\n');
    free(out);
    free(line);
    return 0;
}

/* binary variants: read raw stdin, write raw stdout - no base64 layer */
static int do_compressbin(void) {
    unsigned char *data = NULL;
    size_t cap = 0, len = 0;

    cap = 1 << 16;
    data = malloc(cap);
    size_t n;
    while ((n = fread(data + len, 1, cap - len, stdin)) > 0) {
        len += n;
        if (len == cap) {
            cap *= 2;
            unsigned char *tmp = realloc(data, cap);
            if (tmp == NULL) {
                free(data);
                return 1;
            }
            data = tmp;
        }
    }
    if (len == 0) {
        fprintf(stderr, "no input\n");
        free(data);
        return 1;
    }

    size_t wire_len;
    unsigned char *wire = bin_compress(data, len, &wire_len);
    if (wire == NULL) {
        fprintf(stderr, "compress failed\n");
        free(data);
        return 1;
    }
    fwrite(wire, 1, wire_len, stdout);

    free(wire);
    free(data);
    return 0;
}

static int do_decompressbin(void) {
    unsigned char *data = NULL;
    size_t cap = 0, len = 0;

    cap = 1 << 16;
    data = malloc(cap);
    size_t n;
    while ((n = fread(data + len, 1, cap - len, stdin)) > 0) {
        len += n;
        if (len == cap) {
            cap *= 2;
            unsigned char *tmp = realloc(data, cap);
            if (tmp == NULL) {
                free(data);
                return 1;
            }
            data = tmp;
        }
    }
    if (len == 0) {
        fprintf(stderr, "no input\n");
        free(data);
        return 1;
    }

    size_t out_len;
    unsigned char *out = bin_decompress(data, len, &out_len);
    if (out == NULL) {
        fprintf(stderr, "malformed wire\n");
        free(data);
        return 1;
    }

    fwrite(out, 1, out_len, stdout);

    free(out);
    free(data);
    return 0;
}

int main(int argc, char **argv) {
    if (argc != 2) {
usage:
        fprintf(stderr, "usage: compressr compress|decompress|compressbin|decompressbin\n");
        return 1;
    }
    if (strcmp(argv[1], "compress") == 0)
        return do_compress();
    if (strcmp(argv[1], "decompress") == 0)
        return do_decompress();
    if (strcmp(argv[1], "compressbin") == 0)
        return do_compressbin();
    if (strcmp(argv[1], "decompressbin") == 0)
        return do_decompressbin();
    goto usage;
}
