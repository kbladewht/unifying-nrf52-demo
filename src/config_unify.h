#pragma once

// ============================================================
// 统一构建配置 —— 切换目标只需修改本文件
// ============================================================
//
// run.sh 会读取下面的 UNIFY_CHIP 来选择编译器宏、linker、协议栈和烧录参数；
// 源码也会通过本文件得到 Flash 基址、日志方式等设置。
// 不需要改编译命令，也不需要 PlatformIO。

// 目标芯片：52840 或 52833
#define UNIFY_CHIP 52833

// ------------------------------------------------------------
// 以下内容根据 UNIFY_CHIP 自动推导，一般不用改
// ------------------------------------------------------------
#if UNIFY_CHIP == 52833

// 512 KB Flash。应用从 0x27000 开始（S140 7.2.0 占用到 0x26634），
// 顶部两页留给配对 journal，文件系统起点下移到 0x6B000。
#define PAIR_FLASH_BASE 0x6B000u

// 52833 只用 RTT 日志与 PAIR 命令，不启用 USB CDC。
#define UNIFYING_USE_USB_SERIAL 0

#ifndef NRF52833_XXAA
#define NRF52833_XXAA 1
#endif

#elif UNIFY_CHIP == 52840

// 1 MB Flash，journal 在 0xEB000（LittleFS 下两页）。
#define PAIR_FLASH_BASE 0xEB000u

// 52840 用 USB CDC + RTT。
#define UNIFYING_USE_USB_SERIAL 1

#ifndef NRF52840_XXAA
#define NRF52840_XXAA 1
#endif

#else
#error "config_unify.h: UNIFY_CHIP 只能是 52840 或 52833"
#endif
