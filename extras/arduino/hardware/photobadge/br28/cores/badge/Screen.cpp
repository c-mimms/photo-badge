#include "Arduino.h"
#include "badge_api.h"
#include "font.h"

BadgeScreen Screen;

bool BadgeScreen::begin()
{
    canvas = (uint8_t *)malloc(WIDTH * HEIGHT);
    if (canvas) {
        fillScreen(COLOR_BLACK);
        show();
    }
    return canvas;
}

static int distance(uint16_t a, uint16_t b)
{
    int r = (a >> 11) - (b >> 11), g = (a >> 5 & 63) - (b >> 5 & 63), l = (a & 31) - (b & 31);
    return 4 * r * r + g * g + 4 * l * l;
}

uint8_t BadgeScreen::indexOf(uint16_t color)
{
    if (color == lastColor && colors) {
        return lastIndex;
    }
    int best = 0, nearest = 0x7FFFFFFF;
    for (int i = 0; i < colors && nearest; i++) {
        int d = palette[i] == color ? 0 : colors == 256 ? distance(palette[i], color) : 0x7FFFFFFE;
        if (d < nearest) {
            nearest = d;
            best = i;
        }
    }
    if (nearest && colors < 256) {
        best = colors++;
        palette[best] = color;
    }
    lastColor = color;
    lastIndex = best;
    return best;
}

void BadgeScreen::changed(int x0, int y0, int x1, int y1)
{
    if (left == right) {
        left = x0;
        top = y0;
        right = x1;
        bottom = y1;
        return;
    }
    left = min(left, x0);
    top = min(top, y0);
    right = max(right, x1);
    bottom = max(bottom, y1);
}

void BadgeScreen::fillScreen(uint16_t color)
{
    colors = 0;
    memset(canvas, indexOf(color), WIDTH * HEIGHT);
    changed(0, 0, WIDTH, HEIGHT);
}

void BadgeScreen::fillRect(int x, int y, int w, int h, uint16_t color)
{
    int x1 = min(x + w, WIDTH), y1 = min(y + h, HEIGHT);
    x = max(x, 0);
    y = max(y, 0);
    if (x >= x1 || y >= y1) {
        return;
    }
    uint8_t c = indexOf(color);
    for (int row = y; row < y1; row++) {
        memset(canvas + row * WIDTH + x, c, x1 - x);
    }
    changed(x, y, x1, y1);
}

void BadgeScreen::drawPixel(int x, int y, uint16_t color)
{
    if ((unsigned)x < WIDTH && (unsigned)y < HEIGHT) {
        canvas[y * WIDTH + x] = indexOf(color);
        changed(x, y, x + 1, y + 1);
    }
}

uint16_t BadgeScreen::getPixel(int x, int y) const
{
    return (unsigned)x < WIDTH && (unsigned)y < HEIGHT ? palette[canvas[y * WIDTH + x]] : 0;
}

void BadgeScreen::drawLine(int x0, int y0, int x1, int y1, uint16_t color)
{
    int dx = abs(x1 - x0), dy = -abs(y1 - y0), sx = x0 < x1 ? 1 : -1, sy = y0 < y1 ? 1 : -1, error = dx + dy;
    for (;;) {
        drawPixel(x0, y0, color);
        if (x0 == x1 && y0 == y1) {
            return;
        }
        int twice = 2 * error;
        if (twice >= dy) {
            error += dy;
            x0 += sx;
        }
        if (twice <= dx) {
            error += dx;
            y0 += sy;
        }
    }
}

void BadgeScreen::drawRect(int x, int y, int w, int h, uint16_t color)
{
    fillRect(x, y, w, 1, color);
    fillRect(x, y + h - 1, w, 1, color);
    fillRect(x, y, 1, h, color);
    fillRect(x + w - 1, y, 1, h, color);
}

/* Draws the box with rounded corners. A circle is a box that is all corner. */
void BadgeScreen::corners(int x, int y, int w, int h, int r, uint16_t color, bool filled)
{
    int right = x + w - 1 - r, low = y + h - 1 - r, across = r;
    x += r;
    y += r;
    for (int down = 0; down <= r; down++) {
        int before = across;
        while (across > 0 && across * across + down * down > r * r + r) {
            across--;
        }
        if (filled) {
            fillRect(x - across, y - down, right - x + 2 * across + 1, 1, color);
            fillRect(x - across, low + down, right - x + 2 * across + 1, 1, color);
        } else {
            int n = max(before - across, 1);
            int inner = down == r ? 0 : across;
            n = down == r ? before + 1 : n;
            fillRect(x - inner - n + 1, y - down, n, 1, color);
            fillRect(right + inner, y - down, n, 1, color);
            fillRect(x - inner - n + 1, low + down, n, 1, color);
            fillRect(right + inner, low + down, n, 1, color);
        }
    }
    if (filled) {
        fillRect(x - r, y + 1, right - x + 2 * r + 1, low - y - 1, color);
    } else {
        fillRect(x, y - r, right - x + 1, 1, color);
        fillRect(x, low + r, right - x + 1, 1, color);
        fillRect(x - r, y, 1, low - y + 1, color);
        fillRect(right + r, y, 1, low - y + 1, color);
    }
}

