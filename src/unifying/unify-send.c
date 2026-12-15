
#include "unify-send.h"

/*!
 * Immediately transmit a payload.
 *
 * If transmission fails then a new RF channel will be selected and the timeout will not be updated.
 *
 * \param[in,out]   state       Unifying state information.
 * \param[out]      payload     Pointer to a payload to transmit.
 * \param[in]       length      Length of the payload to transmit.
 * \param[in]       timeout     New timeout for keep alive packets.
 *                              Specifying \ref UNIFYING_TIMEOUT_UNCHANGED will leave the timeout unchanged.
 *
 * \return  \ref UNIFYING_TRANSMIT_ERROR if transmission failed.
 * \return  \ref UNIFYING_SUCCESS otherwise.
 */
enum unifying_error unifying_transmit(struct unifying_state* state,
                                     uint8_t* payload,
                                     uint8_t length,
                                     uint16_t timeout)
{
    uint8_t err = state->interface->transmit_payload(payload, length);

    if(err)
    {
        // Transmission failed.
        // Switch to a new channel.
        unifying_state_channel_set(state, unifying_next_channel(state->channel));
        return UNIFYING_TRANSMIT_ERROR;
    }

    // Transmission succeeded.
    // Adjust the timeout and determine when the next packet should be sent.
    if(timeout)
    {
        state->timeout = timeout;
    }

    state->previous_transmit = state->interface->time();
    state->next_transmit = state->previous_transmit + state->timeout * UNIFYING_TIMEOUT_COEFFICIENT;

    return UNIFYING_SUCCESS;
}

/*!
 * Dequeue a received payload and queue a HID++ response for transmission.
 *
 * GET_REGISTER (0x81) requests are answered with real data so that the
 * Logitech Unifying software can read battery level and firmware version:
 *   - 0x07: battery status, full / discharging
 *   - 0x0D: battery charge, 100% / discharging
 *   - 0xF1: firmware version, selected by params[1] (01..04)
 * Unknown registers are acknowledged with zeroed data. SET_REGISTER (0x80)
 * requests are echoed back. Other sub-IDs still get an error response.
 *
 * \return  \ref UNIFYING_PAYLOAD_LENGTH_ERROR if the received payload is too short.
 * \return  \ref UNIFYING_CREATE_ERROR if dynamic memory allocation fails.
 * \return  \ref UNIFYING_BUFFER_FULL_ERROR if the transmit buffer is full.
 * \return  \ref UNIFYING_SUCCESS otherwise.
 */
enum unifying_error unifying_hidpp_1_0(struct unifying_state* state)
{
    enum unifying_error err;
    struct unifying_receive_entry* receive_entry;
    struct unifying_transmit_entry* transmit_entry;
    struct unifying_hidpp_1_0_short hidpp_1_0_short;
    uint8_t response_params[UNIFYING_HIDPP_1_0_SHORT_PARAMS_LEN] = {0};
    uint8_t response_sub_id;
    uint8_t request_sub_id;
    uint8_t register_address;
    uint8_t selector;

    err = unifying_response(state, &receive_entry, 0);

    if(err)
    {
        return err;
    }

    if(receive_entry->length < 4)
    {
        unifying_receive_entry_destroy(receive_entry);
        return UNIFYING_PAYLOAD_LENGTH_ERROR;
    }

    request_sub_id = receive_entry->payload[3];
    register_address = (receive_entry->length > 4) ? receive_entry->payload[4] : 0;
    selector = (receive_entry->length > 5) ? receive_entry->payload[5] : 0;
    response_sub_id = request_sub_id;

