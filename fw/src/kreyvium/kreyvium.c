#include <stdint.h>
#include <stddef.h>
#include "params.h"
#include "x2x.h"
#include "kreyvium.h"

/**
 * @brief Kreyvium encryption (unmasked, HW accelerated)
 * @description Computes ciphertext = plaintext ^ keystream(key, iv) with the x2x unit. The same call
 *              decrypts. Full blocks are processed in place by the DMA, the last partial block goes
 *              through a padded buffer. An IV must not be reused with the same key
 * @param ciphertext pointer to output buffer, may be the same as plaintext
 * @param plaintext pointer to input buffer
 * @param len number of 32-bit words
 * @param key pointer to 128-bit key, first bit in the MSB of key[0]
 * @param iv pointer to 128-bit IV, first bit in the MSB of iv[0]
 * @return void
 */
void kreyvium_encrypt(uint32_t *ciphertext, const uint32_t *plaintext, size_t len, const uint32_t *key, const uint32_t *iv) {
    uint32_t share_1[KREYVIUM_BUF_WORDS];
    uint32_t last_in[KREYVIUM_BLOCK_WORDS];
    uint32_t last_out[KREYVIUM_BLOCK_WORDS];
    size_t i, j, n;

    x2x_kreyvium_unmasked_init(key, iv);

    for (i = 0; i + KREYVIUM_BLOCK_WORDS <= len; i += n) {
        n = len - i;
        n = (n > KREYVIUM_BUF_WORDS) ? KREYVIUM_BUF_WORDS : n - (n % KREYVIUM_BLOCK_WORDS);
        x2x_kreyvium_unmasked(ciphertext + i, share_1, (uint32_t *)(plaintext + i), n);
    }

    if (i < len) {
        for (j = 0; j < KREYVIUM_BLOCK_WORDS; j++) {
            last_in[j] = (i + j < len) ? plaintext[i + j] : 0;
        }
        x2x_kreyvium_unmasked(last_out, share_1, last_in, KREYVIUM_BLOCK_WORDS);
        for (j = 0; i + j < len; j++) {
            ciphertext[i + j] = last_out[j];
        }
    }
}
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
