#pragma once
#include <stdint.h>

/* The functions the badge firmware gives to a program. Same layout as firmware/src/badge.h. */
struct badge_api {
    uint32_t version;
    void (*area)(int x, int y, int w, int h);
    void (*push)(const uint8_t *be565, uint32_t nbytes);
    void (*push_color)(uint16_t c, uint32_t npixels);
    void (*done)(void);
    void (*fill)(int x, int y, int w, int h, uint16_t c);
    void (*text)(int x, int y, int scale, uint16_t fg, uint16_t bg, const char *s);
    uint32_t (*buttons)(void);
    int (*touch)(int *x, int *y);
    int (*poll_event)(int *code, int *arg);
    int (*should_exit)(void);
    void (*sleep_ms)(uint32_t ms);
    uint32_t (*millis)(void);
    int (*send)(const uint8_t *p, int n);
    int (*flash_read)(uint32_t addr, void *buf, uint32_t n);
    void *(*malloc)(uint32_t n);
    void (*free)(void *p);
    /* From version 2 */
    uint32_t (*micros)(void);
    void (*delay_us)(uint32_t us);
    int (*serial_write)(const uint8_t *p, int n);
    int (*serial_available)(void);
    int (*serial_read)(void);
    void (*brightness)(uint8_t v);
};

extern const struct badge_api *badge;

/* Lets the badge do its own work. Does not return when it is time for the sketch to end. */
void badge_poll(void);

/* The same, for functions that sketches call in tight loops: at most once every 20 ms. */
void badge_poll_sometimes(void);
