#include "demo_log.h"
#include <Arduino.h>
#include <RF24.h>

extern "C" {
#include "unifying/unifying_const.h"
}

static RF24 radio(0);

static volatile uint8_t g_last_payload_len = 0;
static volatile bool    g_payload_ready    = false;

extern "C" {

uint8_t glue_transmit_payload(const uint8_t* payload, uint8_t length) {
    radio.stopListening();
    bool ok = radio.write(payload, length, false);
    radio.startListening();
    return ok ? 0 : 1;
}

uint8_t glue_receive_payload(uint8_t* payload, uint8_t length) {
    if (!g_payload_ready) return 0;
    uint8_t len = g_last_payload_len;
    if (len > length) len = length;
    radio.read(payload, len);
    g_payload_ready = false;
    return len;
}

bool glue_payload_available() {
    if (radio.available()) {
        g_last_payload_len = radio.getDynamicPayloadSize();
        g_payload_ready = true;
        return true;
    }
    return false;
}

uint8_t glue_payload_size() {
    return g_last_payload_len;
}

uint8_t glue_set_address(const uint8_t address[UNIFYING_ADDRESS_LEN]) {
    radio.openWritingPipe(address);
    radio.openReadingPipe(0, address);
    return 0;
}

uint8_t glue_set_channel(uint8_t channel) {
    radio.setChannel(channel);
    return 0;
}

uint32_t glue_get_time() {
    return millis();
}

} // extern "C"

void glue_init() {
    if (!radio.begin()) {
        demoLog.println("RF24 init FAILED!");
        while (1) { delay(100); }
    }

    radio.setDataRate(RF24_2MBPS);
    radio.setCRCLength(RF24_CRC_16);
    radio.setAutoAck(true);
    radio.setRetries(3, 15);
    radio.setPALevel(RF24_PA_MAX);
    radio.enableDynamicPayloads();
    radio.setAddressWidth(5);
    radio.startListening();

    demoLog.println("RF24 (nRF52840 ESB) initialized.");
}
