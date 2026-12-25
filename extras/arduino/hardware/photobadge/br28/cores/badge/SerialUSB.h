#pragma once
#include "Stream.h"

/* The USB port. The speed given to begin() has no effect. */
class SerialUSB : public Stream {
public:
    void begin(unsigned long = 0, uint8_t = 0) {}
    void end() {}
    operator bool() { return true; }
    int available() override;
    int read() override;
    int peek() override;
    size_t write(uint8_t c) override;
    int availableForWrite() override { return sizeof(out) - used; }
    void flush() override;
    using Print::write;

private:
    uint8_t out[64];
    uint8_t used = 0;
    int next = -1;
};

extern SerialUSB Serial;
