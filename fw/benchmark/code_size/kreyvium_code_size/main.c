#include <stdint.h>
#include "kreyvium.h"
#include "params.h"
#ifdef MASKING_EN
#include "x2x.h"
#include "masked_kreyvium.h"
#endif

#define TEST_LEN 16

// used: keeps the encryption from being optimized out
static uint32_t ciphertext[TEST_LEN] __attribute__((used));


void test() {
    uint32_t key[KREYVIUM_KEY_WORDS];
    uint32_t iv[KREYVIUM_IV_WORDS];
    uint32_t plaintext[TEST_LEN];

    kreyvium_key_gen(key, iv);
    (void) plaintext;

#ifdef MASKING_EN
    masked_kreyvium_encrypt(ciphertext, plaintext, TEST_LEN, key, iv);
#else
    kreyvium_encrypt(ciphertext, plaintext, TEST_LEN, key, iv);
#endif
}


int main() {
#ifdef MASKING_EN
    uint32_t seed[2] = {1, 1};
    x2x_seed(seed);
#endif
    test();
}
