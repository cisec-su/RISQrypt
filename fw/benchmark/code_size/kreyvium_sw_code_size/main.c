#include <stdint.h>
#include <stddef.h>
#include "params.h"
#include "kreyvium_soft.h"
#ifdef MASKING_EN
#include "masked_kreyvium_soft.h"
#endif

#define TEST_LEN 16

// used: keeps the encryption from being optimized out
static uint32_t ciphertext[TEST_LEN] __attribute__((used));


void test() {
    uint32_t key[KREYVIUM_KEY_WORDS];
    uint32_t iv[KREYVIUM_IV_WORDS];
    uint32_t plaintext[TEST_LEN];
    size_t i;

    for (i = 0; i < KREYVIUM_KEY_WORDS; i++) {
        key[i] = 1;
        iv[i] = 1;
    }
    (void) plaintext;

#ifdef MASKING_EN
    masked_kreyvium_soft_encrypt(ciphertext, plaintext, TEST_LEN, key, iv);
#else
    kreyvium_soft_encrypt(ciphertext, plaintext, TEST_LEN, key, iv);
#endif
}


int main() {
    test();
}
