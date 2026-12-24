#include "fun.h"

/* Keep the ball inside the ring. Move the bat with a finger on the ring, or hold Up or Down. */
#define RIM 84
#define HALF 62
#define TRAIL 12

static void colours(void)
{
    set_pal(0, 0, 0, 0);
    set_pal(1, 255, 255, 255);
    set_pal(2, 80, 220, 255);
    set_pal(3, 40, 40, 70);
    set_pal(4, 60, 60, 110);
    set_pal(5, 255, 200, 60);
    for (int i = 0; i < TRAIL; i++) {
        set_pal(16 + i, 20 + i * 18, 10 + i * 6, 60 + i * 8);
    }
}

static int apart(int a, int b)
{
    return ((a - b + 512) & 1023) - 512;
}

ENTRY
{
    int x, y, best = 0;
    if (!start(b)) {
        return 1;
    }
    colours();
    u32 next = b->millis();
    int bat = 256;
    while (!b->should_exit()) {
        int bx = 0, by = 0, dir = 256, speed = 480, score = 0, flash = 0, alive = 1, n = 0;
        int tx[TRAIL] = {0}, ty[TRAIL] = {0};
        while (alive && !b->should_exit()) {
            clicks(b);
            u32 held = b->buttons();
            int want = b->touch(&x, &y) ? apart(iatan(y - 180, x - 180), bat) : held & BTN_UP ? 20 : held & BTN_DOWN ? -20 : 0;
            bat = (bat + (want > 44 ? 44 : want < -44 ? -44 : want)) & 1023;
            for (int part = 0; part < 2 && alive; part++) {
                bx += icos(dir) * speed / 2048;
                by += isin(dir) * speed / 2048;
                int r = isqrt((bx >> 4) * (bx >> 4) + (by >> 4) * (by >> 4)) / 16;
                int a = iatan(by, bx), off = apart(a, bat);
                int out = apart(dir, a);
                if (r >= RIM - 4 && r < RIM + 3 && out > -256 && out < 256 && off > -HALF - 6 && off < HALF + 6) {
                    dir = (a + 512 + off * 2 + (int)(rnd() % 61) - 30) & 1023;
                    score++;
                    speed += speed < 900 ? 14 : 0;
                    flash = 6;
                } else if (r > RIM + 8) {
                    alive = 0;
                }
            }
            tx[n % TRAIL] = 90 + (bx >> 8);
            ty[n % TRAIL] = 90 + (by >> 8);
            n++;
            memset(canvas, 0, S * S);
            for (int a = 0; a < 1024; a += 16) {
                dot(90 + icos(a) * (RIM + 3) / 1024, 90 + isin(a) * (RIM + 3) / 1024, 4);
            }
            number(score, 90, 8, 3);
            for (int i = 0; i < TRAIL; i++) {
                int k = (n + i) % TRAIL;
                if (n >= TRAIL) {
                    disc(tx[k], ty[k], 1 + i / 5, 16 + i);
                }
            }
            for (int a = -HALF; a <= HALF; a++) {
                for (int r = RIM; r < RIM + 5; r++) {
                    dot(90 + icos(bat + a) * r / 1024, 90 + isin(bat + a) * r / 1024, flash ? 5 : 2);
                }
            }
            flash -= flash > 0;
            disc(90 + (bx >> 8), 90 + (by >> 8), 4, 1);
            show(b);
            pace(b, &next, 25);
        }
        best = score > best ? score : best;
        memset(canvas, 0, S * S);
        number(score, 80, 10, score == best && score ? 5 : 1);
        show(b);
        b->text(144, 236, 2, RGB(120, 120, 160), 0, "BEST");
        char s[12];
        int len = 0, k = 1;
        while (best / k > 9) {
            k *= 10;
        }
        for (; k; k /= 10) {
            s[len++] = '0' + best / k % 10;
        }
        s[len] = 0;
        b->text(200, 236, 2, RGB(255, 200, 60), 0, s);
        b->text(108, 280, 2, RGB(80, 220, 255), 0, "TAP TO PLAY");
        b->sleep_ms(600);
        clicks(b);
        while (!b->should_exit() && !b->touch(&x, &y) && !clicks(b)) {
            b->sleep_ms(20);
        }
    }
    b->free(canvas);
    return 0;
}
