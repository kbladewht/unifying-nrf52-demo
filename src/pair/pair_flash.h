#pragma once
#include "pair_store.h"
#include "flash/flash.h"

// Adapts the generic Flash backend (src/flash/flash.h) to the slot-based
// interface expected by pairing::Journal:
//   read(i) -> Record, erase(page), write(i, Record)
// Only the record/page layout lives here; the actual NVMC access is in
// NvmcFlash, so this file can stay unchanged when the flash layer is swapped.
struct PairFlash {
    static constexpr uint32_t base = NvmcFlash::base;
    static uint32_t offset(unsigned i) {
        return base + pairing::block * (i / pairing::slots)
             + sizeof(pairing::Record) * (i % pairing::slots);
    }
    static pairing::Record read(unsigned i) {
        pairing::Record r;
        NvmcFlash::read(offset(i), &r, sizeof r);
        return r;
    }
    static bool erase(unsigned page) {
        return NvmcFlash::erase(base + pairing::block * page);
    }
    static void write(unsigned i, const pairing::Record& r) {
        NvmcFlash::write(offset(i), &r, sizeof r);
    }
};
