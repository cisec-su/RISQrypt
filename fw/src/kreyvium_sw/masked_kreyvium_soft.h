#ifndef MASKED_KREYVIUM_SOFT_H
#define MASKED_KREYVIUM_SOFT_H

#include <stdint.h>
#include <stddef.h>
#include "params.h"

typedef struct {
    kreyvium_state share[MASKING_N];
    kreyvium_state rng;                  // mask generator
} masked_kreyvium_state;

/* Masked Kreyvium cipher (software) */
void masked_kreyvium_soft_init(masked_kreyvium_state *state, const uint32_t *key, const uint32_t *iv);
void masked_kreyvium_soft_generate(masked_kreyvium_state *state, uint32_t *dst_0, uint32_t *dst_1, size_t len);
void masked_kreyvium_soft_encrypt(uint32_t *ciphertext, const uint32_t *plaintext, size_t len, const uint32_t *key, const uint32_t *iv);

#endif
