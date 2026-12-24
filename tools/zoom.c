/* Endless zoom into a Mandelbrot spiral. The spiral repeats itself as it shrinks, so the last frame leads into the first.
 * usage: zoom frames turns depth [seam] > out.rgb   (360x360 rgb24). "seam" adds the frame after the last, which must match the first. */
#include <complex.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <dispatch/dispatch.h>
#define N 360
#define AA 3
int main(int argc, char **argv)
{
    int frames = atoi(argv[1]), turns = atoi(argv[2]);
    double depth = atof(argv[3]);
    double complex c0 = -0.77568377 + 0.13646737 * I;
    for (int k = 0; k < 40; k++) {
        double complex z = 0, d = 0, a = 0, da = 0;
        for (int i = 1; i <= 25; i++) {
            d = 2 * z * d + 1;
            z = z * z + c0;
            if (i == 24) { a = z; da = d; }
        }
        c0 -= (z - a) / (d - da);
    }
    double complex mult = 1 - csqrt(1 - 4 * c0);
    double grow = turns * log(cabs(mult)), spin = remainder(turns * carg(mult), 2 * M_PI);
    fprintf(stderr, "centre %.15f %.15f  zoom per loop %.2f  turn %.2f degrees\n", creal(c0), cimag(c0), exp(grow), spin * 180 / M_PI);
    unsigned char *px = malloc(N * N * 3);
    int seam = argc > 4;
    for (int f = 0; f < frames + seam; f++) {
        double t = (double)f / frames;
        double complex scale = depth * cexp(-(grow + I * spin) * t);
        dispatch_apply(N, dispatch_get_global_queue(0, 0), ^(size_t y) {
            for (int x = 0; x < N; x++) {
                double s[3] = {0};
                for (int q = 0; q < AA * AA; q++) {
                    double complex p = ((x + (q % AA + .5) / AA) / (N / 2) - 1) + I * ((y + (q / AA + .5) / AA) / (N / 2) - 1);
                    double complex c = c0 + scale * p;
                    double cr = creal(c), ci = cimag(c), a = 0, b = 0, r = 0;
                    int n = 0;
                    for (; n < 6000 && r < 1e4; n++) {
                        double u = a * a - b * b + cr;
                        b = 2 * a * b + ci;
                        a = u;
                        r = a * a + b * b;
                    }
                    if (n == 6000) continue;
                    double v = n + 1 - log2(log(r) / 2) - turns * t;
                    double w = 2 * M_PI * v / turns;
                    s[0] += .5 + .5 * cos(w);
                    s[1] += .45 + .4 * cos(w - 1.1);
                    s[2] += .55 + .45 * cos(w - 2.3);
                }
                for (int k = 0; k < 3; k++) px[(y * N + x) * 3 + k] = 255 * s[k] / (AA * AA);
            }
        });
        fwrite(px, N * N * 3, 1, stdout);
    }
    return 0;
}
