#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct
{
  uint8_t h[32];
  uint8_t ck[32];
  uint8_t local_static_private[32];
  uint8_t local_static_public[32];
  uint8_t local_ephemeral_private[32];
  uint8_t local_ephemeral_public[32];
  uint8_t remote_static_public[32];
  uint8_t tx_key[32];
  uint8_t rx_key[32];
  uint64_t tx_nonce;
  uint64_t rx_nonce;
  bool handshake_complete;
} ml_noise_state_t;
/* Inputs are 32 bytes each. Supply fresh cryptographic randomness for ephemeral
 * on every connection. The caller owns and clears the session after use. */
void ml_noise_init(ml_noise_state_t* state,
                   const uint8_t* local_private,
                   const uint8_t* local_public,
                   const uint8_t* remote_public,
                   const uint8_t ephemeral[32]);
/* out must have room for 101 bytes. */
int ml_noise_write_msg1(ml_noise_state_t* state, uint8_t* out, size_t* out_len);
int ml_noise_read_msg2(ml_noise_state_t* state, const uint8_t* msg, size_t len);
