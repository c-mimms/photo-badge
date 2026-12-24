/* Draws looping Christmas animations as raw 360x360 RGB frames.
 * cc -O2 tools/xmas.c -o /tmp/xmas && /tmp/xmas bauble|candy|sleigh|wreath FRAMES > out.rgb */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define N 360
#define TAU 6.283185307179586
typedef struct { double r, g, b; } col;

static col mix(col a, col b, double t)
{
    t = t < 0 ? 0 : t > 1 ? 1 : t;
    return (col){a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t};
}
static col scale(col a, double k) { return (col){a.r * k, a.g * k, a.b * k}; }
static col add(col a, double k) { return (col){a.r + k, a.g + k, a.b + k}; }
static double edge(double d) { return d < -1 ? 1 : d > 1 ? 0 : (1 - d) / 2; }
static double wrap(double a) { return a - TAU * floor(a / TAU + .5); }
static double noise(int i) { double v = sin(i * 127.1 + 11.7) * 43758.5453; return v - floor(v); }

static const col RED = {214, 24, 38}, WHITE = {250, 250, 252}, GREEN = {20, 110, 52}, GOLD = {255, 200, 70};
static const col SKY0 = {5, 8, 32}, SKY1 = {40, 54, 112};
static const col LAMP[4] = {{255, 60, 60}, {255, 205, 80}, {80, 160, 255}, {120, 255, 130}};

/* Snow that falls a whole number of screens per loop, so the loop has no seam. */
static col snow(col c, double x, double y, double t, int count, double size)
{
    for (int i = 0; i < count; i++) {
        int laps = 1 + i % 2;
        double fy = fmod(noise(i) * 400 + t * laps * 400, 400) - 20;
        double fx = noise(i + 500) * 380 - 10 + 9 * sin(TAU * (t + noise(i + 900)));
        double r = size * (.6 + .8 * noise(i + 300));
        double dx = x - fx, dy = y - fy;
        if (dx * dx + dy * dy < (r + 1) * (r + 1)) {
            c = mix(c, WHITE, .9 * edge(sqrt(dx * dx + dy * dy) - r));
        }
    }
    return c;
}

static col bauble(double x, double y, double t)
{
    double glow = exp(-(pow(x - 180, 2) + pow(y - 190, 2)) / 26000);
    col c = mix((col){8, 26, 20}, (col){36, 84, 56}, glow);
    for (int i = 0; i < 9; i++) {
        double bx = 180 + 160 * cos(i * 2.4) * sqrt(noise(i) * .6 + .5), by = 180 + 160 * sin(i * 2.4) * sqrt(noise(i) * .6 + .5);
        double d = hypot(x - bx, y - by), k = .28 + .22 * sin(TAU * (t + i / 9.));
        c = mix(c, LAMP[i % 4], k * edge((d - 17) / 5));
    }
    double R = 118, dx = (x - 180) / R, dy = (y - 200) / R, d2 = dx * dx + dy * dy;
    double ring = fabs(hypot(x - 180, y - 58) - 11);
    c = mix(c, GOLD, edge(ring - 2.5));
    if (fabs(x - 180) < 1.6 && y < 48) c = (col){200, 200, 190};
    if (fabs(x - 180) < 21 && y > 68 && y < 92) c = scale(GOLD, .55 + .45 * pow(cos((x - 172) / 21 * 1.4), 2) - .12 * (fmod(x + 400, 7) < 2));
    if (d2 < 1.02) {
        double z = sqrt(fmax(0, 1 - d2)), lon = atan2(dx, z) + t * TAU / 4, lat = asin(fmax(-1, fmin(1, dy)));
        col p = RED;
        double zig = .13 * asin(sin(lon * 12)) / 1.5708;
        p = mix(p, WHITE, edge((fabs(lat - zig) - .055) * 60));
        p = mix(p, GOLD, edge((fabs(fabs(lat) - .33) - .035) * 60));
        double cell = wrap(lon * 8) / 8, a = atan2(fabs(lat) - .62, cell * cos(lat)), r = hypot(cell * cos(lat), fabs(lat) - .62);
        p = mix(p, WHITE, edge((r - .075 - .055 * cos(a * 6)) * 60));
        double light = .32 + .78 * fmax(0, -.45 * dx - .55 * dy + .7 * z);
        double s1 = exp(-(pow(dx + .38, 2) + pow(dy + .42, 2)) * 34), s2 = exp(-(pow(dx - .5, 2) + pow(dy - .52, 2)) * 60);
        p = add(scale(p, light), 220 * s1 + 60 * s2);
        c = mix(c, p, edge((sqrt(d2) - 1) * R));
    }
    return c;
}

