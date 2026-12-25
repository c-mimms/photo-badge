#pragma once
#include "Print.h"

#define COLOR_BLACK 0x0000
#define COLOR_WHITE 0xFFFF
#define COLOR_GRAY 0x8410
#define COLOR_RED 0xF800
#define COLOR_ORANGE 0xFD20
#define COLOR_YELLOW 0xFFE0
#define COLOR_GREEN 0x07E0
#define COLOR_CYAN 0x07FF
#define COLOR_BLUE 0x001F
#define COLOR_PURPLE 0x801F
#define COLOR_PINK 0xFC18

/*
 * The round 360 by 360 screen. The names match the Adafruit GFX library.
 * Drawing goes to a copy in memory, which appears on the screen after loop(),
 * in delay(), or when you call show().
 * One picture can hold 256 different colours. After that, the nearest one is used.
 * fillScreen() starts a new set.
 */
class BadgeScreen : public Print {
public:
    static constexpr int WIDTH = 360, HEIGHT = 360;

    int16_t width() const { return WIDTH; }
    int16_t height() const { return HEIGHT; }
    static uint16_t color565(uint8_t r, uint8_t g, uint8_t b) { return (r & 0xF8) << 8 | (g & 0xFC) << 3 | b >> 3; }

    void fillScreen(uint16_t color);
    void drawPixel(int x, int y, uint16_t color);
    uint16_t getPixel(int x, int y) const;
    void drawLine(int x0, int y0, int x1, int y1, uint16_t color);
    void drawFastHLine(int x, int y, int w, uint16_t color) { fillRect(x, y, w, 1, color); }
    void drawFastVLine(int x, int y, int h, uint16_t color) { fillRect(x, y, 1, h, color); }
    void drawRect(int x, int y, int w, int h, uint16_t color);
    void fillRect(int x, int y, int w, int h, uint16_t color);
    void drawRoundRect(int x, int y, int w, int h, int r, uint16_t color);
    void fillRoundRect(int x, int y, int w, int h, int r, uint16_t color);
    void drawCircle(int x, int y, int r, uint16_t color);
    void fillCircle(int x, int y, int r, uint16_t color);
    void drawTriangle(int x0, int y0, int x1, int y1, int x2, int y2, uint16_t color);
    void fillTriangle(int x0, int y0, int x1, int y1, int x2, int y2, uint16_t color);
    void drawBitmap(int x, int y, const uint8_t *bits, int w, int h, uint16_t color);
    void drawRGBBitmap(int x, int y, const uint16_t *pixels, int w, int h);

    void setCursor(int x, int y) { cursorX = x; cursorY = y; }
    int16_t getCursorX() const { return cursorX; }
    int16_t getCursorY() const { return cursorY; }
    void setTextSize(uint8_t size) { textSize = size ? size : 1; }
    void setTextColor(uint16_t color) { textColor = color; textFilled = false; }
    void setTextColor(uint16_t color, uint16_t background) { textColor = color; textBackground = background; textFilled = true; }
    void setTextWrap(bool on) { textWrap = on; }
    int textWidth(const String &s) const { return s.length() * 6 * textSize; }
    void printCentered(const String &s, int y);
    size_t write(uint8_t c) override;
    using Print::write;

    bool touched();
    int touchX();
    int touchY();
    void brightness(uint8_t level);

    void show();
    bool begin();

private:
    uint8_t *canvas = nullptr;
    uint16_t palette[256];
    int colors = 0;
    uint16_t lastColor = 0;
    uint8_t lastIndex = 0;
    int left = 0, top = 0, right = 0, bottom = 0;
    int16_t cursorX = 0, cursorY = 0;
    uint16_t textColor = COLOR_WHITE, textBackground = COLOR_BLACK;
    uint8_t textSize = 1;
    bool textFilled = false, textWrap = true;
    int lastTouchX = 0, lastTouchY = 0;

    uint8_t indexOf(uint16_t color);
    void changed(int x0, int y0, int x1, int y1);
    void corners(int x, int y, int w, int h, int r, uint16_t color, bool filled);
};

extern BadgeScreen Screen;
