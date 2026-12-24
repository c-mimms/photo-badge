#include "xmas.h"

/* A fireplace. Touch the fire to stoke it. Top changes the colour of the flames. */
#define FW 108
#define FH 92
#define FX 36
#define FY 62
#define HOT 64

enum { BRICK = 1, BRICK2, MORTAR, WOOD, WOOD2, LOG, LOG2, RED, WHITE, GREEN, GREEN2, STONE, BULB };

static const u8 flame[3][4][3] = {
    {{10, 4, 4}, {190, 30, 6}, {255, 150, 20}, {255, 250, 200}},
    {{4, 4, 14}, {20, 50, 190}, {40, 170, 255}, {230, 250, 255}},
    {{4, 10, 4}, {10, 120, 40}, {90, 230, 60}, {240, 255, 200}},
};

static void flames(int which)
{
    for (int i = 0; i < 3; i++) {
        const u8 *a = flame[which][i], *z = flame[which][i + 1];
        fade(HOT + i * 21, 22, a[0], a[1], a[2], z[0], z[1], z[2]);
    }
}

static void glow(int which, u32 t)
{
    const u8 *f = flame[which][2];
    int k = 60 + isin(t * 23) * 12 / 1024 + isin(t * 61) * 10 / 1024;
    set_pal(BRICK, 84 + f[0] * k / 700, 34 + f[1] * k / 700, 30 + f[2] * k / 700);
    set_pal(BRICK2, 70 + f[0] * k / 800, 28 + f[1] * k / 800, 26 + f[2] * k / 800);
    set_pal(MORTAR, 40 + f[0] * k / 1200, 24 + f[1] * k / 1200, 24 + f[2] * k / 1200);
    set_pal(STONE, 60 + f[0] * k / 500, 50 + f[1] * k / 500, 50 + f[2] * k / 500);
    for (int i = 0; i < 4; i++) {
        int on = (t / 12 + i) % 4 ? 90 : 255;
        set_pal(BULB + i, i == 1 ? 40 : on, i == 0 ? 40 : on, i == 2 ? on : 40);
    }
}

static void stocking(int x, int y, int c)
{
    box(x, y, 14, 6, WHITE);
    box(x + 1, y + 6, 12, 15, c);
    disc(x + 7, y + 22, 6, c);
    disc(x + 14, y + 23, 5, c);
    disc(x + 17, y + 24, 3, WHITE);
}

static void room(void)
{
    set_pal(WOOD, 112, 66, 36);
    set_pal(WOOD2, 150, 94, 52);
    set_pal(LOG, 74, 40, 24);
    set_pal(LOG2, 110, 62, 36);
    set_pal(RED, 200, 30, 40);
    set_pal(WHITE, 240, 240, 245);
    set_pal(GREEN, 26, 110, 54);
    set_pal(GREEN2, 40, 144, 76);
    for (int y = 0; y < S; y++) {
        for (int x = 0; x < S; x++) {
            int row = y / 9, along = x + (row & 1) * 10;
            dot(x, y, y % 9 == 0 || along % 20 == 0 ? MORTAR : (row * 7 + along / 20 * 3) % 5 < 2 ? BRICK2 : BRICK);
        }
    }
    box(FX - 5, FY - 4, FW + 10, FH + 8, STONE);
    box(0, FY + FH, S, S, STONE);
    box(6, 42, 168, 12, WOOD);
    box(6, 42, 168, 3, WOOD2);
}

static void front(void)
{
    for (int i = 0; i < 3; i++) {
        int cy = FY + FH - (i == 2 ? 15 : 6), x0 = i == 2 ? 62 : 50 + i * 38;
        for (int x = 0; x < 46; x++) {
            box(x0 + x, cy - 5 + (x / 9 & 1), 1, 10, (x + i * 3) % 11 < 2 ? LOG2 : LOG);
        }
        disc(x0 + 45, cy, 5, LOG2);
        disc(x0 + 45, cy, 2, LOG);
    }
    for (int x = 8; x < 172; x++) {
        int y = 45 + isin((x - 8) * 512 / 41) * (isin((x - 8) * 512 / 41) > 0 ? 7 : -7) / 1024;
        disc(x, y, 2 + (x * 7 % 3 == 0), x * 5 % 7 < 3 ? GREEN2 : GREEN);
        if (x % 12 == 0) {
            disc(x, y + 1, 2, BULB + x / 12 % 4);
        }
    }
    stocking(44, 54, RED);
    stocking(80, 54, GREEN);
    stocking(116, 54, RED);
}

ENTRY
{
    int which = 0, x, y;
    if (!start(b)) {
        return 1;
    }
    u8 *heat = b->malloc(FW * FH);
    if (!heat) {
        b->free(canvas);
        return 1;
    }
    memset(heat, 0, FW * FH);
    room();
    flames(0);
    u32 next = b->millis();
    while (!b->should_exit()) {
        if (clicks(b) & BTN_TOP) {
            which = (which + 1) % 3;
            flames(which);
        }
        int breath = 54 + isin(frames * 9) * 6 / 1024;
        for (int i = 0; i < FW; i++) {
            int edge = i < FW - 1 - i ? i : FW - 1 - i;
            heat[(FH - 1) * FW + i] = edge < 8 ? 0 : breath + rnd() % 10 - (edge < 20 ? 20 - edge : 0);
        }
        if (b->touch(&x, &y)) {
            x = x / 2 - FX;
            y = y / 2 - FY;
            for (int j = -7; j <= 7; j++) {
                for (int i = -7; i <= 7; i++) {
                    if ((u32)(x + i) < FW && (u32)(y + j) < FH - 1 && i * i + j * j < 50) {
                        heat[(y + j) * FW + x + i] = 63;
                    }
                }
            }
        }
        for (int j = 1; j < FH; j++) {
            u32 r = 0;
            for (int i = 0; i < FW; i++) {
                r = i & 7 ? r >> 4 : rnd();
                int to = i + (int)(r & 3) - 1, h = heat[j * FW + i] - ((r & 12) == 0 ? 2 : (r & 4) != 0);
                if (to >= 0 && to < FW) {
                    heat[(j - 1) * FW + to] = h > 0 ? h : 0;
                }
            }
        }
        for (int j = 0; j < FH; j++) {
            for (int i = 0; i < FW; i++) {
                int h = heat[j * FW + i];
                canvas[(FY + j) * S + FX + i] = HOT + (h > 63 ? 63 : h);
            }
        }
        front();
        glow(which, frames);
        show(b);
        pace(b, &next, 33);
    }
    b->free(heat);
    b->free(canvas);
    return 0;
}
