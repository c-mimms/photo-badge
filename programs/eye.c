#include "fun.h"

/* An eye that follows your finger. Poke it and it blinks. Up and Down: colour. Top: blink. */
#define IRIS 88
#define SIDE (2 * IRIS)
static u16 *tex;
static u16 lid, lash;
static int curve[LCD_W];

static void paint_iris(int set)
{
    static const u8 mix[6][6] = {{30, 120, 210, 150, 220, 255}, {30, 130, 60, 200, 230, 90}, {120, 60, 20, 230, 160, 60},
                                 {110, 40, 190, 230, 150, 255}, {170, 20, 20, 255, 170, 40}, {40, 90, 100, 170, 200, 200}};
    static const u8 skin[6][3] = {{70, 40, 90}, {30, 70, 50}, {120, 70, 50}, {50, 30, 80}, {60, 20, 25}, {40, 50, 60}};
    const u8 *c = mix[set];
    u8 streak[256];
    int v = 128;
    for (int i = 0; i < 256; i++) {
        v = (v + (rnd() & 255)) / 2;
        streak[i] = v;
    }
    for (int y = 0; y < SIDE; y++) {
        for (int x = 0; x < SIDE; x++) {
            int dx = 2 * (x - IRIS) + 1, dy = 2 * (y - IRIS) + 1;
            int r = isqrt(dx * dx + dy * dy) * 128 / IRIS;
            int a = iatan(dy, dx);
            int f = (streak[a / 4] * (4 - (a & 3)) + streak[(a / 4 + 1) & 255] * (a & 3)) / 4;
            int w = 256 - r + (f - 128) / 2;
            w = w < 0 ? 0 : w > 255 ? 255 : w;
            int dark = r > 215 ? 256 - (r - 215) * 5 : 256;
            dark = dark * (200 + f / 4) / 264;
            dark = dark < 40 ? 40 : dark;
            int q[3];
            for (int k = 0; k < 3; k++) {
                q[k] = (c[k] * (255 - w) + c[k + 3] * w) / 255 * dark / 256;
            }
            tex[y * SIDE + x] = SWAP(RGB(q[0], q[1], q[2]));
        }
    }
    lid = SWAP(RGB(skin[set][0], skin[set][1], skin[set][2]));
    lash = SWAP(RGB(skin[set][0] / 5, skin[set][1] / 5, skin[set][2] / 5));
}

static void draw(const struct badge_api *b, int ex, int ey, int open, int pupil)
{
    static u16 line[LCD_W];
    b->area(0, 0, LCD_W, LCD_H);
    for (int y = 0; y < LCD_H; y++) {
        int dy = y - ey, wy = (y - 180) * (y - 180);
        for (int x = 0; x < LCD_W; x++) {
            int up = 180 - (curve[x] * open >> 10), low = 180 + (curve[x] * open * 13 >> 14);
            if (y < up || y > low) {
                line[x] = lid;
                continue;
            }
            if (y < up + 7 || y > low - 3) {
                line[x] = lash;
                continue;
            }
            int dx = x - ex, d = dx * dx + dy * dy;
            if (d < IRIS * IRIS) {
                int hx = dx + 26, hy = dy + 30, kx = dx - 24, ky = dy - 28;
                if (hx * hx + hy * hy < 210 || kx * kx + ky * ky < 45) {
                    line[x] = 0xFFFF;
                } else {
                    line[x] = d < pupil * pupil ? 0 : tex[(dy + IRIS) * SIDE + dx + IRIS];
                }
                continue;
            }
            int s = 250 - ((x - 180) * (x - 180) + wy) / 300 - (y < up + 26 ? (up + 26 - y) * 3 : 0);
            line[x] = SWAP(RGB(s, s * 15 / 16, s * 15 / 16));
        }
        b->push((u8 *)line, sizeof(line));
    }
    b->done();
    frames++;
}

ENTRY
{
    int x, y, set = 0, ex = 180, ey = 180, gx = 180, gy = 180, wait = 40, blink = 0, to_blink = 90, pupil = 36, was = 0;
    seed = b->millis() | 1;
    tex = b->malloc(SIDE * SIDE * 2);
    if (!tex) {
        return 1;
    }
    for (int i = 0; i < LCD_W; i++) {
        curve[i] = 165 - (i - 180) * (i - 180) * 165 / (180 * 180);
    }
    paint_iris(0);
    u32 next = b->millis();
    while (!b->should_exit()) {
        int m = clicks(b), down = b->touch(&x, &y);
        if (m & (BTN_UP | BTN_DOWN)) {
            paint_iris(set = (set + (m & BTN_UP ? 1 : 5)) % 6);
        }
        if (down) {
            gx = x;
            gy = y;
            wait = 50;
            if (!was && (x - ex) * (x - ex) + (y - ey) * (y - ey) < 60 * 60) {
                to_blink = 0;
            }
        } else if (--wait < 0) {
            wait = 15 + rnd() % 70;
            gx = 100 + rnd() % 160;
            gy = 120 + rnd() % 120;
        }
        was = down;
        int dx = gx - 180, dy = gy - 180, r = isqrt(dx * dx + dy * dy);
        if (r > 80) {
            dx = dx * 80 / r;
            dy = dy * 80 / r;
        }
        ex += (180 + dx - ex) * 2 / 5;
        ey += (180 + dy - ey) * 2 / 5;
        pupil += (down ? 50 : 36) > pupil ? 1 : (down ? 50 : 36) < pupil ? -1 : 0;
        if ((m & BTN_TOP) || --to_blink < 0) {
            blink = 10;
            to_blink = 60 + rnd() % 120;
        }
        int shut = blink > 5 ? 10 - blink : blink;
        blink -= blink > 0;
        draw(b, ex, ey, 1024 - shut * 200, pupil);
        pace(b, &next, 33);
    }
    b->free(tex);
    return 0;
}
