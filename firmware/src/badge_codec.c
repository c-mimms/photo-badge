#include "badge_codec.h"

static int lz4_length(const unsigned char **in, const unsigned char *end, int n)
{
    if (n != 15) {
        return n;
    }
    for (;;) {
        if (*in >= end || n > 65535) {
            return -1;
        }
        int c = *(*in)++;
        n += c;
        if (c != 255) {
            return n;
        }
    }
}

/* Standard LZ4 block format. Returns the decoded size, or -1 for bad input. */
int lz4_decode(const unsigned char *in, int n, unsigned char *out, int cap)
{
    const unsigned char *end = in + n;
    int pos = 0;
    while (in < end) {
        int token = *in++;
        int len = lz4_length(&in, end, token >> 4);
        if (len < 0 || len > end - in || len > cap - pos) {
            return -1;
        }
        while (len--) {
            out[pos++] = *in++;
        }
        if (in == end) {
            return pos;
        }
        if (end - in < 2) {
            return -1;
        }
        int back = in[0] | in[1] << 8;
        in += 2;
        len = lz4_length(&in, end, token & 15);
        if (len < 0 || !back || back > pos || len + 4 > cap - pos) {
            return -1;
        }
        len += 4;
        while (len--) {
            out[pos] = out[pos - back];
            pos++;
        }
    }
    return pos;
}

static unsigned mix(unsigned a, unsigned b)
{
    unsigned r = (2 * (a >> 11) + (b >> 11)) / 3;
    unsigned g = (2 * (a >> 5 & 63) + (b >> 5 & 63)) / 3;
    unsigned l = (2 * (a & 31) + (b & 31)) / 3;
    return r << 11 | g << 5 | l;
}

/* A block is 4x4 pixels in 8 bytes: two RGB565 colours, then 2 bits per pixel.
   Decodes one row of blocks into 4 lines of big-endian RGB565. */
void block_row_decode(const unsigned char *in, int w, unsigned char *out)
{
    for (int x = 0; x < w; x += 4, in += 8) {
        unsigned c[4];
        c[0] = in[0] | in[1] << 8;
        c[1] = in[2] | in[3] << 8;
        c[2] = mix(c[0], c[1]);
        c[3] = mix(c[1], c[0]);
        for (int y = 0; y < 4; y++) {
            unsigned char *d = out + (y * w + x) * 2;
            unsigned bits = in[4 + y];
            for (int i = 0; i < 4; i++, bits >>= 2) {
                unsigned v = c[bits & 3];
                *d++ = v >> 8;
                *d++ = v;
            }
        }
    }
}