    switch(request_sub_id)
    {
        case UNIFYING_HIDPP_1_0_SUB_ID_GET_REGISTER:
            response_params[0] = register_address;
            switch(register_address)
            {
                case UNIFYING_HIDPP_1_0_REGISTER_BATTERY_STATUS:
                    response_params[1] = 0x07; // Full
                    response_params[2] = 0x00; // Discharging
                    break;
                case UNIFYING_HIDPP_1_0_REGISTER_BATTERY_CHARGE:
                    response_params[1] = 0x64; // 100%
                    response_params[2] = 0x00;
                    response_params[3] = 0x30; // Discharging
                    break;
                case UNIFYING_HIDPP_1_0_REGISTER_FIRMWARE:
                    response_params[1] = selector;
                    switch(selector)
                    {
                        case 0x01: // x1.y1 -> 001.000
                            response_params[2] = 0x01;
                            response_params[3] = 0x00;
                            break;
                        case 0x02: // x2y2 -> 00001
                            response_params[2] = 0x00;
                            response_params[3] = 0x01;
                            break;
                        case 0x03:
                            response_params[2] = 0x00;
                            response_params[3] = 0x07;
                            break;
                        case 0x04: // bootloader -> BL.000.001
                            response_params[2] = 0x00;
                            response_params[3] = 0x01;
                            break;
                        default:
                            break;
                    }
                    break;
                default:
                    break;
            }
            break;

        case UNIFYING_HIDPP_1_0_SUB_ID_SET_REGISTER:
            for(uint8_t i = 0; i < UNIFYING_HIDPP_1_0_SHORT_PARAMS_LEN && (4 + i) < receive_entry->length; i++)
            {
                response_params[i] = receive_entry->payload[4 + i];
            }
            break;

        default:
            response_sub_id = UNIFYING_HIDPP_1_0_SUB_ID_ERROR_MSG;
            response_params[0] = request_sub_id;
            response_params[1] = register_address;
            response_params[2] = UNIFYING_HIDPP_1_0_ERROR_INVALID_SUBID;
            response_params[3] = 0x00;
            break;
    }

    transmit_entry = unifying_transmit_entry_create(UNIFYING_HIDPP_1_0_SHORT_LEN, state->default_timeout);

    if(!transmit_entry)
    {
        unifying_receive_entry_destroy(receive_entry);
        return UNIFYING_CREATE_ERROR;
    }

    unifying_hidpp_1_0_short_init(&hidpp_1_0_short,
                                  receive_entry->payload[2], // index
                                  response_sub_id,
                                  response_params);
    hidpp_1_0_short.report = 0x50;
    hidpp_1_0_short.checksum = unifying_checksum((uint8_t*) &hidpp_1_0_short,
                                                 sizeof(hidpp_1_0_short) - 1);
    unifying_receive_entry_destroy(receive_entry);
    unifying_hidpp_1_0_short_pack(transmit_entry->payload, &hidpp_1_0_short);

    err = unifying_ring_buffer_push_back(state->transmit_buffer, transmit_entry);

    if(err)
    {
        unifying_transmit_entry_destroy(transmit_entry);
    }

    return err;
}

/*!
 * Queue a payload for step 1 of the pairing process.
 */
enum unifying_error unifying_pair_step_1(struct unifying_state* state,
                                        uint8_t id,
                                        uint16_t product_id,
                                        uint16_t device_type,
                                        uint32_t serial)
{
    enum unifying_error err;
    struct unifying_transmit_entry* transmit_entry;
    struct unifying_pair_request_1 pair_request;

    transmit_entry = unifying_transmit_entry_create(UNIFYING_PAIR_REQUEST_1_LEN, state->default_timeout);

    if(!transmit_entry)
    {
        return UNIFYING_CREATE_ERROR;
    }

    unifying_pair_request_1_init(&pair_request, id, state->timeout, product_id, device_type);
    // EC34 keyboard profile: temporary address with prefix last.
    unifying_uint32_pack(pair_request.unknown_3_7, serial);
    pair_request.unknown_3_7[4] = id;
    pair_request.unknown_20 = 0x1A;
    unifying_pair_request_1_pack(transmit_entry->payload, &pair_request);
    transmit_entry->payload[UNIFYING_PAIR_REQUEST_1_LEN - 1] =
        unifying_checksum(transmit_entry->payload, UNIFYING_PAIR_REQUEST_1_LEN - 1);

    err = unifying_ring_buffer_push_back(state->transmit_buffer, transmit_entry);

    if(err)
    {
        unifying_transmit_entry_destroy(transmit_entry);
    }

    return err;
}

