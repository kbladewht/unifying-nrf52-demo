/*!
 * \file unify-send.h
 * \brief Internal declarations for building and transmitting Unifying payloads.
 *
 * This is an implementation header for the sending half of the library.
 * Application code should use unifying.h instead.
 */

#ifndef UNIFY_SEND_H
#define UNIFY_SEND_H

#include "unifying.h"

#ifdef __cplusplus
extern "C" {
#endif

enum unifying_error unifying_transmit(struct unifying_state* state,
                                     uint8_t* payload,
                                     uint8_t length,
                                     uint16_t timeout);

enum unifying_error unifying_pair_step_1(struct unifying_state* state,
                                        uint8_t id,
                                        uint16_t product_id,
                                        uint16_t device_type,
                                        uint32_t serial);

enum unifying_error unifying_pair_step_2(struct unifying_state* state,
                                        uint32_t crypto,
                                        uint32_t serial,
                                        uint16_t capabilities);

enum unifying_error unifying_pair_step_3(struct unifying_state* state,
                                        const char* name,
                                        uint8_t name_length);

enum unifying_error unifying_pair_complete(struct unifying_state* state);

enum unifying_error unifying_keep_alive(struct unifying_state* state, uint16_t timeout);

enum unifying_error unifying_hidpp_1_0(struct unifying_state* state);

enum unifying_error unifying_receive(struct unifying_state* state);

enum unifying_error unifying_response(struct unifying_state* state,
                                      struct unifying_receive_entry** receive_entry,
                                      uint8_t length);

#ifdef __cplusplus
}
#endif

#endif
