#ifndef XMAS_H
#define XMAS_H
#include "fun.h"

static void copy(u8 *to, const u8 *from, int n)
{
    volatile u32 *d = (volatile u32 *)to;
    const u32 *s = (const u32 *)from;
    for (n /= 4; n--;) {
        *d++ = *s++;
    }
}

static void box(int x, int y, int w, int h, int c)
{
    for (int j = 0; j < h; j++) {
        for (int i = 0; i < w; i++) {
            dot(x + i, y + j, c);
        }
    }
}

/* A triangle with its point at (cx, y), h rows tall and w pixels wide at the bottom. */
static void peak(int cx, int y, int h, int w, int c)
{
    for (int j = 0; j < h; j++) {
        int half = w * (j + 1) / (2 * h);
        box(cx - half, y + j, half * 2 + 1, 1, c);
    }
}

/* Each letter is a palette index counted from 'A'. A dot is see-through. */
static void sprite(const char *const *rows, int n, int x, int y)
{
    for (int j = 0; j < n; j++) {
        for (int i = 0; rows[j][i]; i++) {
            if (rows[j][i] != '.') {
                dot(x + i, y + j, rows[j][i] - 'A');
            }
        }
    }
}

static void fade(int at, int n, int r0, int g0, int b0, int r1, int g1, int b1)
{
    for (int i = 0; i < n; i++) {
        set_pal(at + i, r0 + (r1 - r0) * i / (n - 1), g0 + (g1 - g0) * i / (n - 1), b0 + (b1 - b0) * i / (n - 1));
    }
}

#define SKY 32
static void night(void)
{
    fade(SKY, 32, 6, 8, 34, 48, 60, 120);
    for (int y = 0; y < S; y++) {
        box(0, y, S, 1, SKY + y * 31 / (S - 1));
    }
}
#endif
