// Compile the SDK driver once, including its RADIO and SWI handlers.
#include <nrf_esb.c>

uint32_t start_esb(nrf_esb_event_handler_t handler) {
    nrf_esb_config_t config = NRF_ESB_DEFAULT_CONFIG;
    config.event_handler = handler;
    config.retransmit_delay = 1000;
    config.retransmit_count = 15;
    return nrf_esb_init(&config);
}
