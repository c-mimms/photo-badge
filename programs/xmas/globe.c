#include "xmas.h"

/* A snow globe. Swirl the snow with a finger. The top button shakes it. */
#define FLAKES 320

enum { WHITE = 1, SNOW, SHADE, GREEN, DARK, WALL, ROOF, LIT, DOOR, MOON, STAR, TRUNK };

static short px[FLAKES], py[FLAKES], vx[FLAKES], vy[FLAKES];
static u8 resting[FLAKES], ground[S], pile[S];

static void fir(int cx, int base, int k)
{
    box(cx - k / 8, base - k / 6, k / 4 + 1, k / 6 + 2, TRUNK);
    for (int i = 0; i < 3; i++) {
        int y = base - k / 6 - k * (3 + i * 2) / 8 + k / 8, w = k * (10 - i * 2) / 12;
        peak(cx, y, k * 3 / 8, w, i & 1 ? DARK : GREEN);
        peak(cx, y, k / 8, w / 3, SNOW);
    }
}

static void scene(void)
{
    set_pal(WHITE, 255, 255, 255);
    set_pal(SNOW, 225, 235, 255);
    set_pal(SHADE, 170, 190, 235);
    set_pal(GREEN, 24, 110, 60);
    set_pal(DARK, 16, 84, 50);
    set_pal(WALL, 130, 62, 44);
    set_pal(ROOF, 90, 40, 36);
    set_pal(LIT, 255, 206, 90);
    set_pal(DOOR, 70, 30, 24);
    set_pal(MOON, 255, 246, 214);
    set_pal(STAR, 150, 165, 220);
    set_pal(TRUNK, 80, 50, 34);
    night();
    for (int i = 0; i < 40; i++) {
        dot(rnd() % S, rnd() % 90, STAR);
    }
    disc(126, 40, 12, MOON);
    for (int x = 0; x < S; x++) {
        ground[x] = 134 + isin(x * 3 + 380) * 5 / 1024 + isin(x * 9) / 1024;
        box(x, ground[x], 1, S - ground[x], SNOW);
        for (int y = ground[x] + 10 + isin(x * 6) * 4 / 1024; y < S; y++) {
            dot(x, y, SHADE);
        }
    }
    fir(38, 138, 44);
    fir(142, 140, 54);
    fir(60, 142, 28);
    box(78, 112, 40, 28, WALL);
    box(106, 90, 7, 18, ROOF);
    box(105, 88, 9, 3, SNOW);
    peak(98, 94, 20, 54, ROOF);
    for (int i = 0; i < 27; i++) {
        box(98 - i, 94 + i * 20 / 27, 2, 3, SNOW);
        box(97 + i, 94 + i * 20 / 27, 2, 3, SNOW);
    }
    box(83, 119, 9, 9, LIT);
    box(104, 119, 9, 9, LIT);
    box(87, 119, 1, 9, DOOR);
    box(83, 123, 9, 1, DOOR);
    box(108, 119, 1, 9, DOOR);
    box(104, 123, 9, 1, DOOR);
    box(94, 123, 8, 17, DOOR);
}

static void shake(int power)
{
    for (int i = 0; i < FLAKES; i++) {
        vx[i] += (int)(rnd() % (power * 2)) - power;
        vy[i] -= rnd() % (power * 2);
        resting[i] = 0;
    }
    memset(pile, 0, sizeof(pile));
}

ENTRY
{
    u8 *back;
    int lx = 0, ly = 0, held = 0, x, y;
    if (!start(b)) {
        return 1;
    }
    back = b->malloc(S * S);
    if (!back) {
        b->free(canvas);
        return 1;
    }
    scene();
    copy(back, canvas, S * S);
    for (int i = 0; i < FLAKES; i++) {
        px[i] = rnd() % (S * 64);
        py[i] = rnd() % (130 * 64);
    }
    u32 next = b->millis();
    while (!b->should_exit()) {
        if (clicks(b) & BTN_TOP) {
            shake(260);
        }
        int down = b->touch(&x, &y), mx = 0, my = 0;
        x /= 2;
        y /= 2;
        if (down && held) {
            mx = (x - lx) * 20;
            my = (y - ly) * 20;
        }
        lx = x;
        ly = y;
        held = down;
        copy(canvas, back, S * S);
        for (int c = 0; c < S; c++) {
            box(c, ground[c] - pile[c], 1, pile[c], WHITE);
        }
        for (int i = 0; i < FLAKES; i++) {
            int cx = px[i] >> 6, cy = py[i] >> 6;
            if (down && (mx || my) && (cx - x) * (cx - x) + (cy - y) * (cy - y) < 900) {
                if (resting[i] && pile[cx]) {
                    pile[cx]--;
                }
                resting[i] = 0;
                vx[i] += (mx - vx[i]) / 3;
                vy[i] += (my - vy[i]) / 3;
            }
            if (resting[i]) {
                if (rnd() % 500 == 0) {
                    if (pile[cx]) {
                        pile[cx]--;
                    }
                    resting[i] = 0;
                    px[i] = rnd() % (S * 64);
                    py[i] = vx[i] = vy[i] = 0;
                }
                continue;
            }
            vx[i] += (isin(frames * 5 + i * 97) * 14 / 1024 - vx[i]) / 12;
            vy[i] += (22 + i % 24 - vy[i]) / 12;
            int nx = px[i] + vx[i], ny = py[i] + vy[i];
            if (nx < 0 || nx >= S * 64) {
                nx = px[i];
                vx[i] = -vx[i];
            }
            if (ny < 0) {
                ny = 0;
                vy[i] = 0;
            }
            cx = nx >> 6;
            if ((ny >> 6) >= ground[cx] - pile[cx]) {
                for (int k = 0; k < 12; k++) {
                    int to = cx > 0 && pile[cx - 1] < pile[cx] ? cx - 1 : cx < S - 1 && pile[cx + 1] < pile[cx] ? cx + 1 : cx;
                    if (to == cx) {
                        break;
                    }
                    cx = to;
                }
                nx = cx << 6;
                ny = (ground[cx] - pile[cx]) << 6;
                pile[cx] += pile[cx] < 6;
                resting[i] = 1;
            }
            px[i] = nx;
            py[i] = ny;
            cy = ny >> 6;
            dot(cx, cy, WHITE);
            if (i % 3 == 0) {
                dot(cx + 1, cy, WHITE);
                dot(cx, cy + 1, SNOW);
            }
        }
        show(b);
        pace(b, &next, 33);
    }
    b->free(back);
    b->free(canvas);
    return 0;
}
