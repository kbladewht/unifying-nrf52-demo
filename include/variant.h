#pragma once
// Keep the Feather pin map, but this board has no 32.768 kHz crystal.
#include_next <variant.h>
#undef USE_LFXO
#define USE_LFRC 1
