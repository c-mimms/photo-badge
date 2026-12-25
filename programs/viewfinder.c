#include "badge.h"

/*
 * Draws one baseline JPEG at twice its size, centred on the screen, then returns.
 * The phone's camera remote writes it here once, writes a picture to JPEG_AT, and calls it for each picture.
 * JPEG_AT holds the length (4 bytes) and then the picture. It returns 0, or a number that says what was wrong.
 */
#define SIDE 180
#define WIDE 192
#define JPEG_MAX (16 * 1024 - 4)

#ifdef __APPLE__
u8 jpeg_at[JPEG_MAX + 4];
#define JPEG_AT jpeg_at
#define ENTRY int entry(const struct badge_api *b)
#else
#define JPEG_AT ((const u8 *)0x19A000)
#define ENTRY __attribute__((section(".text.entry"))) int entry(const struct badge_api *b)
#endif

struct huff {
    int first[17], end[17], at[17];
    u8 value[256];
};

struct part {
    u8 id, h, v, quant, dc, ac;
    int last;
    u8 px[256];
};

static const u8 zigzag[64] = {
    0, 1, 8, 16, 9, 2, 3, 10, 17, 24, 32, 25, 18, 11, 4, 5,
    12, 19, 26, 33, 40, 48, 41, 34, 27, 20, 13, 6, 7, 14, 21, 28,
    35, 42, 49, 56, 57, 50, 43, 36, 29, 22, 15, 23, 30, 37, 44, 51,
    58, 59, 52, 45, 38, 31, 39, 46, 53, 60, 61, 54, 47, 55, 62, 63,
};

static struct huff huffs[4];
static struct part parts[3];
static u8 quants[4][64];
static u16 rows[16][WIDE];
static u32 line[SIDE];
static int block[64];
static const u8 *in, *in_end;
static u32 bits;
static int bit_n, overrun;

static int bit(void)
{
    if (!bit_n) {
        bits = 0;
        if (in >= in_end) {
            overrun = 1;
        } else if (*in != 0xFF) {
            bits = *in++;
        } else if (in + 1 < in_end && !in[1]) {
            bits = 0xFF;
            in += 2;
        } else {
            overrun = 1;
        }
        bit_n = 8;
    }
    bit_n--;
    return bits >> bit_n & 1;
}

static int symbol(const struct huff *h)
{
    int code = 0;
    for (int n = 1; n <= 16; n++) {
        code = code << 1 | bit();
        if (code < h->end[n]) {
            return h->value[(h->at[n] + code - h->first[n]) & 255];
        }
    }
    overrun = 1;
    return 0;
}

static int number(int n)
{
    int v = 0;
    for (int i = 0; i < n; i++) {
        v = v << 1 | bit();
    }
    return n && v < 1 << (n - 1) ? v - (1 << n) + 1 : v;
}

/* One pass of the 8-point inverse transform, with cosines scaled by 2048. */
static void inverse(int *p, int step, int round, int shift)
{
    int a = p[0] * 2048 + round, b = p[4 * step] * 2048;
    int c = p[2 * step], d = p[6 * step];
    int e = c * 2676 + d * 1108, f = c * 1108 - d * 2676;
    int s0 = a + b + e, s3 = a + b - e, s1 = a - b + f, s2 = a - b - f;
    int q = p[step], r = p[3 * step], s = p[5 * step], t = p[7 * step];
    int o0 = q * 2841 + r * 2408 + s * 1609 + t * 565;
    int o1 = q * 2408 - r * 565 - s * 2841 - t * 1609;
    int o2 = q * 1609 - r * 2841 + s * 565 + t * 2408;
    int o3 = q * 565 - r * 1609 + s * 2408 - t * 2841;
    p[0] = (s0 + o0) >> shift;
    p[7 * step] = (s0 - o0) >> shift;
    p[step] = (s1 + o1) >> shift;
    p[6 * step] = (s1 - o1) >> shift;
    p[2 * step] = (s2 + o2) >> shift;
    p[5 * step] = (s2 - o2) >> shift;
    p[3 * step] = (s3 + o3) >> shift;
    p[4 * step] = (s3 - o3) >> shift;
}

static int clamp(int v)
{
    return v < 0 ? 0 : v > 255 ? 255 : v;
}

static int limit(int v)
{
    return v < -2048 ? -2048 : v > 2047 ? 2047 : v;
}

static void read_block(struct part *c, u8 *out)
{
    const u8 *q = quants[c->quant];
    for (int i = 0; i < 64; i++) {
        block[i] = 0;
    }
    c->last = limit(c->last + number(symbol(&huffs[c->dc]) & 15));
    block[0] = limit(c->last * q[0]);
    for (int i = 1; i < 64; i++) {
        int s = symbol(&huffs[2 + c->ac]);
        if (!(s & 15)) {
            if (s != 0xF0) {
                break;
            }
            i += 15;
            continue;
        }
        i += s >> 4;
        int v = number(s & 15);
        if (i < 64) {
            block[zigzag[i]] = limit(v * q[i]);
        }
    }
    for (int i = 0; i < 8; i++) {
        inverse(block + 8 * i, 1, 128, 8);
    }
    for (int i = 0; i < 8; i++) {
        inverse(block + i, 8, 1 << 16, 17);
    }
    for (int i = 0; i < 64; i++) {
        out[i / 8 * 16 + i % 8] = clamp(block[i] + 128);
    }
}

