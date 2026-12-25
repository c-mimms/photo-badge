#include "SerialUSB.h"
#include "badge_api.h"

SerialUSB Serial;

int SerialUSB::available()
{
    badge_poll_sometimes();
    return badge->serial_available() + (next >= 0);
}

int SerialUSB::peek()
{
    if (next < 0) {
        next = badge->serial_read();
    }
    return next;
}

int SerialUSB::read()
{
    int c = peek();
    next = -1;
    return c;
}

size_t SerialUSB::write(uint8_t c)
{
    out[used++] = c;
    if (used == sizeof(out) || c == '\n') {
        flush();
    }
    return 1;
}

void SerialUSB::flush()
{
    if (used) {
        badge->serial_write(out, used);
        used = 0;
    }
}