void BadgeScreen::drawRoundRect(int x, int y, int w, int h, int r, uint16_t color)
{
    corners(x, y, w, h, min(r, (min(w, h) - 1) / 2), color, false);
}

void BadgeScreen::fillRoundRect(int x, int y, int w, int h, int r, uint16_t color)
{
    corners(x, y, w, h, min(r, (min(w, h) - 1) / 2), color, true);
}

void BadgeScreen::drawCircle(int x, int y, int r, uint16_t color)
{
    if (r >= 0) {
        corners(x - r, y - r, 2 * r + 1, 2 * r + 1, r, color, false);
    }
}

void BadgeScreen::fillCircle(int x, int y, int r, uint16_t color)
{
    if (r >= 0) {
        corners(x - r, y - r, 2 * r + 1, 2 * r + 1, r, color, true);
    }
}

void BadgeScreen::drawTriangle(int x0, int y0, int x1, int y1, int x2, int y2, uint16_t color)
{
    drawLine(x0, y0, x1, y1, color);
    drawLine(x1, y1, x2, y2, color);
    drawLine(x2, y2, x0, y0, color);
}

void BadgeScreen::fillTriangle(int x0, int y0, int x1, int y1, int x2, int y2, uint16_t color)
{
    int px[3] = {x0, x1, x2}, py[3] = {y0, y1, y2};
    int first = max(min(y0, min(y1, y2)), 0), last = min(max(y0, max(y1, y2)), HEIGHT - 1);
    for (int y = first; y <= last; y++) {
        int from = 0x7FFFFFFF, to = -0x7FFFFFFF;
        for (int i = 0; i < 3; i++) {
            int j = (i + 1) % 3;
            int a = py[i] <= py[j] ? i : j, b = py[i] <= py[j] ? j : i;
            if (y < py[a] || y > py[b]) {
                continue;
            }
            int x = py[a] == py[b] ? px[b] : px[a] + (px[b] - px[a]) * (y - py[a]) / (py[b] - py[a]);
            from = min(from, py[a] == py[b] ? min(x, px[a]) : x);
            to = max(to, py[a] == py[b] ? max(x, px[a]) : x);
        }
        fillRect(from, y, to - from + 1, 1, color);
    }
}

void BadgeScreen::drawBitmap(int x, int y, const uint8_t *bits, int w, int h, uint16_t color)
{
    int stride = (w + 7) / 8;
    for (int j = 0; j < h; j++) {
        for (int i = 0; i < w; i++) {
            if (bits[j * stride + i / 8] & 0x80 >> (i & 7)) {
                drawPixel(x + i, y + j, color);
            }
        }
    }
}

void BadgeScreen::drawRGBBitmap(int x, int y, const uint16_t *pixels, int w, int h)
{
    for (int j = 0; j < h; j++) {
        for (int i = 0; i < w; i++) {
            drawPixel(x + i, y + j, *pixels++);
        }
    }
}

size_t BadgeScreen::write(uint8_t c)
{
    int s = textSize;
    if (c == '\n') {
        cursorX = 0;
        cursorY += 8 * s;
        return 1;
    }
    if (c == '\r') {
        return 1;
    }
    if (textWrap && cursorX + 6 * s > WIDTH) {
        cursorX = 0;
        cursorY += 8 * s;
    }
    if (textFilled) {
        fillRect(cursorX, cursorY, 6 * s, 8 * s, textBackground);
    }
    const uint8_t *glyph = font[c >= 0x20 && c <= 0x7E ? c - 0x20 : '?' - 0x20];
    for (int column = 0; column < 5; column++) {
        for (int row = 0; row < 8; row++) {
            if (glyph[column] >> row & 1) {
                fillRect(cursorX + column * s, cursorY + row * s, s, s, textColor);
            }
        }
    }
    cursorX += 6 * s;
    return 1;
}

void BadgeScreen::printCentered(const String &s, int y)
{
    setCursor((WIDTH - textWidth(s) + textSize) / 2, y);
    print(s);
}

bool BadgeScreen::touched()
{
    int x, y;
    badge_poll_sometimes();
    if (!badge->touch(&x, &y)) {
        return false;
    }
    lastTouchX = x;
    lastTouchY = y;
    return true;
}

int BadgeScreen::touchX()
{
    touched();
    return lastTouchX;
}

int BadgeScreen::touchY()
{
    touched();
    return lastTouchY;
}

void BadgeScreen::brightness(uint8_t level)
{
    badge->brightness(level);
}

/* The screen takes only even positions and sizes, and the high byte of each colour first. */
void BadgeScreen::show()
{
    if (left == right) {
        return;
    }
    static uint16_t swapped[256], line[WIDTH];
    int x0 = left & ~1, y0 = top & ~1, x1 = (right + 1) & ~1, y1 = (bottom + 1) & ~1;
    left = right = 0;
    for (int i = 0; i < colors; i++) {
        swapped[i] = palette[i] >> 8 | palette[i] << 8;
    }
    badge->area(x0, y0, x1 - x0, y1 - y0);
    for (int y = y0; y < y1; y++) {
        const uint8_t *from = canvas + y * WIDTH;
        for (int x = x0; x < x1; x++) {
            line[x - x0] = swapped[from[x]];
        }
        badge->push((const uint8_t *)line, 2 * (x1 - x0));
    }
    badge->done();
}