static col candy(double x, double y, double t)
{
    double dx = x - 180, dy = y - 180, r = hypot(dx, dy), a = atan2(dy, dx) + r * .012 * (1 + .25 * sin(TAU * t)) - t * TAU / 6;
    double s = wrap(a * 6) / 6;
    col c = mix(WHITE, RED, edge((fabs(s) - TAU / 24) * (r + 1)));
    double thin = fabs(fabs(s) - TAU / 24 - .1);
    c = mix(c, GREEN, edge((thin - .022) * (r + 1)));
    double dome = 1 - .42 * pow(r / 180, 4);
    double shine = exp(-(pow(dx + 62, 2) + pow(dy + 74, 2)) / 1500);
    return add(scale(c, dome), 70 * shine);
}

/* Santa's sleigh as a dark shape. Coordinates are relative to its middle. */
static double seg(double x, double y, double ax, double ay, double bx, double by)
{
    double vx = bx - ax, vy = by - ay, k = ((x - ax) * vx + (y - ay) * vy) / (vx * vx + vy * vy);
    k = k < 0 ? 0 : k > 1 ? 1 : k;
    return hypot(x - ax - vx * k, y - ay - vy * k);
}
static double deer(double x, double y, double p)
{
    double d = fmin(seg(x, y, -11, 0, 10, -1) - 5.5, seg(x, y, 10, -2, 17, -14) - 3.2);
    d = fmin(d, seg(x, y, 17, -15, 25, -12) - 2.8);
    d = fmin(d, fmin(seg(x, y, 16, -17, 11, -28), seg(x, y, 13, -23, 18, -29)) - 1.1);
    d = fmin(d, fmin(seg(x, y, 18, -17, 21, -28), seg(x, y, 20, -23, 26, -27)) - 1.1);
    for (int i = 0; i < 4; i++) {
        double sw = 9 * sin(TAU * p + (i & 1) * 2.2 + (i > 1) * 1.2), hx = i > 1 ? 9 : -10;
        d = fmin(d, fmin(seg(x, y, hx, 2, hx + sw * .5, 11) - 1.9, seg(x, y, hx + sw * .5, 11, hx + sw * 1.2 - 3, 19) - 1.3));
    }
    return fmin(d, seg(x, y, -15, -2, -19, -6) - 1.8);
}
static double sled(double x, double y)
{
    double d = seg(x, y, -16, 4, 14, 4) - 7;
    d = fmin(d, seg(x, y, -20, -10, -17, 2) - 3.5);
    d = fmin(d, seg(x, y, 17, 2, 22, -8) - 2);
    d = fmin(d, fmin(seg(x, y, -24, 18, 24, 18), seg(x, y, 24, 18, 30, 11)) - 1.3);
    d = fmin(d, fmin(seg(x, y, -12, 10, -12, 18), seg(x, y, 12, 10, 12, 18)) - 1.2);
    d = fmin(d, hypot(x + 14, y + 11) - 10);
    d = fmin(d, hypot(x - 3, y + 7) - 7.5);
    d = fmin(d, hypot(x - 4, y + 19) - 5);
    d = fmin(d, seg(x, y, 4, -23, -4, -27) - 2.4);
    return fmin(d, seg(x, y, 7, -8, 17, -6) - 2);
}
static double ridge(double x, double t, int layer)
{
    double p = TAU * (x / 720 + t * (layer + 1) / 2);
    return layer ? 296 + 12 * sin(2 * p) + 6 * sin(6 * p + 1) : 270 + 16 * sin(2 * p + 2) + 7 * sin(4 * p);
}
static col sleigh(double x, double y, double t)
{
    col c = mix(SKY0, SKY1, y / 330);
    for (int i = 0; i < 60; i++) {
        double d = hypot(x - noise(i + 40) * 360, y - noise(i + 140) * 250);
        if (d < 3) c = mix(c, WHITE, (.45 + .4 * sin(TAU * (t * (1 + i % 3) + noise(i)))) * edge(d - .8));
    }
    double m = hypot(x - 180, y - 142);
    c = mix(c, (col){150, 160, 210}, .5 * exp(-fmax(0, m - 96) / 22));
    col moon = {255, 244, 210};
    static const double crater[5][3] = {{150, 108, 17}, {214, 122, 11}, {196, 184, 20}, {138, 172, 10}, {232, 160, 8}};
    for (int i = 0; i < 5; i++) moon = mix(moon, (col){232, 216, 176}, edge(hypot(x - crater[i][0], y - crater[i][1]) - crater[i][2]));
    c = mix(c, moon, edge(m - 96));
    double sx = x - 176, sy = y - 142 - 7 * sin(TAU * t), d = 1e9;
    d = fmin(d, sled(sx + 72, sy - 2));
    for (int i = 0; i < 3; i++) {
        double up = 2.5 * sin(TAU * (t + .2 + i * .15));
        d = fmin(d, deer(sx - i * 48 + 8, sy + 2 + up, t * 4 + i * .3));
    }
    d = fmin(d, seg(sx, sy, -50, -4, 90, -6) - .8);
    c = mix(c, (col){22, 16, 34}, edge(d));
    double nose = hypot(sx - 114, sy + 13 + 2.5 * sin(TAU * (t + .5)));
    c = mix(c, (col){255, 40, 40}, fmin(1, edge(nose - 2.5) + .6 * exp(-nose * nose / 60)));
    for (int l = 0; l < 2; l++) {
        double h = ridge(x, t, l);
        col hill = l ? (col){205, 220, 250} : (col){112, 130, 190};
        for (int k = 0; k < 8; k++) {
            int same = l ? k : k % 4;
            double at = fmod(k * 90 + noise(same + 60 * l) * 45 - t * 360 * (l + 1) + 1440, 720) - 60, base = ridge(at, t, l) + 4, H = (l ? 44 : 28) * (.8 + .5 * noise(same + 9));
            double v = (base - y) / H;
            if (v > 0 && v < 1) {
                double w = H * .34 * (1 - v) * (.75 + .5 * (1 - fmod(v * 3, 1)));
                c = mix(c, l ? (col){18, 60, 52} : (col){40, 62, 100}, edge(fabs(x - at) - w));
            }
        }
        c = mix(c, hill, edge(h - y));
    }
    return snow(c, x, y, t, 45, 2);
}

