#include "../firmware/src/badge_codec.c"
#include <string.h>
#include <stdlib.h>

/* rgb is 8-bit RGB, w and h multiples of 4; writes w*h/2 bytes. */
void encode_blocks(const unsigned char *rgb, int w, int h, unsigned char *out)
{
    for (int by = 0; by < h; by += 4) for (int bx = 0; bx < w; bx += 4, out += 8) {
        float p[16][3], mean[3] = {0}, cov[6] = {0}, v[3] = {1, 1, 1};
        for (int i = 0; i < 16; i++) for (int k = 0; k < 3; k++) {
            p[i][k] = rgb[((by + i / 4) * w + bx + i % 4) * 3 + k];
            mean[k] += p[i][k] / 16;
        }
        for (int i = 0; i < 16; i++) {
            float r = p[i][0] - mean[0], g = p[i][1] - mean[1], b = p[i][2] - mean[2];
            cov[0] += r * r; cov[1] += r * g; cov[2] += r * b;
            cov[3] += g * g; cov[4] += g * b; cov[5] += b * b;
        }
        v[0] = cov[0] >= cov[3] && cov[0] >= cov[5] ? cov[0] : cov[3] >= cov[5] ? cov[1] : cov[2];
        v[1] = cov[0] >= cov[3] && cov[0] >= cov[5] ? cov[1] : cov[3] >= cov[5] ? cov[3] : cov[4];
        v[2] = cov[0] >= cov[3] && cov[0] >= cov[5] ? cov[2] : cov[3] >= cov[5] ? cov[4] : cov[5];
        for (int it = 0; it < 6; it++) {
            float a = cov[0] * v[0] + cov[1] * v[1] + cov[2] * v[2];
            float b = cov[1] * v[0] + cov[3] * v[1] + cov[4] * v[2];
            float c = cov[2] * v[0] + cov[4] * v[1] + cov[5] * v[2];
            float m = __builtin_fmaxf(__builtin_fabsf(a), __builtin_fmaxf(__builtin_fabsf(b), __builtin_fabsf(c)));
            if (m < 1e-6f) break;
            v[0] = a / m; v[1] = b / m; v[2] = c / m;
        }
        float vv = v[0] * v[0] + v[1] * v[1] + v[2] * v[2], lo = 0, hi = 0;
        for (int i = 0; vv > 0 && i < 16; i++) {
            float t = ((p[i][0] - mean[0]) * v[0] + (p[i][1] - mean[1]) * v[1] + (p[i][2] - mean[2]) * v[2]) / vv;
            if (t < lo) lo = t;
            if (t > hi) hi = t;
        }
        float inset = (hi - lo) / 16;
        lo += inset; hi -= inset;
        unsigned c[4];
        for (int e = 0; e < 2; e++) {
            int q[3];
            for (int k = 0; k < 3; k++) {
                float top = k == 1 ? 63 : 31, x = mean[k] + v[k] * (e ? hi : lo);
                q[k] = (int)((x < 0 ? 0 : x > 255 ? 255 : x) * top / 255 + 0.5f);
            }
            c[e] = q[0] << 11 | q[1] << 5 | q[2];
        }
        c[2] = mix(c[0], c[1]); c[3] = mix(c[1], c[0]);
        out[0] = c[0]; out[1] = c[0] >> 8; out[2] = c[1]; out[3] = c[1] >> 8;
        memset(out + 4, 0, 4);
        for (int i = 0; i < 16; i++) {
            int best = 0; float bd = 1e9;
            for (int j = 0; j < 4; j++) {
                float r = (c[j] >> 11) * 255.f / 31 - p[i][0], g = (c[j] >> 5 & 63) * 255.f / 63 - p[i][1], b = (c[j] & 31) * 255.f / 31 - p[i][2];
                float d = r * r + g * g + b * b;
                if (d < bd - 0.01f) { bd = d; best = j; }
            }
            out[4 + i / 4] |= best << (i % 4 * 2);
        }
    }
}

/* Marks the 4 by 4 blocks that differ from what was drawn, and copies those into drawn.
   A changed block is redrawn whole, but its neighbours in the same rectangle may be redrawn too, which is harmless. */
