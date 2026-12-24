#include "xmas.h"

/* Tap the tree to hang a bauble, the sky to add a star, the floor to leave a present.
 * Top changes the lights. Up takes the last thing away. */
#define THINGS 60
#define BULB 100
#define WIRES 5

enum { SNOW = 1, SHADE, GREEN, DARK, EDGE, TRUNK, GOLD, PALE, SHINE, PAINTS = 12 };

static const u8 paint[6][3] = {{230, 40, 50}, {250, 190, 50}, {60, 140, 250}, {240, 90, 190}, {150, 80, 240}, {235, 240, 250}};
static struct { u8 x, y, kind, colour; } thing[THINGS];

static int tree_half(int y)
{
    static const u8 top[4] = {36, 58, 84, 112}, end[4] = {72, 100, 128, 152}, wide[4] = {24, 36, 47, 56};
    int half = -1;
    for (int i = 0; i < 4; i++) {
        if (y >= top[i] && y < end[i]) {
            int h = wide[i] * (y - top[i] + 2) / (end[i] - top[i]);
            half = h > half ? h : half;
        }
    }
    return half;
}

static void star(int cx, int cy, int r, int c)
{
    for (int i = 0; i < 10; i++) {
        int len = i & 1 ? r / 2 : r, a = i * 1024 / 10 - 256;
        for (int k = 0; k <= len * 2; k++) {
            int w = (len * 2 - k) / 5;
            disc(cx + icos(a) * k / 2048, cy + isin(a) * k / 2048, w / 2, c);
        }
    }
}

static void scene(void)
{
    set_pal(SNOW, 225, 235, 255);
    set_pal(SHADE, 175, 195, 235);
    set_pal(GREEN, 20, 112, 58);
    set_pal(DARK, 12, 82, 44);
    set_pal(EDGE, 40, 144, 78);
    set_pal(TRUNK, 96, 60, 36);
    set_pal(GOLD, 255, 206, 70);
    set_pal(PALE, 255, 244, 190);
    set_pal(SHINE, 255, 255, 255);
    for (int i = 0; i < 6; i++) {
        const u8 *p = paint[i];
        set_pal(PAINTS + i * 2, p[0], p[1], p[2]);
        set_pal(PAINTS + i * 2 + 1, p[0] / 2, p[1] / 2, p[2] / 2);
    }
    night();
    for (int x = 0; x < S; x++) {
        int g = 150 + isin(x * 4 + 200) * 3 / 1024;
        box(x, g, 1, S - g, SNOW);
        box(x, g + 14, 1, S - g, SHADE);
    }
    box(84, 148, 13, 14, TRUNK);
    for (int y = 30; y < 153; y++) {
        int half = tree_half(y), below = tree_half(y + 3);
        for (int x = -half; x <= half; x++) {
            int c = (x * 7 + y * 5 + (rnd() & 15)) % 23 < 7 ? DARK : GREEN;
            dot(90 + x, y, below < half - 8 ? DARK : x < -half + 3 ? EDGE : c);
        }
    }
    int n = 0;
    for (int i = 0; i < WIRES; i++) {
        int y0 = 60 + i * 20, half = tree_half(y0) - 4;
        for (int x = -half; x <= half; x += 9, n++) {
            int y = y0 + 6 - x * x * 6 / (half * half + 1) + x / 12;
            disc(90 + x, y, 2, BULB + n % 8);
        }
    }
}

static void lights(int mode, u32 t)
{
    for (int i = 0; i < 8; i++) {
        const u8 *p = paint[i % 5];
        int k = mode == 0 ? 60 + (isin(t * 12 + i * 128) + 1024) * 195 / 2048
              : mode == 1 ? ((t / 5 + i) % 4 ? 50 : 255)
              : mode == 2 ? ((t / 14 + i) & 1 ? 255 : 40) : 255;
        if (mode == 3) {
            set_pal(BULB + i, 255, 225, 150);
        } else {
            set_pal(BULB + i, (p[0] + 20) * k / 275, (p[1] + 20) * k / 275, (p[2] + 20) * k / 275);
        }
    }
    int g = 200 + isin(t * 10) * 55 / 1024;
    set_pal(GOLD, 255, g, 70);
}

static void draw(int i)
{
    int x = thing[i].x, y = thing[i].y, c = PAINTS + thing[i].colour * 2;
    if (thing[i].kind == 0) {
        disc(x, y, 5, c + 1);
        disc(x - 1, y - 1, 4, c);
        box(x - 2, y - 3, 2, 2, SHINE);
        box(x - 1, y - 7, 3, 2, GOLD);
    } else if (thing[i].kind == 1) {
        star(x, y, 4, PALE);
    } else {
        int bow = PAINTS + (thing[i].colour + 1) % 6 * 2;
        box(x - 8, y - 6, 17, 13, c);
        box(x + 5, y - 6, 4, 13, c + 1);
        box(x - 1, y - 6, 3, 13, bow);
        box(x - 8, y - 1, 17, 3, bow);
        disc(x - 3, y - 8, 2, bow);
        disc(x + 3, y - 8, 2, bow);
    }
}

ENTRY
{
    u8 *back;
    int n = 0, mode = 0, held = 0, colour = 0, x, y;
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
    u32 next = b->millis();
    while (!b->should_exit()) {
        int hit = clicks(b);
        mode = (mode + !!(hit & BTN_TOP)) & 3;
        n -= hit & BTN_UP && n;
        int down = b->touch(&x, &y);
        if (down && !held) {
            if (n == THINGS) {
                for (int i = 1; i < n; i++) {
                    thing[i - 1] = thing[i];
                }
                n--;
            }
            x /= 2;
            y /= 2;
            int half = tree_half(y);
            thing[n].x = x;
            thing[n].y = y;
            thing[n].kind = x >= 90 - half && x <= 90 + half ? 0 : y < 146 ? 1 : 2;
            thing[n].colour = colour++ % 6;
            n++;
        }
        held = down;
        copy(canvas, back, S * S);
        for (int i = 0; i < n; i++) {
            draw(i);
        }
        star(90, 32, 12, GOLD);
        star(90, 32, 6, PALE);
        lights(mode, frames);
        show(b);
        pace(b, &next, 33);
    }
    b->free(back);
    b->free(canvas);
    return 0;
}
