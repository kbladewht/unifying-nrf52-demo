#pragma once

// nRF52833 配置备份（Adafruit Feather nRF52833 Express）
//
// 使用方法：`cp src/config_unify_833.h src/config_unify.h`，然后正常 ./run.sh。
// 本文件与 config_unify.h / config_unify_840.h 内容互斥，二选一。

#define UNIFY_CHIP 52833

// nRF52833: 512 KB Flash。应用从 0x27000 开始（S140 7.2.0 占用到 0x26634），
// 顶部两页留给配对 journal，文件系统起点下移到 0x6B000。
#define PAIR_FLASH_BASE 0x6B000u

// 仅用 RTT 做日志与 PAIR 命令，不启用 USB CDC。
#define UNIFYING_USE_USB_SERIAL 0

#ifndef NRF52833_XXAA
#define NRF52833_XXAA 1
#endif
