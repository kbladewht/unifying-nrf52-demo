#pragma once

// 当前配置：nRF52833（Adafruit Feather nRF52833 Express）
//
// 切换到 nRF52840：把 config_unify_840.h 复制成 config_unify.h，
// 即 `cp src/config_unify_840.h src/config_unify.h`。run.sh 会从本文件的
// UNIFY_CHIP 读取芯片号，自动选择对应的 linker / 协议栈 / 烧录参数。

#define UNIFY_CHIP 52833

// nRF52833: 512 KB Flash。应用从 0x27000 开始（S140 7.2.0 占用到 0x26634），
// 顶部两页留给配对 journal，文件系统起点下移到 0x6B000。
#define PAIR_FLASH_BASE 0x6B000u

// 仅用 RTT 做日志与 PAIR 命令，不启用 USB CDC。
#define UNIFYING_USE_USB_SERIAL 0

#ifndef NRF52833_XXAA
#define NRF52833_XXAA 1
#endif
