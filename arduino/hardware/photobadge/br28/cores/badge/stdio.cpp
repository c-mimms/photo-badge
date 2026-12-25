#include <stdio.h>
#include "SerialUSB.h"

/* printf() goes to the serial port. */
static int put(char c, FILE *)
{
    return Serial.write((uint8_t)c), 0;
}

static FILE port = FDEV_SETUP_STREAM(put, nullptr, nullptr, _FDEV_SETUP_WRITE);
FILE *const stdout = &port;
FILE *const stderr = &port;
