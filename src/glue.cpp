#include "demo_log.h"
#include <nrf_esb.h>
extern "C" {
#include "unifying/unifying_const.h"
const char *unifying_pair_stage(void);
uint32_t start_esb(nrf_esb_event_handler_t handler);
}

static volatile uint8_t result;
static nrf_esb_payload_t rx;

// Updated only in foreground. Print once after each pairing attempt.
static struct {
    uint32_t ack, noAck, timeout, busy, invalid, rejected, lastError, channelSets, channelErrors, replies;
} stats;

void report_pairing_tx() {
    demoLog.print("ESB ack="); demoLog.print(stats.ack);
    demoLog.print(" noAck="); demoLog.print(stats.noAck);
    demoLog.print(" timeout="); demoLog.print(stats.timeout);
    demoLog.print(" busy="); demoLog.print(stats.busy);
    demoLog.print(" invalid="); demoLog.print(stats.invalid);
    demoLog.print(" rejected="); demoLog.print(stats.rejected);
    demoLog.print(" lastError="); demoLog.println(stats.lastError);
    demoLog.print("ESB channelSets="); demoLog.print(stats.channelSets);
    demoLog.print(" channelErrors="); demoLog.println(stats.channelErrors);
    demoLog.print("Pair stage="); demoLog.print(unifying_pair_stage());
    demoLog.print(" replies="); demoLog.println(stats.replies);
    stats = {};
}

// SWI callback. Keep logging and FIFO reads in the foreground.
static void on_event(const nrf_esb_evt_t *event) {
    if (event->evt_id == NRF_ESB_EVENT_TX_SUCCESS) result = 1;
    if (event->evt_id == NRF_ESB_EVENT_TX_FAILED) result = 2;
}

extern "C" {
uint8_t glue_transmit_payload(const uint8_t *data, uint8_t len) {
    nrf_esb_payload_t tx = {};
    if (!data || !len || len > sizeof(tx.data)) { ++stats.invalid; return 1; }
    if (!nrf_esb_is_idle()) { ++stats.busy; return 1; }
    tx.length = len;
    memcpy(tx.data, data, len);
    result = 0;
    uint32_t error = nrf_esb_write_payload(&tx);
    if (error) {
        ++stats.rejected;
        stats.lastError = error;
        return 1;
    }
    uint32_t start = millis();
    while (!result) {
        if (millis() - start >= 40) {
            ++stats.timeout;
            return 1;
        }
        delay(1);
    }
    if (result == 1) { ++stats.ack; return 0; }
    ++stats.noAck;
    nrf_esb_flush_tx();
    return 1;
}

bool glue_payload_available() {
    if (rx.length) return true;
    if (nrf_esb_read_rx_payload(&rx) || !rx.length) return false;
    ++stats.replies;
    return true;
}

uint8_t glue_payload_size() { return rx.length; }

uint8_t glue_receive_payload(uint8_t *data, uint8_t length) {
    uint8_t n = rx.length < length ? rx.length : length;
    if (n) memcpy(data, rx.data, n);
    rx.length = 0;
    return n;
}

uint8_t glue_set_address(const uint8_t address[UNIFYING_ADDRESS_LEN]) {
    // Nordic addr_conv reverses the base bytes before writing RADIO.BASE0.
    // Keep the final protocol byte as the pipe prefix.
    alignas(4) const uint8_t base[4] = {address[3], address[2], address[1], address[0]};
    if (nrf_esb_set_base_address_0(base)) return 1;
    return nrf_esb_set_prefixes(address + 4, 1) != 0;
}
uint8_t glue_set_channel(uint8_t channel) {
    const uint32_t error = nrf_esb_set_rf_channel(channel);
    if (error) {
        ++stats.channelErrors;
        stats.lastError = error;
    } else {
        ++stats.channelSets;
    }
    return error != 0;
}
uint32_t glue_get_time() { return millis(); }
}

void glue_init() {
    NRF_CLOCK->TASKS_HFCLKSTART = 1;
    uint32_t start = millis();
    while (!(NRF_CLOCK->HFCLKSTAT & CLOCK_HFCLKSTAT_SRC_Msk)) {
        if (millis() - start >= 100) {
            demoLog.println("ESB HF crystal timeout");
            while (true) delay(1000);
        }
        delay(1);
    }
    uint32_t err = start_esb(on_event);
    if (!err) err = nrf_esb_set_rf_channel(unifying_channels[0]);
    if (err) {
        demoLog.print("ESB init failed, code ");
        demoLog.println(err);
        while (true) delay(1000);
    }
    demoLog.println("nRF52840 ESB ready (PTX, 2 Mbps, CRC16, addr-v2, pair-v4)");
}
