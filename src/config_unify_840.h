#pragma once

// nRF52840 配置（Adafruit Feather nRF52840 Express）
//
// 使用方法：`cp src/config_unify_840.h src/config_unify.h`，然后正常 ./run.sh。
// 本文件与 config_unify.h 内容互斥，二选一，不要同时生效。

#define UNIFY_CHIP 52840

// nRF52840: 1 MB Flash，journal 在 0xEB000（LittleFS 下两页）。
#define PAIR_FLASH_BASE 0xEB000u

// 52840 用 USB CDC + RTT 做日志与 PAIR 命令。
#define UNIFYING_USE_USB_SERIAL 1

#ifndef NRF52840_XXAA
#define NRF52840_XXAA 1
#endif
