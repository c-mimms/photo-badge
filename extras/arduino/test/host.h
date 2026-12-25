/* Two functions that the badge's C library has and the Mac's does not. */
#pragma once
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static inline char *utoa(unsigned value, char *out, int base)
{
    char digits[33];
    int n = 0;
    do digits[n++] = "0123456789abcdefghijklmnopqrstuvwxyz"[value % base]; while (value /= base);
    for (int i = 0; i < n; i++) out[i] = digits[n - 1 - i];
    out[n] = 0;
    return out;
}

static inline char *itoa(int value, char *out, int base)
{
    if (value >= 0 || base != 10) return utoa(value, out, base);
    *out = '-';
    utoa(-(unsigned)value, out + 1, base);
    return out;
}
