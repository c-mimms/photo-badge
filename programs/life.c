#include "fun.h"

/* Conway's Game of Life. Touch to add cells. Top: start again. Up: colours. Down: speed. */
#define N 90
static u8 grid[2][N + 2][N + 2];

static void colours(int base)
{
    int r, g, bl;
    set_pal(0, 0, 0, 0);
    for (int i = 1; i < 64; i++) {
        hue(base + i * 9, &r, &g, &bl);
        set_pal(i, i < 3 ? 255 : r, i < 3 ? 255 : g, i < 3 ? 255 : bl);
    }
    for (int i = 64; i < 80; i++) {
        set_pal(i, (79 - i) * 3, (79 - i) * 2, (79 - i) * 6);
    }
}

static int alive(int c)
{
    return c > 0 && c < 64;
}

static int step(int from)
{
    u8 (*a)[N + 2] = grid[from], (*z)[N + 2] = grid[!from];
    int changed = 0;
    for (int i = 0; i < N + 2; i++) {
        a[0][i] = a[N][i];
        a[N + 1][i] = a[1][i];
    }
    for (int i = 0; i < N + 2; i++) {
        a[i][0] = a[i][N];
        a[i][N + 1] = a[i][1];
    }
    for (int y = 1; y <= N; y++) {
        for (int x = 1; x <= N; x++) {
            int n = alive(a[y - 1][x - 1]) + alive(a[y - 1][x]) + alive(a[y - 1][x + 1]) + alive(a[y][x - 1])
                    + alive(a[y][x + 1]) + alive(a[y + 1][x - 1]) + alive(a[y + 1][x]) + alive(a[y + 1][x + 1]);
            int c = a[y][x], was = alive(c), now = n == 3 || (n == 2 && was);
            changed += was != now;
            z[y][x] = now ? (was ? (c < 63 ? c + 1 : 63) : 1) : was ? 64 : c >= 64 && c < 79 ? c + 1 : 0;
        }
    }
    return changed;
}

static void sprinkle(int g)
{
    for (int y = 1; y <= N; y++) {
        for (int x = 1; x <= N; x++) {
            grid[g][y][x] = rnd() % 4 == 0;
        }
    }
}

ENTRY
{
    int x, y, g = 0, quiet = 0, speed = 1, tick = 0;
    if (!start(b)) {
        return 1;
    }
    u32 next = b->millis();
    colours(0);
    sprinkle(0);
    while (!b->should_exit()) {
        int m = clicks(b);
        if (m & BTN_UP) {
            colours(rnd() & 1023);
        }
        if (m & BTN_DOWN) {
            speed = speed == 4 ? 1 : speed * 2;
        }
        if ((m & BTN_TOP) || quiet > 150) {
            sprinkle(g);
            quiet = 0;
        }
        if (b->touch(&x, &y)) {
            for (int i = 0; i < 6; i++) {
                int px = x / 4 + (int)(rnd() % 7) - 3, py = y / 4 + (int)(rnd() % 7) - 3;
                if ((u32)px < N && (u32)py < N) {
                    grid[g][py + 1][px + 1] = 1;
                }
            }
            quiet = 0;
        }
        if (++tick % speed == 0) {
            quiet = step(g) < 60 ? quiet + 1 : 0;
            g = !g;
        }
        for (int cy = 0; cy < N; cy++) {
            u8 *p = canvas + cy * 2 * S;
            for (int cx = 0; cx < N; cx++) {
                p[0] = p[1] = p[S] = p[S + 1] = grid[g][cy + 1][cx + 1];
                p += 2;
            }
        }
        show(b);
        pace(b, &next, 50);
    }
    b->free(canvas);
    return 0;
}
