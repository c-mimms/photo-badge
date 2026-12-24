#include "fun.h"

/* Moving colour waves. Touch to pull their centre around. Up and Down: colours. Top: wave size. */
static signed char wave[256];

static void colours(int set)
{
    static const u16 shift[6][3] = {{0, 341, 682}, {0, 120, 240}, {512, 300, 100}, {0, 512, 256}, {700, 100, 0}, {0, 60, 500}};
    for (int i = 0; i < 256; i++) {
        int v[3];
        for (int k = 0; k < 3; k++) {
            int s = 1024 + isin(i * 4 + shift[set][k]);
            v[k] = s * s / 16449;
        }
        set_pal(i, v[0], v[1], v[2]);
    }
}

ENTRY
{
    int x, y, set = 0, size = 2, t = 0, cx = 90 << 4, cy = 90 << 4;
    if (!start(b)) {
        return 1;
    }
    u32 next = b->millis();
    for (int i = 0; i < 256; i++) {
        wave[i] = isin(i * 4) * 63 / 1024;
    }
    colours(0);
    while (!b->should_exit()) {
        int m = clicks(b);
        if (m & (BTN_UP | BTN_DOWN)) {
            colours(set = (set + (m & BTN_UP ? 1 : 5)) % 6);
        }
        if (m & BTN_TOP) {
            size = size % 4 + 1;
        }
        int tx = 90 + isin(t * 3) * 60 / 1024, ty = 90 + isin(t * 4 + 100) * 60 / 1024;
        if (b->touch(&x, &y)) {
            tx = x / 2;
            ty = y / 2;
        }
        cx += ((tx << 4) - cx) / 6;
        cy += ((ty << 4) - cy) / 6;
        t++;
        int px = cx >> 4, py = cy >> 4;
        for (int j = 0; j < S; j++) {
            u8 *p = canvas + j * S;
            int row = wave[(j * size + t * 2) & 255] + t * 2, dy = (j - py) * (j - py);
            for (int i = 0; i < S; i++) {
                int d = (i - px) * (i - px) + dy;
                p[i] = row + wave[(i * size - t * 3) & 255] + wave[((i + j) * size / 2 + t) & 255] + wave[(d * size / 64 - t * 4) & 255];
            }
        }
        show(b);
        pace(b, &next, 33);
    }
    b->free(canvas);
    return 0;
}
