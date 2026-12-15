/*!
 * \file unifying_aes.h
 * \brief Logitech Unifying specific AES key obfuscation and IV helpers.
 *
 * The generic AES block cipher lives in aes.h/aes.c. This module contains
 * the protocol specific data (nonces, key bitmask/index) and the helpers
 * that build the key material and initialization vector used by Unifying.
 */

#ifndef UNIFYING_AES_H
#define UNIFYING_AES_H

#include <stdint.h>

#include "unifying_const.h"

#ifdef __cplusplus
extern "C" {
#endif

/*!
 * Plaintext keystroke data to be encrypted.
 */
struct unifying_encrypted_keystroke_plaintext
{
    uint8_t modifiers;
    uint8_t keys[UNIFYING_KEYS_LEN];
    uint8_t flag;
};

/*!
 * Counter-mode AES initialization vector (IV) data.
 */
struct unifying_encrypted_keystroke_iv
{
    uint8_t prefix[UNIFYING_AES_NONCE_PREFIX_LEN];
    uint32_t counter;
    uint8_t suffix[UNIFYING_AES_NONCE_SUFFIX_LEN];
};

/*!
 * Obfuscated AES encryption key data.
 */
struct unifying_proto_aes_key
{
    uint8_t base_address[UNIFYING_ADDRESS_LEN - 1];
    uint16_t device_product_id;
    uint16_t receiver_product_id;
    uint32_t device_crypto;
    uint32_t receiver_crypto;
};

extern const uint8_t unifying_aes_key_bitmask[UNIFYING_AES_BLOCK_LEN];
extern const uint8_t unifying_aes_key_index[UNIFYING_AES_BLOCK_LEN];
extern const uint8_t unifying_aes_nonce_prefix[UNIFYING_AES_NONCE_PREFIX_LEN];
extern const uint8_t unifying_aes_nonce_suffix[UNIFYING_AES_NONCE_SUFFIX_LEN];

uint8_t unifying_xnor(uint8_t first, uint8_t second);

void unifying_encrypted_keystroke_plaintext_init(struct unifying_encrypted_keystroke_plaintext* unpacked,
                                                 uint8_t modifiers,
                                                 const uint8_t keys[UNIFYING_KEYS_LEN]);
void unifying_encrypted_keystroke_plaintext_pack(uint8_t packed[UNIFYING_AES_DATA_LEN],
                                                 const struct unifying_encrypted_keystroke_plaintext* unpacked);

void unifying_encrypted_keystroke_iv_init(struct unifying_encrypted_keystroke_iv* unpacked,
                                          uint32_t counter);
void unifying_encrypted_keystroke_iv_pack(uint8_t packed[UNIFYING_AES_BLOCK_LEN],
                                          const struct unifying_encrypted_keystroke_iv* unpacked);

void unifying_proto_aes_key_init(struct unifying_proto_aes_key* unpacked,
                                 uint8_t base_address[UNIFYING_ADDRESS_LEN - 1],
                                 uint16_t device_product_id,
                                 uint16_t receiver_product_id,
                                 uint32_t device_crypto,
                                 uint32_t receiver_crypto);
void unifying_proto_aes_key_pack(uint8_t packed[UNIFYING_AES_BLOCK_LEN],
                                 const struct unifying_proto_aes_key* unpacked);

void unifying_deobfuscate_aes_key(uint8_t aes_key[UNIFYING_AES_BLOCK_LEN],
                                  const uint8_t proto_aes_key[UNIFYING_AES_BLOCK_LEN]);

#ifdef __cplusplus
}
#endif

#endif
