#include <stdint.h>
#include <stddef.h>
#include "params.h"
#include "x2x.h"
#include "masked_kreyvium.h"

/**
 * @brief Mask the key into two Boolean shares
 * @description Reads fresh random words from the x2x PRNG, key_1 = random and key_0 = key ^ key_1.
 *              Sets the x2x modulus to 2^32 to get full 32-bit words. x2x_seed() must be called
 *              before
 * @param key_0 pointer to output key share 0
 * @param key_1 pointer to output key share 1
 * @param key pointer to unmasked key
 * @return void
 */
void masked_kreyvium_mask_key(uint32_t *key_0, uint32_t *key_1, const uint32_t *key) {
    uint32_t rnd[KREYVIUM_BLOCK_WORDS];
    size_t i;

    x2x_set_modulus(0xffffffff, 0, X2X_MODULUS_POW2, X2X_DUAL_MODE_DIS, X2X_REJ_SAMPLE_DIS);
    x2x_prng_read(rnd, KREYVIUM_BLOCK_WORDS);

    for (i = 0; i < KREYVIUM_KEY_WORDS; i++) {
        key_1[i] = rnd[i];
        key_0[i] = key[i] ^ rnd[i];
    }
}
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

/**
 * @brief Masked Kreyvium encryption (HW accelerated)
 * @description Same result as kreyvium_encrypt(), with key, cipher state and keystream kept as two
 *              Boolean shares. The key is masked at the start, the plaintext is added to share 0 and
 *              only the ciphertext is unmasked
 * @param ciphertext pointer to output buffer, may be the same as plaintext
 * @param plaintext pointer to input buffer
 * @param len number of 32-bit words
 * @param key pointer to unmasked 128-bit key, first bit in the MSB of key[0]
 * @param iv pointer to 128-bit IV, first bit in the MSB of iv[0]
 * @return void
 */
void masked_kreyvium_encrypt(uint32_t *ciphertext, const uint32_t *plaintext, size_t len, const uint32_t *key, const uint32_t *iv) {
    uint32_t key_0[KREYVIUM_KEY_WORDS];
    uint32_t key_1[KREYVIUM_KEY_WORDS];
    uint32_t share_0[KREYVIUM_BUF_WORDS];
    uint32_t share_1[KREYVIUM_BUF_WORDS];
    uint32_t last_in[KREYVIUM_BLOCK_WORDS];
    size_t i, j, n;

    masked_kreyvium_mask_key(key_0, key_1, key);
    x2x_kreyvium_init(key_0, key_1, iv);

    for (i = 0; i < len; i += n) {
        n = len - i;
        if (n >= KREYVIUM_BLOCK_WORDS) {
            n = (n > KREYVIUM_BUF_WORDS) ? KREYVIUM_BUF_WORDS : n - (n % KREYVIUM_BLOCK_WORDS);
            for (j = 0; j < n; j++) {
                share_1[j] = 0;
            }
            x2x_kreyvium(share_0, share_1, (uint32_t *)(plaintext + i), share_1, n);
        } else {
            for (j = 0; j < KREYVIUM_BLOCK_WORDS; j++) {
                last_in[j] = (j < n) ? plaintext[i + j] : 0;
                share_1[j] = 0;
            }
            x2x_kreyvium(share_0, share_1, last_in, share_1, KREYVIUM_BLOCK_WORDS);
        }

        for (j = 0; j < n; j++) {
            ciphertext[i + j] = share_0[j] ^ share_1[j];
        }
    }
}
