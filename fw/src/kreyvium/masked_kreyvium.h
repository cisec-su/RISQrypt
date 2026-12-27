#ifndef MASKED_KREYVIUM_H
#define MASKED_KREYVIUM_H

#include <stdint.h>
#include <stddef.h>
#include "params.h"

void masked_kreyvium_mask_key(uint32_t *key_0, uint32_t *key_1, const uint32_t *key);
void masked_kreyvium_encrypt(uint32_t *ciphertext, const uint32_t *plaintext, size_t len, const uint32_t *key, const uint32_t *iv);

#endif
