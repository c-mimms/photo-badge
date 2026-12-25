#ifndef BADGE_H
#define BADGE_H

#include "generic/typedef.h"

#define LCD_W 360
#define LCD_H 360
#define BADGE_VERSION 2

#define RGB(r, g, b) ((u16)((((r) & 0xF8) << 8) | (((g) & 0xFC) << 3) | ((b) >> 3)))

void lcd_init(void);
int lcd_use_imd(void);
int lcd_is_imd(void);
void lcd_area(int x, int y, int w, int h);
void lcd_push(const u8 *be565, u32 nbytes);
void lcd_push_color(u16 c, u32 npixels);
void lcd_done(void);
void lcd_flush(void);
void lcd_fill(int x, int y, int w, int h, u16 c);
void lcd_cmd(u8 cmd, const u8 *p, int n);
void lcd_sleep(int on);
void lcd_brightness(u8 v);
void lcd_text(int x, int y, int scale, u16 fg, u16 bg, const char *s);
int lcd_text_width(int scale, const char *s);

enum {
    BTN_UP = 1,
    BTN_DOWN = 2,
    BTN_TOP = 4,
};

enum {
    EV_NONE,
    EV_CLICK,
    EV_LONG,
    EV_BOTH,
    EV_TOUCH,
};

struct badge_api {
    u32 version;
    void (*area)(int x, int y, int w, int h);
    void (*push)(const u8 *be565, u32 nbytes);
    void (*push_color)(u16 c, u32 npixels);
    void (*done)(void);
    void (*fill)(int x, int y, int w, int h, u16 c);
    void (*text)(int x, int y, int scale, u16 fg, u16 bg, const char *s);
    u32 (*buttons)(void);
    int (*touch)(int *x, int *y);
    int (*poll_event)(int *code, int *arg);
    int (*should_exit)(void);
    void (*sleep_ms)(u32 ms);
    u32 (*millis)(void);
    int (*send)(const u8 *p, int n);
    int (*flash_read)(u32 addr, void *buf, u32 n);
    void *(*malloc)(u32 n);
    void (*free)(void *p);
    /* From version 2 */
    u32 (*micros)(void);
    void (*delay_us)(u32 us);
    int (*serial_write)(const u8 *p, int n);
    int (*serial_available)(void);
    int (*serial_read)(void);
    void (*brightness)(u8 v);
};

#endif
