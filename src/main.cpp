#include "demo_log.h"
#include "pair/pair_flash.h"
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
extern void report_pairing_tx();

#define BUFFER_CAPACITY 8

static struct unifying_interface iface;
static struct unifying_state     state;
static uint8_t                   address[UNIFYING_ADDRESS_LEN];
static uint8_t                   aes_key[UNIFYING_AES_BLOCK_LEN];

static void* tx_ptrs[BUFFER_CAPACITY];
static void* rx_ptrs[BUFFER_CAPACITY];
static struct unifying_ring_buffer tx_buf;
static struct unifying_ring_buffer rx_buf;

static constexpr unsigned MAX_ATTEMPTS = 10;
static bool connected = false;

static void startConnection(bool force);

void setup() {
    demoLog.begin();
    delay(2000);
    demoLog.println("\n=== nRF52840 Unifying Keyboard Demo ===");

    const uint32_t lf = NRF_CLOCK->LFCLKSTAT;
    demoLog.print("[board] LFCLK=");
    if (!(lf & CLOCK_LFCLKSTAT_STATE_Msk)) demoLog.print("stopped");
    else demoLog.print((lf & CLOCK_LFCLKSTAT_SRC_Msk) == 0 ? "LFRC" : "other");
    demoLog.print(" supply=");
    demoLog.print((NRF_POWER->MAINREGSTATUS & POWER_MAINREGSTATUS_MAINREGSTATUS_Msk) ? "VDDH" : "VDD");
    demoLog.print(" REGOUT0 code=");
    demoLog.println(NRF_UICR->REGOUT0 & UICR_REGOUT0_VOUT_Msk);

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

#if UNIFYING_USE_USB_SERIAL
    demoLog.println("Send PAIR via RTT or USB to re-pair");
#else
    demoLog.println("Send PAIR via RTT to re-pair");
#endif
    startConnection(false);
}

static bool pairReceiver() {
    const uint8_t id = random(256);
    const uint16_t product = 0x4003; // EC34 prototype keyboard profile
    const uint32_t serial = random(0xFFFFFFFF);
    demoLog.println("Put the Unifying receiver in pairing mode.");
    for (unsigned attempt = 1; attempt <= MAX_ATTEMPTS; ++attempt) {
        demoLog.print("Pairing attempt #");
        demoLog.println(attempt);
        enum unifying_error err = unifying_pair(
            &state, id, product, 0x010D, (uint32_t)random(0xFFFFFFFF), serial,
            0x1A40, "NRF52 KB", 8
        );
        report_pairing_tx();
        if (err == UNIFYING_SUCCESS) {
            demoLog.println("Pairing SUCCESS!");
            break;
        }
        demoLog.print("Pairing FAILED: ");
        demoLog.println(err);
        unifying_state_buffers_clear(&state);
        if (attempt == MAX_ATTEMPTS) {
            demoLog.println("Retry limit reached. Idle. Reset or send PAIR.");
            return false;
        }
        delay(1000);
    }

    return true;
}

static pairing::Journal<PairFlash> store;
static uint32_t last_key;
static bool reserveCounters() {
    if(store.reserve(address,aes_key,state.aes_counter)) return true;
    connected=false;
    demoLog.println("Flash write or counter reservation failed. Stopped.");
    return false;
}

static void startConnection(bool force) {
    connected=false;
    unifying_state_buffers_clear(&state);
    if(!store.scan()) {
        demoLog.println("Flash CRC error. Stopped to protect saved pairing.");
        return;
    }
    if(!force && store.latest>=0) {
        if(unifying_state_address_set(&state,store.current.address)) {
            demoLog.println("Restore address failed");
            return;
        }
        memcpy(aes_key,store.current.key,sizeof aes_key);
        state.aes_counter=store.current.next;
        demoLog.println("Pairing loaded. Reconnecting...");
    } else {
        if(!pairReceiver()) return;
        state.aes_counter=uint32_t(random(0x40000000L));
        if(!reserveCounters()) return;
        demoLog.println("Pairing saved to Flash");
    }
    // Preserve the paired address and key while retrying connection.
    for (unsigned attempt = 1; attempt <= MAX_ATTEMPTS; ++attempt) {
        enum unifying_error err = unifying_connect(&state);
        if (err == UNIFYING_SUCCESS) break;
        demoLog.print("Connect FAILED: ");
        demoLog.println(err);
        unifying_state_buffers_clear(&state);
        if (attempt == MAX_ATTEMPTS) {
            demoLog.println("Retry limit reached. Record retained. Reset or send PAIR.");
            return;
        }
        delay(1000);
    }
    if(state.aes_counter==store.current.next && !reserveCounters()) return;
    last_key=millis();
    connected = true;
    demoLog.println("Connect OK");
    demoLog.println("Loop started - tapping Left Ctrl every 5s");
}

static bool command(int ch,unsigned &pos) {
    if(ch<0) return false;
    pos = ch=="PAIR"[pos] ? pos+1 : unsigned(ch=='P');
    if(pos!=4) return false;
    pos=0;
    return true;
}

void loop() {
    static unsigned rttPos;
#if UNIFYING_USE_USB_SERIAL
    static unsigned usbPos;
#endif
    bool rePair = command(SEGGER_RTT_GetKey(),rttPos);
#if UNIFYING_USE_USB_SERIAL
    rePair = command(Serial.available()?Serial.read():-1,usbPos) || rePair;
#endif
    if(rePair) {
        startConnection(true);
        return;
    }
    if (!connected) {
        delay(20);
        return;
    }
    uint32_t now = millis();

    static bool releasePending = false;
    const uint8_t keys[UNIFYING_KEYS_LEN] = {0};
    if (releasePending || now - last_key >= 5000) {
        if (!releasePending) {
            last_key = now;
            if (store.current.next - state.aes_counter < 2 && !reserveCounters()) return;
            constexpr uint8_t leftCtrl = 0x01;
            const uint32_t before = state.aes_counter;
            const auto press = unifying_encrypted_keystroke(&state, keys, leftCtrl);
            // Even a lost ACK can mean the receiver saw the press.
            if (state.aes_counter == before) ++state.aes_counter;
            releasePending = true;
            if (press != UNIFYING_SUCCESS) demoLog.println("Ctrl press unconfirmed");
        }
        if (store.current.next == state.aes_counter && !reserveCounters()) return;
        const auto release = unifying_encrypted_keystroke(&state, keys, 0);
        if (release == UNIFYING_SUCCESS) {
            releasePending = false;
            demoLog.print("["); demoLog.print(now); demoLog.println("] Left Ctrl released");
        } else {
            delay(5); // Retry only the release before allowing another press.
        }
    }

    unifying_tick(&state);
}
