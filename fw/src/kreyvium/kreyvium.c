#include <stdint.h>
#include <stddef.h>
#include "kreyvium.h"

/**
 * @brief Kreyvium stream cipher (unmasked, HW accelerated)
 * @description output = message ^ keystream(key, iv). The same call encrypts and decrypts.
 *              An IV must never be reused with the same key for different messages
 * @param output output buffer, may be the same as message
 * @param message input buffer
 * @param len number of 32-bit words
 * @param key 128-bit key, first bit in the MSB of key[0]
 * @param iv 128-bit IV, first bit in the MSB of iv[0]
 * @return 0 on success, -1 if the accelerator is not ready
 */
int kreyvium(uint32_t *output, const uint32_t *message, size_t len, const uint32_t key[KREYVIUM_KEY_WORDS], const uint32_t iv[KREYVIUM_IV_WORDS]) {
    uint32_t ks[KREYVIUM_BLOCK_WORDS];
    size_t i, j, n;

    if (kreyvium_acc_init(key, iv)) {
        return -1;
    }

    for (i = 0; i < len; i += n) {
        n = len - i;
        if (n > KREYVIUM_BLOCK_WORDS) {
            n = KREYVIUM_BLOCK_WORDS;
        }

        if (kreyvium_acc_generate(ks, n)) {
            return -1;
        }

        for (j = 0; j < n; j++) {
            output[i + j] = message[i + j] ^ ks[j];
        }
    }

    return 0;
}
