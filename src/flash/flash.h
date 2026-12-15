#pragma once
#include "config_unify.h"
#include <nrf.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

// Low-level flash access using the nRF NVMC.
//
// This is the hardware layer: it knows nothing about pairing records or the
// journal layout. To port to another MCU or storage backend, replace this
// file (or the NvmcFlash class) with an equivalent providing the same three
// primitives: read(addr, dst, len), erase(addr), write(addr, src, len).
//
// The application region reserved for the journal starts at PAIR_FLASH_BASE
// (from config_unify.h). The linker script keeps two pages free there.
struct NvmcFlash {
    static constexpr uint32_t base = PAIR_FLASH_BASE;
    static constexpr uint32_t page_size = 4096;

    static void ready() { while (!NRF_NVMC->READY) {} }
    static void mode(uint32_t value) { NRF_NVMC->CONFIG = value; ready(); }

    // Copy `len` bytes from absolute flash address `addr` into `dst`.
    static void read(uint32_t addr, void* dst, size_t len) {
        memcpy(dst, reinterpret_cast<const void*>(addr), len);
    }

    // Erase the page at absolute address `addr`. Returns true if it is blank.
    static bool erase(uint32_t addr) {
        mode(NVMC_CONFIG_WEN_Een);
        NRF_NVMC->ERASEPAGE = addr;
        ready();
        mode(NVMC_CONFIG_WEN_Ren);
        for (uint32_t i = 0; i < page_size; i += 4)
            if (*reinterpret_cast<volatile uint32_t*>(addr + i) != UINT32_MAX) return false;
        return true;
    }

    // Program `len` bytes (must be a multiple of 4) at absolute address `addr`.
    static void write(uint32_t addr, const void* src, size_t len) {
        const uint32_t* words = static_cast<const uint32_t*>(src);
        volatile uint32_t* dst = reinterpret_cast<volatile uint32_t*>(addr);
        mode(NVMC_CONFIG_WEN_Wen);
        for (size_t i = 0; i < len / 4; ++i) { *dst++ = words[i]; ready(); }
        mode(NVMC_CONFIG_WEN_Ren);
    }
};
