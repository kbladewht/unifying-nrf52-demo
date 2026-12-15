#ifndef ADAFRUIT_TINYUSB_H_STUB
#define ADAFRUIT_TINYUSB_H_STUB

// Stub header for nRF52833 builds, which do not use TinyUSB/CDC.
// The Adafruit BSP's SPI.cpp includes <Adafruit_TinyUSB.h> unconditionally
// on nRF52833; this empty header satisfies that include without pulling in
// the USB stack (RTT is used for logging/commands instead).
// Do not add this directory to nRF52840 builds, which need the real header.

#endif
