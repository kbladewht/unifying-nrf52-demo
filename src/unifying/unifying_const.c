
#include "unifying_const.h"

const uint8_t unifying_channels[UNIFYING_CHANNELS_LEN] = {
    5, 8, 11, 14, 17, 20, 23, 26, 29, 32, 35, 38, 41, 44, 47, 50, 53, 56, 59, 62, 65, 68, 71, 74, 77
};

const uint8_t unifying_pairing_channels[UNIFYING_PAIRING_CHANNELS_LEN] = {
    5, 8, 17, 32, 35, 41, 44, 62, 65, 71, 74
};

const uint8_t unifying_pairing_address[UNIFYING_ADDRESS_LEN] = {
    0xBB, 0x0A, 0xDC, 0xA5, 0x75 // MSB first.
};