static void colour(int left, int wide, int high)
{
    int sx = parts[0].h == 2, sy = parts[0].v == 2;
    for (int y = 0; y < high; y++) {
        for (int x = 0; x < wide; x++) {
            int at = (y >> sy) * 16 + (x >> sx);
            int l = parts[0].px[y * 16 + x] * 1024 + 512, cb = parts[1].px[at] - 128, cr = parts[2].px[at] - 128;
            u16 c = RGB(clamp((l + cr * 1436) >> 10), clamp((l - cb * 352 - cr * 731) >> 10), clamp((l + cb * 1815) >> 10));
            rows[y][left + x] = c >> 8 | c << 8;
        }
    }
}

static int read_quants(const u8 *p, const u8 *end)
{
    while (p < end) {
        if (*p > 3 || end - p < 65) {
            return 0;
        }
        for (int i = 0; i < 64; i++) {
            quants[*p][i] = p[1 + i];
        }
        p += 65;
    }
    return 1;
}

static int read_huffs(const u8 *p, const u8 *end)
{
    while (p < end) {
        if (*p & 0xEE || end - p < 17) {
            return 0;
        }
        struct huff *h = &huffs[(*p >> 4) * 2 + (*p & 1)];
        int code = 0, at = 0;
        for (int n = 1; n <= 16; n++) {
            code <<= 1;
            h->first[n] = code;
            h->at[n] = at;
            code += p[n];
            at += p[n];
            h->end[n] = code;
        }
        if (at > 256 || end - p < 17 + at) {
            return 0;
        }
        for (int i = 0; i < at; i++) {
            h->value[i] = p[17 + i];
        }
        p += 17 + at;
    }
    return 1;
}

static int read_frame(const u8 *p, int n, int *w, int *h)
{
    if (n != 15 || p[0] != 8 || p[5] != 3) {
        return 0;
    }
    *h = p[1] << 8 | p[2];
    *w = p[3] << 8 | p[4];
    for (int i = 0; i < 3; i++) {
        struct part *c = &parts[i];
        c->id = p[6 + 3 * i];
        c->h = p[7 + 3 * i] >> 4;
        c->v = p[7 + 3 * i] & 15;
        c->quant = p[8 + 3 * i] & 3;
        if (c->h < 1 || c->v < 1 || c->h > (i ? 1 : 2) || c->v > (i ? 1 : 2)) {
            return 0;
        }
    }
    return *w > 0 && *h > 0 && *w <= SIDE && *h <= SIDE && !((*w | *h) & 1);
}

static int read_scan(const u8 *p, int n)
{
    if (n != 10 || p[0] != 3) {
        return 0;
    }
    for (int i = 0; i < 3; i++) {
        if (p[1 + 2 * i] != parts[i].id || p[2 + 2 * i] & 0xEE) {
            return 0;
        }
        parts[i].dc = p[2 + 2 * i] >> 4;
        parts[i].ac = p[2 + 2 * i] & 1;
        parts[i].last = 0;
    }
    return 1;
}

static void draw(const struct badge_api *b, int w, int h)
{
    int wide = 8 * parts[0].h, high = 8 * parts[0].v;
    b->area(SIDE - w, SIDE - h, 2 * w, 2 * h);
    for (int y = 0; y < h; y += high) {
        for (int x = 0; x < w; x += wide) {
            for (int i = 0; i < 3; i++) {
                for (int k = 0; k < parts[i].h * parts[i].v; k++) {
                    read_block(&parts[i], parts[i].px + k / parts[i].h * 128 + k % parts[i].h * 8);
                }
            }
            colour(x, wide, high);
        }
        for (int r = 0; r < high && y + r < h; r++) {
            for (int x = 0; x < w; x++) {
                line[x] = rows[r][x] | (u32)rows[r][x] << 16;
            }
            b->push((u8 *)line, 4 * w);
            b->push((u8 *)line, 4 * w);
        }
    }
    b->done();
}

ENTRY
{
    const u8 *p = JPEG_AT;
    u32 size = p[0] | p[1] << 8 | p[2] << 16 | (u32)p[3] << 24;
    int w = 0, h = 0;
    if (size < 4 || size > JPEG_MAX || p[4] != 0xFF || p[5] != 0xD8) {
        return 1;
    }
    in_end = p + 4 + size;
    p += 6;
    while (in_end - p >= 4 && p[0] == 0xFF) {
        int kind = p[1], n = (p[2] << 8 | p[3]) - 2;
        p += 4;
        if (n < 0 || n > in_end - p) {
            return 2;
        }
        if (kind == 0xDB && !read_quants(p, p + n)) {
            return 3;
        }
        if (kind == 0xC4 && !read_huffs(p, p + n)) {
            return 4;
        }
        if (kind == 0xDD || (kind == 0xC0 && !read_frame(p, n, &w, &h)) || kind == 0xC1 || kind == 0xC2) {
            return 5;
        }
        if (kind == 0xDA) {
            if (!w || !read_scan(p, n)) {
                return 6;
            }
            in = p + n;
            bit_n = overrun = 0;
            draw(b, w, h);
            return overrun ? 7 : 0;
        }
        p += n;
    }
    return 8;
}
