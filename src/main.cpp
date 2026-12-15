#include "demo_log.h"
DemoLog demoLog;
#include <Arduino.h>

extern "C" {
#include "unifying/unifying.h"
#include "unifying/unifying_state.h"
#include "unifying/unifying_const.h"
}

// glue.cpp
extern "C" {
uint8_t  glue_transmit_payload(const uint8_t* payload, uint8_t length);
uint8_t  glue_receive_payload(uint8_t* payload, uint8_t length);
bool     glue_payload_available();
uint8_t  glue_payload_size();
uint8_t  glue_set_address(const uint8_t address[5]);
uint8_t  glue_set_channel(uint8_t channel);
uint32_t glue_get_time();
}
extern void glue_init();

#define BUFFER_CAPACITY 8

static struct unifying_interface iface;
static struct unifying_state     state;
static uint8_t                   address[UNIFYING_ADDRESS_LEN];
static uint8_t                   aes_key[UNIFYING_AES_BLOCK_LEN];

static void* tx_ptrs[BUFFER_CAPACITY];
static void* rx_ptrs[BUFFER_CAPACITY];
static struct unifying_ring_buffer tx_buf;
static struct unifying_ring_buffer rx_buf;

void setup() {
    demoLog.begin();
    delay(2000);
    demoLog.println("\n=== nRF52840 Unifying Keyboard Demo ===");

    glue_init();

    unifying_ring_buffer_init(&tx_buf, tx_ptrs, BUFFER_CAPACITY);
    unifying_ring_buffer_init(&rx_buf, rx_ptrs, BUFFER_CAPACITY);

    unifying_interface_init(
        &iface,
        glue_transmit_payload,
        glue_receive_payload,
        glue_payload_available,
        glue_payload_size,
        glue_set_address,
        glue_set_channel,
        glue_get_time,
        NULL
    );

    unifying_state_init(
        &state,
        &iface,
        &tx_buf,
        &rx_buf,
        address,
        aes_key,
        (uint32_t)random(0xFFFFFFFF),
        UNIFYING_DEFAULT_TIMEOUT_KEYBOARD,
        unifying_channels[0]
    );

    demoLog.println("Starting pairing...");
    demoLog.println("Press the Unifying receiver pairing button NOW!");

    enum unifying_error err = unifying_pair(
        &state,
        (uint8_t)random(256),
        (uint16_t)random(0xFFFF),
        0x0008,
        (uint32_t)random(0xFFFFFFFF),
        (uint32_t)random(0xFFFFFFFF),
        0x0000,
        "NRF52 KB",
        8
    );

    if (err != UNIFYING_SUCCESS) {
        demoLog.print("Pairing FAILED: ");
        demoLog.println(err);
    } else {
        demoLog.println("Pairing SUCCESS!");
        err = unifying_connect(&state);
        demoLog.print("Connect: ");
        demoLog.println(err == UNIFYING_SUCCESS ? "OK" : "FAILED");
    }

    demoLog.println("Loop started - sending 'a' every 5s");
}

void loop() {
    static uint32_t last_key = 0;
    uint32_t now = millis();

    if (now - last_key >= 5000) {
        last_key = now;

        uint8_t keys[UNIFYING_KEYS_LEN] = {0};
        keys[0] = 0x04; // HID 'a'

        enum unifying_error err = unifying_encrypted_keystroke(&state, keys, 0);
        if (err == UNIFYING_SUCCESS) {
            demoLog.print("["); demoLog.print(now); demoLog.println("] Sent 'a'");
            // key release
            uint8_t release[UNIFYING_KEYS_LEN] = {0};
            unifying_encrypted_keystroke(&state, release, 0);
        } else {
            demoLog.print("Send err: "); demoLog.println(err);
        }
    }

    unifying_tick(&state);
}
