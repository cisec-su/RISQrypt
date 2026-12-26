#ifndef KREYVIUM_SOFT_H
#define KREYVIUM_SOFT_H

#include <stdint.h>
#include <stddef.h>
#include "params.h"

void kreyvium_soft_init(kreyvium_state *state, const uint32_t key[KREYVIUM_KEY_WORDS], const uint32_t iv[KREYVIUM_IV_WORDS]);
void kreyvium_soft_generate(kreyvium_state *state, uint32_t *dst, size_t len);
#endif
