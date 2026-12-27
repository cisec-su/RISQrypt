#ifndef KREYVIUM_SOFT_H
#define KREYVIUM_SOFT_H

#include <stdint.h>
#include <stddef.h>
#include "params.h"

/* 32 consecutive bits of a register starting from its i-th bit, 32 * k < i < 32 * (k + 1) */
#define TAP(r, k, i) (((r)[k] << (32 * ((k) + 1) - (i))) | ((r)[(k) - 1] >> ((i) - 32 * (k))))

void kreyvium_soft_load(kreyvium_state *state, const uint32_t key[KREYVIUM_KEY_WORDS], const uint32_t iv[KREYVIUM_IV_WORDS]);
void kreyvium_soft_init(kreyvium_state *state, const uint32_t key[KREYVIUM_KEY_WORDS], const uint32_t iv[KREYVIUM_IV_WORDS]);
void kreyvium_soft_generate(kreyvium_state *state, uint32_t *dst, size_t len);
void kreyvium_soft_encrypt(uint32_t *ciphertext, const uint32_t *plaintext, size_t len, const uint32_t *key, const uint32_t *iv);

#endif
