/* Runs a sketch on the Mac with a pretend badge: time jumps forward, a finger taps, drags and types. */
#include "Arduino.h"
#include "badge_api.h"
#include <stdio.h>
#include <stdlib.h>

static uint32_t now = 1000;
static uint8_t screen[360][360][2];
static int areaX, areaY, areaW, position;
static const char *typed, *folder;
static int snapshots;
static const uint32_t END = 31000;

static void area(int x, int y, int w, int h)
{
    if ((x | y | w | h) & 1 || x < 0 || y < 0 || x + w > 360 || y + h > 360) abort();
    areaX = x; areaY = y; areaW = w; position = 0;
}
static void push(const uint8_t *p, uint32_t n)
{
    for (uint32_t i = 0; i < n; i += 2, position++) {
        uint8_t *to = screen[areaY + position / areaW][areaX + position % areaW];
        to[0] = p[i]; to[1] = p[i + 1];
    }
}
static void done()
{
    now += position / 5200;
}
static int touch(int *x, int *y)
{
    uint32_t turn = now / 900, part = now % 900;
    if (part > 350 || getenv("NO_TAPS")) return 0;
    *x = 40 + turn * 7919 % 280 + (turn & 1 ? part / 10 : 0);
    *y = 40 + turn * 104729 % 280;
    return 1;
}
static void snapshot()
{
    char name[300];
    snprintf(name, sizeof name, "%s/%d.ppm", folder, ++snapshots);
    FILE *f = fopen(name, "wb");
    fprintf(f, "P6 360 360 255\n");
    for (auto &row : screen) for (auto &p : row) {
        int c = p[0] << 8 | p[1], x = (&p - row), y = (&row - screen);
        bool seen = (x - 180) * (x - 180) + (y - 180) * (y - 180) < 32400;
        uint8_t rgb[3] = {uint8_t(c >> 11 << 3), uint8_t((c >> 5 & 63) << 2), uint8_t((c & 31) << 3)};
        if (!seen) rgb[0] = rgb[1] = rgb[2] = 90;
        fwrite(rgb, 1, 3, f);
    }
    fclose(f);
}
static int serialWrite(const uint8_t *p, int n) { fwrite(p, 1, n, stdout); return n; }
static struct badge_api api;
const struct badge_api *badge = &api;

void badge_poll()
{
    Serial.flush();
    now++;
    if (now > 1500u + snapshots * 5000u) snapshot();
    if (now > END) exit(0);
}
void badge_poll_sometimes()
{
    static int calls;
    if (++calls % 20 == 0) badge_poll();
}
void yield() { badge_poll(); }
unsigned long millis() { badge_poll_sometimes(); return now; }
unsigned long micros() { return now * 1000; }
void delay(unsigned long ms) { uint32_t end = now + ms; Screen.show(); do badge_poll(); while (now < end); }
void delayMicroseconds(unsigned int) {}
void pinMode(uint8_t, uint8_t) {}
int digitalRead(uint8_t pin) { return pin == BUTTON_TOP && now > 25000 && now < 25100; }
void digitalWrite(uint8_t, uint8_t) {}
char *dtostrf(double v, signed char w, unsigned char p, char *out) { sprintf(out, "%*.*f", w, p, v); return out; }

int main(int, char **args)
{
    folder = args[1];
    typed = args[2];
    api.area = area; api.push = push; api.done = done; api.touch = touch;
    api.millis = [] { return now; };
    api.brightness = [](uint8_t) {};
    api.serial_write = serialWrite;
    api.serial_available = [] { return now > 8000 ? (int)strlen(typed) : 0; };
    api.serial_read = [] { return now > 8000 && *typed ? *typed++ : -1; };
    Screen.begin();
    setup();
    for (;;) { Screen.show(); badge_poll(); loop(); }
}
