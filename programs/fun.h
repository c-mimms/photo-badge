#ifndef FUN_H
#define FUN_H
#include "badge.h"

/* A 180x180 canvas of palette colours, shown at twice the size, plus whole-number maths. */
#define S 180
#define SWAP(c) ((u16)(((c) >> 8) | ((c) << 8)))

volatile u32 frames;
static u32 pal[256];
static u8 *canvas;
static u32 seed = 1;

#ifndef __APPLE__
void *memset(void *d, int c, __SIZE_TYPE__ n)
{
    for (volatile u8 *p = d; n--;) {
        *p++ = c;
    }
    return d;
}
#else
#include <string.h>
#endif

static u32 rnd(void)
{
    seed ^= seed << 13;
    seed ^= seed >> 17;
    seed ^= seed << 5;
    return seed;
}

static void set_pal(int i, int r, int g, int b)
{
    u16 c = SWAP(RGB(r, g, b));
    pal[i] = c | (u32)c << 16;
}

/* A full turn is 1024 steps. The result is -1024 to 1024. */
static int isin(int a)
{
    int x = a & 511;
    int p = x * (512 - x) / 64;
    p = p * (794 + p * 230 / 1024) / 1024;
    return a & 512 ? -p : p;
}

static int icos(int a)
{
    return isin(a + 256);
}

static int iatan(int y, int x)
{
    int ax = x < 0 ? -x : x, ay = y < 0 ? -y : y;
    if (!ax && !ay) {
        return 0;
    }
    int r = ax > ay ? ay * 1024 / ax : ax * 1024 / ay;
    int a = r * (128 + 44 * (1024 - r) / 1024) / 1024;
    a = ax > ay ? a : 256 - a;
    a = x < 0 ? 512 - a : a;
    return (y < 0 ? -a : a) & 1023;
}

static int isqrt(int n)
{
    int r = 0;
    for (int b = 1 << 14; b; b >>= 1) {
        if ((r + b) * (r + b) <= n) {
            r += b;
        }
    }
    return r;
}

static void dot(int x, int y, int c)
{
    if ((u32)x < S && (u32)y < S) {
        canvas[y * S + x] = c;
    }
}

static void disc(int cx, int cy, int r, int c)
{
    for (int y = -r; y <= r; y++) {
        for (int x = -r; x <= r; x++) {
            if (x * x + y * y <= r * r + r / 2) {
                dot(cx + x, cy + y, c);
            }
        }
    }
}

/* Draws a number centred on (90, cy) with blocks k pixels wide. */
static const u16 digit[10] = {0x7B6F, 0x2C97, 0x73E7, 0x73CF, 0x5BC9, 0x79CF, 0x79EF, 0x7249, 0x7BEF, 0x7BCF};

static void number(int n, int cy, int k, int c)
{
    int len = 1, x;
    for (int v = n; v > 9; v /= 10) {
        len++;
    }
    x = 90 + (len * 4 - 1) * k / 2 - 3 * k;
    do {
        for (int i = 0; i < 15 * k * k; i++) {
            int px = i % (3 * k), py = i / (3 * k);
            if (digit[n % 10] >> (14 - (py / k * 3 + px / k)) & 1) {
                dot(x + px, cy - 5 * k / 2 + py, c);
            }
        }
        n /= 10;
        x -= 4 * k;
    } while (n);
}

static int start(const struct badge_api *b)
{
    seed = b->millis() | 1;
    canvas = b->malloc(S * S);
    if (canvas) {
        memset(canvas, 0, S * S);
    }
    return canvas != 0;
}

static void show(const struct badge_api *b)
{
    static u32 line[S];
    b->area(0, 0, LCD_W, LCD_H);
    for (int y = 0; y < S; y++) {
        const u8 *p = canvas + y * S;
        for (int x = 0; x < S; x++) {
            line[x] = pal[p[x]];
        }
        b->push((u8 *)line, sizeof(line));
        b->push((u8 *)line, sizeof(line));
    }
    b->done();
    frames++;
}

/* Waits for the next frame. Always gives the rest of the badge at least 10 ms. */
static void pace(const struct badge_api *b, u32 *next, int ms)
{
    int left = (int)(*next - b->millis());
    if (left < 10) {
        left = 10;
    }
    b->sleep_ms(left);
    *next = b->millis() + ms;
}

/* The buttons clicked since the last call. */
static int clicks(const struct badge_api *b)
{
    int code, arg, m = 0;
    while (b->poll_event(&code, &arg)) {
        if (code == EV_CLICK) {
            m |= arg;
        }
    }
    return m;
}

static void hue(int h, int *r, int *g, int *b)
{
    *r = 128 + isin(h) * 127 / 1024;
    *g = 128 + isin(h + 341) * 127 / 1024;
    *b = 128 + isin(h + 682) * 127 / 1024;
}

#ifdef __APPLE__
#define ENTRY int entry(const struct badge_api *b)
#else
#define ENTRY __attribute__((section(".text.entry"))) int entry(const struct badge_api *b)
#endif
#endif
