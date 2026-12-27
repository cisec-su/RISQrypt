#ifndef KREYVIUM_H
#define KREYVIUM_H

#include <stdint.h>
#include <stddef.h>
#include "params.h"

void kreyvium_encrypt(uint32_t *ciphertext, const uint32_t *plaintext, size_t len, const uint32_t *key, const uint32_t *iv);

#endif
