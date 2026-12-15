#pragma once

// Chip-specific build settings. The build system defines exactly one of
// NRF52840_XXAA / NRF52833_XXAA.

#if defined(NRF52833_XXAA)

// nRF52833: 512 KB flash. The S140 v7 linker script ends the application at
// 0x6D000; we move the filesystem start down two pages and use those two
// pages for the pairing journal (see README and platformio.ini / run.sh).
#define PAIR_FLASH_BASE 0x6B000u

// 52833 targets in this project use RTT only. The Feather 52833 / PCA10100
// USB CDC setup is board dependent, so USB serial logging/commands are off.
// RTT works over SWD and needs no USB stack.
#ifndef UNIFYING_USE_USB_SERIAL
#define UNIFYING_USE_USB_SERIAL 0
#endif

#elif defined(NRF52840_XXAA)

// nRF52840: 1 MB flash, journal at 0xEB000 (two pages below LittleFS).
#define PAIR_FLASH_BASE 0xEB000u

#ifndef UNIFYING_USE_USB_SERIAL
#define UNIFYING_USE_USB_SERIAL 1
#endif

#else
#error "Define NRF52840_XXAA or NRF52833_XXAA (check board / build_flags)"
#endif