/*!
 * Queue a payload for step 2 of the pairing process.
 */
enum unifying_error unifying_pair_step_2(struct unifying_state* state,
                                        uint32_t crypto,
                                        uint32_t serial,
                                        uint16_t capabilities)
{
    enum unifying_error err;
    struct unifying_transmit_entry* transmit_entry;
    struct unifying_pair_request_2 pair_request;

    transmit_entry = unifying_transmit_entry_create(UNIFYING_PAIR_REQUEST_2_LEN, state->default_timeout);

    if(!transmit_entry)
    {
        return UNIFYING_CREATE_ERROR;
    }

    unifying_pair_request_2_init(&pair_request, crypto, serial, capabilities);
    unifying_pair_request_2_pack(transmit_entry->payload, &pair_request);

    err = unifying_ring_buffer_push_back(state->transmit_buffer, transmit_entry);

    if(err)
    {
        unifying_transmit_entry_destroy(transmit_entry);
    }

    return err;
}

/*!
 * Queue a payload for step 3 of the pairing process.
 */
enum unifying_error unifying_pair_step_3(struct unifying_state* state,
                                        const char* name,
                                        uint8_t name_length)
{
    enum unifying_error err;
    struct unifying_transmit_entry* transmit_entry;
    struct unifying_pair_request_3 pair_request;

    transmit_entry = unifying_transmit_entry_create(UNIFYING_PAIR_REQUEST_3_LEN, state->default_timeout);

    if(!transmit_entry)
    {
        return UNIFYING_CREATE_ERROR;
    }

    unifying_pair_request_3_init(&pair_request, name, name_length);
    unifying_pair_request_3_pack(transmit_entry->payload, &pair_request);

    err = unifying_ring_buffer_push_back(state->transmit_buffer, transmit_entry);

    if(err)
    {
        unifying_transmit_entry_destroy(transmit_entry);
    }

    return err;
}

/*!
 * Queue a payload to complete the pairing process.
 */
enum unifying_error unifying_pair_complete(struct unifying_state* state)
{
    enum unifying_error err;
    struct unifying_transmit_entry* transmit_entry;
    struct unifying_pair_complete_request pair_request;

    transmit_entry = unifying_transmit_entry_create(UNIFYING_PAIR_COMPLETE_REQUEST_LEN, state->default_timeout);

    if(!transmit_entry)
    {
        return UNIFYING_CREATE_ERROR;
    }

    unifying_pair_complete_request_init(&pair_request);
    unifying_pair_complete_request_pack(transmit_entry->payload, &pair_request);

    err = unifying_ring_buffer_push_back(state->transmit_buffer, transmit_entry);

    if(err)
    {
        unifying_transmit_entry_destroy(transmit_entry);
    }

    return err;
}

/*!
 * Queue a keep-alive payload.
 */
enum unifying_error unifying_keep_alive(struct unifying_state* state, uint16_t timeout)
{
    enum unifying_error err;
    struct unifying_transmit_entry* transmit_entry;
    struct unifying_keep_alive_request keep_alive_request;

    transmit_entry = unifying_transmit_entry_create(UNIFYING_KEEP_ALIVE_REQUEST_LEN, 0);

    if(!transmit_entry)
    {
        return UNIFYING_CREATE_ERROR;
    }

    unifying_keep_alive_request_init(&keep_alive_request, timeout);
    unifying_keep_alive_request_pack(transmit_entry->payload, &keep_alive_request);

    err = unifying_ring_buffer_push_back(state->transmit_buffer, transmit_entry);

    if(err)
    {
        unifying_transmit_entry_destroy(transmit_entry);
    }

    return err;
}

enum unifying_error unifying_set_timeout(struct unifying_state* state, uint16_t timeout)
{
    enum unifying_error err;
    struct unifying_transmit_entry* transmit_entry;
    struct unifying_set_timeout_request timeout_request;

    transmit_entry = unifying_transmit_entry_create(UNIFYING_SET_TIMEOUT_REQUEST_LEN, timeout);

