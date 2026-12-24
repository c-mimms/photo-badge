#include "xmas.h"

/* Draw with a finger and it repeats twelve times as a snowflake.
 * Left alone, it grows its own. Top starts a new one. */
#define LINES 16

static struct { short r0, s0, r1, s1; } arm[LINES];

/* r runs out along an arm and s across it, both in quarter pixels. */
static void stamp(int r, int s, int thick)
{
    int c = 1 + (isqrt(r / 4 * (r / 4) + s / 4 * (s / 4)) * 2 / 3) % 62;
    for (int k = 0; k < 6; k++) {
        int co = icos(k * 1024 / 6 - 256), si = isin(k * 1024 / 6 - 256);
        for (int m = -1; m <= 1; m += 2) {
            disc(90 + (r * co - s * m * si) / 4096, 90 + (r * si + s * m * co) / 4096, thick, c);
        }
    }
}

static int plan(void)
{
    int n = 0, len = 250 + rnd() % 70;
    arm[n++] = (__typeof__(arm[0])){0, 0, len, 0};
    for (int r = 40 + rnd() % 40; r < len - 10 && n < LINES - 1; r += 28 + rnd() % 40) {
        int reach = 20 + rnd() % (20 + (len - r) / 2 + r / 4);
        if (reach > r / 2) {
            reach = r / 2;
        }
        arm[n++] = (__typeof__(arm[0])){r, 0, r + reach / 2, reach * 7 / 8};
        if (rnd() & 1) {
            arm[n++] = (__typeof__(arm[0])){r + reach / 4, reach * 7 / 16, r + reach / 4 + reach / 3, reach * 7 / 16};
        }
    }
    return n;
}

static void shimmer(u32 t)
{
    set_pal(0, 4, 8, 30);
    for (int i = 1; i < 64; i++) {
        int k = isin(i * 33 - t * 14) + 1024;
        set_pal(i, 90 + k * 165 / 2048, 160 + k * 95 / 2048, 255);
    }
}

ENTRY
{
    int x, y, lx = 0, ly = 0, held = 0, idle = 1000, line = 0, step = 0, rest = 0;
    if (!start(b)) {
        return 1;
    }
    int lines = plan();
    u32 next = b->millis();
    while (!b->should_exit()) {
        int fresh = clicks(b) & BTN_TOP;
        if (b->touch(&x, &y)) {
            if (idle >= 450) {
                memset(canvas, 0, S * S);
            }
            x = (x - 180) * 2;
            y = (y - 180) * 2;
            if (!held) {
                lx = x;
                ly = y;
            }
            int dx = x - lx, dy = y - ly, n = isqrt((dx / 4) * (dx / 4) + (dy / 4) * (dy / 4)) + 1;
            for (int i = 1; i <= n; i++) {
                stamp(-(ly + dy * i / n), lx + dx * i / n, 1);
            }
            lx = x;
            ly = y;
            held = 1;
            idle = 0;
        } else {
            held = 0;
            idle++;
        }
        if (fresh || idle == 450 || rest > 150) {
            memset(canvas, 0, S * S);
            lines = plan();
            line = step = rest = 0;
            idle = fresh ? 1000 : idle;
        }
        if (idle >= 450) {
            if (line == lines) {
                rest++;
            }
            for (int i = 0; i < 3 && line < lines; i++) {
                int dr = arm[line].r1 - arm[line].r0, ds = arm[line].s1 - arm[line].s0;
                int n = (dr > ds ? dr : ds) / 4 + 1;
                stamp(arm[line].r0 + dr * step / n, arm[line].s0 + ds * step / n, line == 0);
                if (++step > n) {
                    step = 0;
                    line++;
                }
            }
        }
        shimmer(frames);
        show(b);
        pace(b, &next, 33);
    }
    b->free(canvas);
    return 0;
}
