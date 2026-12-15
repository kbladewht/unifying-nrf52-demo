#pragma once
#include "config_unify.h"
#include <Arduino.h>
#include <SEGGER_RTT.h>

class DemoLog : public Print {
public:
    void begin() {
        SEGGER_RTT_Init();
        SEGGER_RTT_SetFlagsUpBuffer(0, SEGGER_RTT_MODE_NO_BLOCK_SKIP);
        SEGGER_RTT_WriteString(0, "[boot] RTT ready\r\n");
#if UNIFYING_USE_USB_SERIAL
        Serial.begin(115200);
#endif
    }

    size_t write(uint8_t value) override { return write(&value, 1); }
    size_t write(const uint8_t *data, size_t length) override {
        size_t sent = SEGGER_RTT_Write(0, data, length);
#if UNIFYING_USE_USB_SERIAL
        if (Serial) {
            size_t usb = Serial.write(data, length);
            if (usb > sent) sent = usb;
        }
#endif
        return sent;
    }
};

extern DemoLog demoLog;
