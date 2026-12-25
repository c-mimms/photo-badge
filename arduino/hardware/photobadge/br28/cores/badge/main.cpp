#include "Arduino.h"
#include "badge_api.h"

const struct badge_api *badge;

static uint32_t home_stack, last_poll;
static uint8_t pulled_up, led_on;

/* sketch_guard() saves the registers and calls work(). sketch_leave() returns from
 * sketch_guard() from any depth, so a sketch ends cleanly in the middle of a delay(). */
extern "C" void sketch_guard(uint32_t *stack, void (*work)(void));
extern "C" [[noreturn]] void sketch_leave(uint32_t stack);
extern "C" void badge_free_all(void);

typedef void (*constructor)(void);
extern "C" constructor init_array_start[], init_array_end[];

extern "C" [[noreturn]] void _exit(int)
{
    sketch_leave(home_stack);
}

extern "C" int atexit(void (*)(void))
{
    return 0;
}

extern "C" [[noreturn]] void __cxa_pure_virtual(void)
{
    _exit(1);
}

void badge_poll(void)
{
    Serial.flush();
    if (badge->should_exit()) {
        _exit(0);
    }
    last_poll = badge->millis();
}

void badge_poll_sometimes(void)
{
    if (badge->millis() - last_poll >= 20) {
        badge_poll();
    }
}

static void run_sketch(void)
{
    if (!Screen.begin()) {
        badge->text(60, 172, 2, 0xFFFF, 0, "NOT ENOUGH MEMORY");
        badge->sleep_ms(3000);
        return;
    }
    for (constructor *c = init_array_start; c < init_array_end; c++) {
        (*c)();
    }
    setup();
    for (;;) {
        Screen.show();
        badge_poll();
        loop();
    }
}

extern "C" __attribute__((section(".text.entry"), used)) uint32_t badge_entry(const struct badge_api *api, uint32_t)
{
    badge = api;
    if (api->version < 2) {
        api->fill(0, 0, 360, 360, 0);
        api->text(24, 172, 2, 0xFFFF, 0, "NEEDS NEWER BADGE FIRMWARE");
        api->sleep_ms(3000);
        return 1;
    }
    sketch_guard(&home_stack, run_sketch);
    Serial.flush();
    badge_free_all();
    return 0;
}

void yield(void)
{
    badge_poll();
}

unsigned long millis(void)
{
    badge_poll_sometimes();
    return badge->millis();
}

unsigned long micros(void)
{
    badge_poll_sometimes();
    return badge->micros();
}

void delay(unsigned long ms)
{
    uint32_t start = badge->millis(), passed;
    Screen.show();
    badge_poll();
    while ((passed = badge->millis() - start) < ms) {
        badge->sleep_ms(min(ms - passed, 20UL));
        badge_poll();
    }
}

void delayMicroseconds(unsigned int us)
{
    badge->delay_us(us);
}

static bool is_button(uint8_t pin)
{
    return pin >= BUTTON_UP && pin <= BUTTON_TOP;
}

void pinMode(uint8_t pin, uint8_t mode)
{
    if (is_button(pin)) {
        bitWrite(pulled_up, pin, mode == INPUT_PULLUP);
    }
}

/* A pressed button reads HIGH after INPUT and LOW after INPUT_PULLUP, as in the standard examples. */
int digitalRead(uint8_t pin)
{
    badge_poll_sometimes();
    if (is_button(pin)) {
        return bitRead(badge->buttons(), pin - BUTTON_UP) ^ bitRead(pulled_up, pin);
    }
    return pin == LED_BUILTIN ? led_on : LOW;
}

void digitalWrite(uint8_t pin, uint8_t value)
{
    if (pin == LED_BUILTIN) {
        led_on = value != LOW;
        Screen.fillCircle(180, 330, 12, led_on ? COLOR_ORANGE : COLOR_BLACK);
        Screen.drawCircle(180, 330, 12, COLOR_GRAY);
    }
}

char *dtostrf(double value, signed char width, unsigned char precision, char *out)
{
    sprintf(out, "%*.*f", width, precision, value);
    return out;
}