static double leaf[N][N], leafz[N][N];
static void grow(void)
{
    for (int i = 0; i < 1500; i++) {
        double a = i * 2.39996, r = 122 + (noise(i) - .5) * 66, tilt = a + 1.1 + (noise(i + 7000) - .5) * 2.6;
        double cx = 180 + r * cos(a), cy = 180 + r * sin(a), len = 10 + 8 * noise(i + 3000), shade = .5 + .75 * noise(i + 5000);
        for (int y = fmax(0, cy - 22); y < fmin(N, cy + 22); y++)
            for (int x = fmax(0, cx - 22); x < fmin(N, cx + 22); x++) {
                double u = (x - cx) * cos(tilt) + (y - cy) * sin(tilt), v = -(x - cx) * sin(tilt) + (y - cy) * cos(tilt);
                double w = 4.2 * (1 - pow(u / len, 2));
                if (fabs(u) < len && fabs(v) < w) { leaf[y][x] = shade * (fabs(v) < .7 ? 1.35 : v < 0 ? 1.05 : .8); leafz[y][x] = 1; }
            }
    }
}
static double lobe(double x, double y, double s)
{
    x *= s;
    double u = x / 50, w = 21 * sqrt(fmax(0, u)) * (1.15 - .35 * u);
    return x < 0 || x > 52 ? 9 : fabs(y + 4 - x * .14) - w;
}
static col wreath(double x, double y, double t)
{
    col c = mix((col){112, 22, 30}, (col){58, 8, 16}, hypot(x - 180, y - 180) / 190);
    if (fmod(x, 45) < 2) c = scale(c, .7);
    int ix = x, iy = y;
    double sx = x - 5, sy = y - 8, r = hypot(sx - 180, sy - 180);
    c = scale(c, 1 - .5 * edge((fabs(r - 122) - 40) / 6));
    if (leafz[iy][ix]) c = scale((col){30, 128, 60}, leaf[iy][ix]);
    for (int i = 0; i < 8; i++) {
        double a = i * TAU / 8 + .2, br = 122 + (i & 1 ? 16 : -14);
        for (int k = 0; k < 3; k++) {
            double bx = 180 + br * cos(a) + 7 * cos(k * TAU / 3), by = 180 + br * sin(a) + 7 * sin(k * TAU / 3), d = hypot(x - bx, y - by);
            col berry = add(scale(RED, 1.05 - d * .05), 150 * exp(-(pow(x - bx + 2, 2) + pow(y - by + 2, 2)) / 3));
            c = mix(c, berry, edge(d - 6.5));
        }
    }
    for (int i = 0; i < 24; i++) {
        double a = i * TAU / 24 + .08, lr = 122 + 25 * sin(i * 2.1), d = hypot(x - 180 - lr * cos(a), y - 180 - lr * sin(a));
        double on = .5 + .5 * sin(TAU * (t * 2 + i / 4.));
        c = mix(c, LAMP[i % 4], .55 * on * exp(-d * d / 110));
        c = mix(c, mix(scale(LAMP[i % 4], .45), WHITE, on * .75), edge(d - 3.6));
    }
    double bx = x - 180, by = y - 292;
    double tail = fmin(fabs(bx + 6 + by * .45) , fabs(bx - 6 - by * .45)) - 9 - by * .04;
    if (by > 0 && by < 52 - 7 * cos(bx * .3)) c = mix(c, scale(RED, .8), edge(tail));
    for (int s = -1; s <= 1; s += 2) {
        double d = lobe(bx, by, s), in = lobe(bx * 1.55 - s * 8, by * 1.55 - 1, s);
        c = mix(c, add(RED, 20 * cos(by * .22)), edge(d));
        c = mix(c, scale(RED, .55), edge(in));
    }
    c = mix(c, add(RED, 24 - hypot(bx + 4, by + 4) * 3), edge(hypot(bx, by * 1.1) - 12));
    return c;
}

int main(int argc, char **argv)
{
    static unsigned char out[N * N * 3];
    static const struct { const char *name; col (*draw)(double, double, double); } all[] = {{"bauble", bauble}, {"candy", candy}, {"sleigh", sleigh}, {"wreath", wreath}};
    if (argc < 3) return 1;
    grow();
    for (int k = 0; k < 4; k++) {
        if (strcmp(argv[1], all[k].name)) continue;
        int n = atoi(argv[2]);
        for (int f = 0; f < n; f++) {
            for (int i = 0; i < N * N; i++) {
                double x = i % N, y = i / N;
                col c = {0, 0, 0};
                if (hypot(x - 179.5, y - 179.5) < 183) c = all[k].draw(x, y, (double)f / n);
                double v[3] = {c.r, c.g, c.b};
                for (int j = 0; j < 3; j++) out[i * 3 + j] = v[j] < 0 ? 0 : v[j] > 255 ? 255 : v[j];
            }
            fwrite(out, 1, sizeof(out), stdout);
        }
        return 0;
    }
    return 1;
}