void changed_blocks(const unsigned char *rgb, unsigned char *drawn, int w, int h, int tolerance, unsigned char *out)
{
    for (int by = 0; by < h; by += 4) for (int bx = 0; bx < w; bx += 4) {
        int most = 0;
        for (int y = by; y < by + 4; y++) for (int i = (y * w + bx) * 3; i < (y * w + bx + 4) * 3; i++) {
            int d = abs(rgb[i] - drawn[i]);
            if (d > most) most = d;
        }
        *out++ = most > tolerance;
        if (most > tolerance) for (int y = by; y < by + 4; y++) memcpy(drawn + (y * w + bx) * 3, rgb + (y * w + bx) * 3, 12);
    }
}

static unsigned char *put_len(unsigned char *o, int n)
{
    for (n -= 15; n >= 255; n -= 255) *o++ = 255;
    *o++ = n;
    return o;
}

/* out needs n + n/255 + 16 bytes. Returns the packed size. */
int lz4_encode(const unsigned char *in, int n, unsigned char *out)
{
    static __thread int head[65536], prev[65536];
    unsigned char *o = out;
    int lit = 0, i = 0;
    memset(head, -1, sizeof(head));
    while (i < n) {
        int best = 0, from = 0;
        if (i + 12 < n) {
            unsigned w; memcpy(&w, in + i, 4);
            unsigned h = w * 2654435761u >> 16;
            int tries = 64;
            for (int j = head[h]; j >= 0 && tries--; j = prev[j]) {
                int k = 0;
                while (i + k < n - 5 && in[j + k] == in[i + k]) k++;
                if (k > best) { best = k; from = j; }
            }
        }
        int step = best >= 4 ? best : 1;
        for (int k = 0; k < step; k++) if (i + k + 4 <= n) {
            unsigned w; memcpy(&w, in + i + k, 4);
            unsigned h = w * 2654435761u >> 16;
            prev[i + k] = head[h]; head[h] = i + k;
        }
        if (best >= 4) {
            int l = i - lit, m = best - 4;
            *o++ = (l < 15 ? l : 15) << 4 | (m < 15 ? m : 15);
            if (l >= 15) o = put_len(o, l);
            memcpy(o, in + lit, l); o += l;
            *o++ = i - from; *o++ = (i - from) >> 8;
            if (m >= 15) o = put_len(o, m);
            lit = i + best;
        }
        i += step;
    }
    int l = n - lit;
    *o++ = (l < 15 ? l : 15) << 4;
    if (l >= 15) o = put_len(o, l);
    memcpy(o, in + lit, l);
    return o + l - out;
}

#ifdef CODEC_TEST
#include <stdio.h>
int main(void)
{
    long bad = 0, rounds = 300000;
    for (long r = 0; r < rounds; r++) {
        int n = 1 + rand() % 3000, span = 1 + rand() % 255, cap = 1 + rand() % 8192;
        unsigned char *in = malloc(n), *z = malloc(n + n / 255 + 16);
        for (int i = 0; i < n; i++) in[i] = i > 40 && rand() % 4 ? in[i - 1 - rand() % 40] : rand() % span;
        int k = lz4_encode(in, n, z);
        unsigned char *exact = malloc(k), *out = malloc(n);
        memcpy(exact, z, k);
        if (lz4_decode(exact, k, out, n) != n || memcmp(in, out, n)) { puts("ROUND TRIP FAILED"); return 1; }
        for (int e = 1 + rand() % 4; e--;) exact[rand() % k] = rand();
        unsigned char *small = malloc(cap);
        int d = lz4_decode(exact, k, small, cap);
        if (d < -1 || d > cap) { puts("SIZE OUT OF RANGE"); return 1; }
        bad += d < 0;
        for (int i = 0; i < n; i++) in[i] = rand();
        d = lz4_decode(in, n, small, cap);
        if (d < -1 || d > cap) { puts("SIZE OUT OF RANGE"); return 1; }
        free(in); free(z); free(exact); free(out); free(small);
    }
    printf("%ld rounds ok, %ld damaged inputs rejected\n", rounds, bad);
}
#endif
