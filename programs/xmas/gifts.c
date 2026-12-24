#include "xmas.h"

/* Santa flies over the town. Tap, or press any button, to drop a present down a chimney. Three misses end it. */
#define HOUSES 4
#define GIFTS 6
#define FLOOR 146

enum { WHITE = 1, RED, SKIN, BROWN, GOLD, TAN, LIT, BRICK, SNOW, SHADE, STAR, MOON, DIM, WALLS };

static const char *const sleigh[] = {
    ".....CC.............",
    "....CCCC............",
    "...BCCCC............",
    "....BBBB............",
    "GG..DDDD............",
    "GGG.BBBB............",
    "GGGGCBBCC.......F...",
    ".CCCCCCCCC....CCF...",
    ".CCCCCCCCCCCCCCC....",
    "..CCCCCCCCCCCCC.....",
    "...F...F...F.....F..",
    "FFFFFFFFFFFFFFFFF...",
};
static const char *const deer[] = {
    "..........E.E.",
    "..........EEE.",
    "...........GG.",
    "..........GGGC",
    ".........GGG..",
    "G.GGGGGGGGG...",
    ".GGGGGGGGGG...",
    "..GGGGGGGG....",
    "..GG....GG....",
    ".G..G..G..G...",
};

static struct { int x, w, h, c, done; } house[HOUSES];
static struct { int x, y, v, on; } gift[GIFTS];

static void colours(void)
{
    set_pal(WHITE, 255, 255, 255);
    set_pal(RED, 220, 36, 44);
    set_pal(SKIN, 250, 200, 165);
    set_pal(BROWN, 130, 86, 50);
    set_pal(GOLD, 255, 204, 70);
    set_pal(TAN, 176, 120, 72);
    set_pal(LIT, 255, 214, 110);
    set_pal(BRICK, 160, 66, 50);
    set_pal(SNOW, 228, 238, 255);
    set_pal(SHADE, 170, 190, 235);
    set_pal(STAR, 160, 175, 230);
    set_pal(MOON, 255, 246, 214);
    set_pal(DIM, 70, 80, 140);
    set_pal(WALLS, 96, 60, 90);
    set_pal(WALLS + 1, 60, 84, 110);
    set_pal(WALLS + 2, 110, 74, 54);
    set_pal(WALLS + 3, 70, 96, 80);
}

static void new_house(int i, int x)
{
    house[i].x = x;
    house[i].w = 30 + rnd() % 14;
    house[i].h = 18 + rnd() % 14;
    house[i].c = WALLS + rnd() % 4;
    house[i].done = 0;
}

static void draw_house(int i, int x)
{
    int w = house[i].w, top = FLOOR - house[i].h;
    box(x + w - 13, top - 18, 10, 14, BRICK);
    box(x + w - 14, top - 20, 12, 3, house[i].done ? GOLD : SNOW);
    peak(x + w / 2, top - 12, 13, w + 8, SNOW);
    box(x, top, w, house[i].h + 3, house[i].c);
    for (int k = 5; k < w - 8; k += 11) {
        box(x + k, top + 5, 6, 7, house[i].done ? GOLD : LIT);
    }
}

static void draw_gift(int x, int y)
{
    box(x - 3, y - 3, 7, 7, RED);
    box(x, y - 3, 1, 7, GOLD);
    box(x - 3, y, 7, 1, GOLD);
    dot(x - 1, y - 4, GOLD);
    dot(x + 1, y - 4, GOLD);
}

ENTRY
{
    u8 *back;
    int best = 0, x, y;
    if (!start(b)) {
        return 1;
    }
    back = b->malloc(S * S);
    if (!back) {
        b->free(canvas);
        return 1;
    }
    colours();
    night();
    for (int i = 0; i < 50; i++) {
        dot(rnd() % S, rnd() % 100, STAR);
    }
    disc(90, 44, 22, MOON);
    box(0, FLOOR, S, S - FLOOR, SNOW);
    box(0, FLOOR + 14, S, S, SHADE);
    copy(back, canvas, S * S);
    u32 next = b->millis();
    while (!b->should_exit()) {
        int score = 0, misses = 0, held = 1, speed = 300, wait = 0;
        for (int i = 0; i < HOUSES; i++) {
            new_house(i, (120 + i * 68) << 8);
        }
        memset(gift, 0, sizeof(gift));
        while (misses < 3 && !b->should_exit()) {
            int down = b->touch(&x, &y);
            int drop = !!clicks(b) | (down && !held);
            held = down;
            int sy = 50 + isin(frames * 10) * 5 / 1024;
            wait -= wait > 0;
            for (int i = 0; i < GIFTS && drop && !wait; i++) {
                if (!gift[i].on) {
                    gift[i].x = 58;
                    gift[i].y = (sy + 10) << 8;
                    gift[i].v = 100;
                    gift[i].on = 1;
                    wait = 6;
                }
            }
            copy(canvas, back, S * S);
            number(score, 82, 4, DIM);
            for (int i = 0; i < 3 - misses; i++) {
                draw_gift(78 + i * 12, 164);
            }
            int far = 0;
            for (int i = 0; i < HOUSES; i++) {
                house[i].x -= speed;
                far = house[i].x > far ? house[i].x : far;
            }
            for (int i = 0; i < HOUSES; i++) {
                if (house[i].x < -(50 << 8)) {
                    new_house(i, far + ((58 + rnd() % 26) << 8));
                    far = house[i].x;
                }
            }
            for (int g = 0; g < GIFTS; g++) {
                if (!gift[g].on) {
                    continue;
                }
                gift[g].v += 40;
                gift[g].y += gift[g].v;
                int gx = gift[g].x, gy = gift[g].y >> 8;
                for (int i = 0; i < HOUSES && gift[g].on; i++) {
                    int hx = house[i].x >> 8, w = house[i].w, top = FLOOR - house[i].h;
                    int off = gx - (hx + w - 8);
                    if (off >= -8 && off <= 8 && gy >= top - 20) {
                        gift[g].on = 0;
                        score++;
                        house[i].done = 1;
                        speed += speed < 760 ? 12 : 0;
                    } else if (gx >= hx - 3 && gx <= hx + w + 3 && gy >= top - 6) {
                        gift[g].on = 0;
                        misses++;
                    }
                }
                if (gift[g].on && gy >= FLOOR) {
                    gift[g].on = 0;
                    misses++;
                }
                if (gift[g].on) {
                    draw_gift(gx, gy);
                }
            }
            for (int i = 0; i < HOUSES; i++) {
                draw_house(i, house[i].x >> 8);
            }
            box(66, sy + 7, 30, 1, BROWN);
            sprite(sleigh, 12, 48, sy);
            sprite(deer, 10, 76, sy + (frames / 4 & 1));
            sprite(deer, 10, 94, sy + 1 - (frames / 4 & 1));
            show(b);
            pace(b, &next, 33);
        }
        best = score > best ? score : best;
        copy(canvas, back, S * S);
        number(score, 90, 9, score == best && score ? GOLD : WHITE);
        show(b);
        b->text(120, 300, 2, RGB(180, 20, 40), RGB(225, 235, 255), "TAP TO FLY");
        b->sleep_ms(600);
        clicks(b);
        while (!b->should_exit() && !b->touch(&x, &y) && !clicks(b)) {
            b->sleep_ms(20);
        }
    }
    b->free(back);
    b->free(canvas);
    return 0;
}