    if(!transmit_entry)
    {
        return UNIFYING_CREATE_ERROR;
    }

    unifying_set_timeout_request_init(&timeout_request, timeout);
    unifying_set_timeout_request_pack(transmit_entry->payload, &timeout_request);

    err = unifying_ring_buffer_push_back(state->transmit_buffer, transmit_entry);

    if(err)
    {
        unifying_transmit_entry_destroy(transmit_entry);
    }

    return err;
}

enum unifying_error unifying_encrypted_keystroke(struct unifying_state* state,
                                                 const uint8_t keys[UNIFYING_KEYS_LEN],
                                                 uint8_t modifiers)
{
    enum unifying_error err;
    uint8_t aes_buffer[UNIFYING_AES_DATA_LEN];
    uint8_t aes_iv[UNIFYING_AES_BLOCK_LEN];
    uint8_t payload[UNIFYING_ENCRYPTED_KEYSTROKE_REQUEST_LEN];

    struct unifying_encrypted_keystroke_plaintext plaintext;
    struct unifying_encrypted_keystroke_iv iv;
    struct unifying_encrypted_keystroke_request request;

    unifying_encrypted_keystroke_plaintext_init(&plaintext, modifiers, keys);
    unifying_encrypted_keystroke_plaintext_pack(aes_buffer, &plaintext);

    unifying_encrypted_keystroke_iv_init(&iv, state->aes_counter);
    unifying_encrypted_keystroke_iv_pack(aes_iv, &iv);

    if(state->interface->encrypt(aes_buffer, state->aes_key, aes_iv)) {
        return UNIFYING_ENCRYPTION_ERROR;
    }

    unifying_encrypted_keystroke_request_init(&request, aes_buffer, state->aes_counter);
    unifying_encrypted_keystroke_request_pack(payload, &request);

    err = unifying_transmit(state, payload, UNIFYING_ENCRYPTED_KEYSTROKE_REQUEST_LEN, state->default_timeout);

    if(err)
    {
        return err;
    }

    state->aes_counter++;

    if(state->interface->payload_available()) {
        return unifying_receive(state);
    }

    return UNIFYING_SUCCESS;
}

enum unifying_error unifying_multimeia_keystroke(struct unifying_state* state,
                                                 uint8_t keys[UNIFYING_MULTIMEDIA_KEYS_LEN])
{
    enum unifying_error err;
    uint8_t payload[UNIFYING_MULTIMEDIA_KEYSTROKE_REQUEST_LEN];
    struct unifying_multimeia_keystroke_request request;

    unifying_multimeia_keystroke_request_init(&request, keys);
    unifying_multimeia_keystroke_request_pack(payload, &request);

    err = unifying_transmit(state, payload, UNIFYING_MULTIMEDIA_KEYSTROKE_REQUEST_LEN, state->default_timeout);

    if(err)
    {
        return err;
    }

    if(state->interface->payload_available()) {
        return unifying_receive(state);
    }

    return UNIFYING_SUCCESS;
}

enum unifying_error unifying_mouse(struct unifying_state* state,
                                   uint8_t buttons,
                                   int16_t move_y,
                                   int16_t move_x,
                                   int8_t wheel_y,
                                   int8_t wheel_x)
{
    enum unifying_error err;
    struct unifying_transmit_entry* transmit_entry;
    struct unifying_mouse_request request;

    move_y = unifying_int12_clamp(move_y);
    move_x = unifying_int12_clamp(move_x);

    transmit_entry = unifying_transmit_entry_create(UNIFYING_MOUSE_REQUEST_LEN, state->default_timeout);

    if(!transmit_entry)
    {
        return UNIFYING_CREATE_ERROR;
    }

    unifying_mouse_request_init(&request, buttons, move_y, move_x, wheel_y, wheel_x);
    unifying_mouse_request_pack(transmit_entry->payload, &request);

    err = unifying_ring_buffer_push_back(state->transmit_buffer, transmit_entry);

    if(err)
    {
        unifying_transmit_entry_destroy(transmit_entry);
    }

    return err;
}
