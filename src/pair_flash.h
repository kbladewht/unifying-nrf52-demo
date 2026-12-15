#pragma once
#include "pair_store.h"
#include "board_config.h"
#include <nrf.h>

// Last two application pages, reserved by the linker script for the journal.
// ESB runs with the SoftDevice radio idle. Base address is chip-specific.
struct PairFlash {
    static constexpr uint32_t base=PAIR_FLASH_BASE;
    static uint32_t offset(unsigned i) {
        return base+4096*(i/pairing::slots)+sizeof(pairing::Record)*(i%pairing::slots);
    }
    static pairing::Record read(unsigned i) {
        pairing::Record r;
        memcpy(&r,reinterpret_cast<const void*>(offset(i)),sizeof r);
        return r;
    }
    static void ready() { while(!NRF_NVMC->READY) {} }
    static void mode(uint32_t value) { NRF_NVMC->CONFIG=value; ready(); }
    static bool erase(unsigned page) {
        uint32_t addr=base+4096*page;
        mode(NVMC_CONFIG_WEN_Een);
        NRF_NVMC->ERASEPAGE=addr;
        ready();
        mode(NVMC_CONFIG_WEN_Ren);
        for(unsigned i=0;i<4096;i+=4)
            if(*reinterpret_cast<volatile uint32_t*>(addr+i)!=UINT32_MAX) return false;
        return true;
    }
    static void write(unsigned i,const pairing::Record& r) {
        uint32_t words[sizeof r/4];
        memcpy(words,&r,sizeof r);
        auto dst=reinterpret_cast<volatile uint32_t*>(offset(i));
        mode(NVMC_CONFIG_WEN_Wen);
        for(auto value:words) { *dst++=value; ready(); }
        mode(NVMC_CONFIG_WEN_Ren);
    }
};
