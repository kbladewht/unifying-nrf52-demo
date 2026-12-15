#pragma once
// Injected into every C++ translation unit on nRF52833 builds via -include.
//
// The Adafruit BSP's Uart.cpp references `Serial` unconditionally in
// serialEventRun(), but on non-52832 chips `Serial` normally comes from
// TinyUSB, which this build disables. Since this project needs no UART or USB
// serial (logging/commands go over RTT), provide a no-op `Serial` stub so the
// BSP core compiles and links without pulling in TinyUSB or any UART.

#ifdef __cplusplus
#include <Arduino.h>

class UnifyingSerialStub : public Print {
public:
    void begin(unsigned long) {}
    operator bool() const { return false; }
    size_t write(uint8_t) override { return 1; } // swallow output
    int available() { return 0; }
    int read() { return -1; }
    int peek() { return -1; }
    void flush() {}
};

extern UnifyingSerialStub Serial;

#endif
