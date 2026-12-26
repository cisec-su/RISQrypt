#ifndef KREYVIUM_H
#define KREYVIUM_H

#include <stdint.h>
#include <stddef.h>
#include "params.h"
#include "kreyvium_acc.h"

int kreyvium(uint32_t *output, const uint32_t *message, size_t len, const uint32_t key[KREYVIUM_KEY_WORDS], const uint32_t iv[KREYVIUM_IV_WORDS]);

#endif
