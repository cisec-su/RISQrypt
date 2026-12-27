#ifndef PARAMS_H
#define PARAMS_H

#include <stdint.h>

#define KREYVIUM_KEY_WORDS     4
#define KREYVIUM_IV_WORDS      4
#define KREYVIUM_INIT_ROUNDS   1152
#define KREYVIUM_INIT_STEPS    (KREYVIUM_INIT_ROUNDS / 32)

#define MASKING_N 2

typedef struct {
    uint32_t a[3];                       // s1   .. s93
    uint32_t b[3];                       // s94  .. s177
    uint32_t c[4];                       // s178 .. s288
    uint32_t key[KREYVIUM_KEY_WORDS];    // K*
    uint32_t iv[KREYVIUM_IV_WORDS];      // IV*
} kreyvium_state;

#endif
