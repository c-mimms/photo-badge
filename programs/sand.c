#include "fun.h"

/* Touch to pour sand. Top: turn gravity. Up: new colours. Down: empty the screen. */
#define WALL 255
static int o, along, across;

static void gravity(int dir)
{
    o = dir == 1 ? S - 1 : dir == 2 ? S * (S - 1) : 0;
    along = dir == 0 ? S : dir == 1 ? -1 : dir == 2 ? -S : 1;
    across = dir & 1 ? S : 1;
}

static void clear_sand(void)
{
    for (int y = 0; y < S; y++) {
        for (int x = 0; x < S; x++) {
            int dx = 2 * x - S + 1, dy = 2 * y - S + 1;
            canvas[y * S + x] = dx * dx + dy * dy > 176 * 176 ? WALL : 0;
        }
    }
}

static void colours(int base)
{
    int r, g, bl;
    for (int i = 1; i < WALL; i++) {
        hue(base + i * 4, &r, &g, &bl);
        int light = 190 + (i * 37 & 63);
        set_pal(i, r * light / 255, g * light / 255, bl * light / 255);
    }
    set_pal(0, 0, 0, 0);
    set_pal(WALL, 24, 24, 32);
}

static void fall(void)
{
    for (int i = S - 2; i >= 0; i--) {
        int flip = rnd() & 1;
        for (int k = 1; k < S - 1; k++) {
            int j = flip ? k : S - 1 - k;
            u8 *p = canvas + o + i * along + j * across;
            if (*p == 0 || *p == WALL) {
                continue;
            }
            int side = rnd() & 1 ? across : -across;
            u8 *q = p + along;
            if (*q) {
                q = p + along + side;
            }
            if (*q) {
                q = p + along - side;
            }
            if (!*q) {
                *q = *p;
                *p = 0;
            }
        }
    }
}

static void pour(int x, int y, int c, int r)
{
    for (int n = 0; n < r * 5; n++) {
        int px = x + (int)(rnd() % (2 * r + 1)) - r, py = y + (int)(rnd() % (2 * r + 1)) - r;
        if ((u32)px < S && (u32)py < S && !canvas[py * S + px]) {
            canvas[py * S + px] = 1 + (c + (rnd() & 7)) % 254;
        }
    }
}

ENTRY
{
    int x, y, dir = 0, base = 0, tick = 0, touched = 0;
    if (!start(b)) {
        return 1;
    }
    u32 next = b->millis();
    clear_sand();
    colours(0);
    gravity(0);
    while (!b->should_exit()) {
        int m = clicks(b);
        if (m & BTN_TOP) {
            gravity(dir = (dir + 1) & 3);
        }
        if (m & BTN_UP) {
            colours(base = rnd() & 1023);
        }
        if (m & BTN_DOWN) {
            clear_sand();
            touched = 1;
        }
        tick++;
        if (b->touch(&x, &y)) {
            touched = 1;
            pour(x / 2, y / 2, tick / 2, 5);
        } else if (!touched && tick < 900) {
            pour(90 + isin(tick * 5) * 50 / 1024, 20, tick / 2, 2);
        }
        fall();
        fall();
        show(b);
        pace(b, &next, 33);
    }
    b->free(canvas);
    return 0;
}
