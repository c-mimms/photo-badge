#include "badge.h"

/* Touch to draw. The bottom buttons change the colour. Both together exit. */
__attribute__((section(".text.entry"))) int entry(const struct badge_api *b)
{
    int color = 0, dirty = 1, x, y, code, arg, ball = 0, step = 3;
    b->fill(0, 0, LCD_W, LCD_H, 0);
    while (!b->should_exit()) {
        while (b->poll_event(&code, &arg)) {
            if (code == EV_CLICK) {
                color = (color + (arg & BTN_UP ? 1 : 5)) % 6;
                dirty = 1;
            }
        }
        u16 c = color == 0 ? RGB(255, 255, 255) : color == 1 ? RGB(255, 60, 60) : color == 2 ? RGB(255, 200, 0)
                : color == 3 ? RGB(60, 220, 90) : color == 4 ? RGB(40, 150, 255) : RGB(220, 80, 255);
        if (dirty) {
            b->fill(160, 300, 40, 24, c);
            dirty = 0;
        }
        if (b->touch(&x, &y)) {
            x = x < 6 ? 6 : x > 352 ? 352 : x;
            y = y < 6 ? 6 : y > 352 ? 352 : y;
            b->fill((x - 6) & ~1, (y - 6) & ~1, 12, 12, c);
        }
        b->fill(100 + ball, 40, 8, 8, 0);
        ball += step;
        if (ball < 0 || ball > 150) {
            step = -step;
            ball += step;
        }
        b->fill(100 + (ball & ~1), 40, 8, 8, c);
        b->sleep_ms(16);
    }
    return 7;
}
