#include <stdint.h>
#include <stddef.h>
#include "params.h"
#include "kreyvium_soft.h"

/**
 * @brief Reverse the bit order of a 32-bit word
 * @param x input word
 * @return bit-reversed word
 */
static uint32_t bit_reverse(uint32_t x) {
    x = ((x >> 1) & 0x55555555) | ((x & 0x55555555) << 1);
    x = ((x >> 2) & 0x33333333) | ((x & 0x33333333) << 2);
    x = ((x >> 4) & 0x0F0F0F0F) | ((x & 0x0F0F0F0F) << 4);
    x = ((x >> 8) & 0x00FF00FF) | ((x & 0x00FF00FF) << 8);
    return (x >> 16) | (x << 16);
}

/**
 * @brief Run 32 Kreyvium rounds at once (pure software)
 * @description All taps are at least 66 rounds old, so 32 rounds are computed in parallel on words.
 *              Word 0 of each register holds the newest 32 bits, with the oldest bit in the MSB
 * @param state pointer to cipher state
 * @return 32 keystream bits, first bit in the MSB
 */
static inline uint32_t kreyvium_soft_step(kreyvium_state *state) {
    uint32_t *a = state->a;
    uint32_t *b = state->b;
    uint32_t *c = state->c;
    uint32_t t1, t2, t3, z;
    uint32_t k, v;

    k = state->key[0];
    v = state->iv[0];

    t1 = TAP(a, 2, 66) ^ TAP(a, 2, 93);
    t2 = TAP(b, 2, 69) ^ TAP(b, 2, 84);
    t3 = TAP(c, 2, 66) ^ TAP(c, 3, 111) ^ k;
    z = t1 ^ t2 ^ t3;

    t1 ^= (TAP(a, 2, 91) & TAP(a, 2, 92)) ^ TAP(b, 2, 78) ^ v;
    t2 ^= (TAP(b, 2, 82) & TAP(b, 2, 83)) ^ TAP(c, 2, 87);
    t3 ^= (TAP(c, 3, 109) & TAP(c, 3, 110)) ^ TAP(a, 2, 69);

    a[2] = a[1];
    a[1] = a[0];
    a[0] = t3;

    b[2] = b[1];
    b[1] = b[0];
    b[0] = t1;

    c[3] = c[2];
    c[2] = c[1];
    c[1] = c[0];
    c[0] = t2;

    state->key[0] = state->key[1];
    state->key[1] = state->key[2];
    state->key[2] = state->key[3];
    state->key[3] = k;

    state->iv[0] = state->iv[1];
    state->iv[1] = state->iv[2];
    state->iv[2] = state->iv[3];
    state->iv[3] = v;

    return z;
}

/**
 * @brief Load key and IV into the cipher state (pure software)
 * @param state pointer to cipher state
 * @param key 128-bit key, first bit in the MSB of key[0]
 * @param iv 128-bit IV, first bit in the MSB of iv[0]
 * @return void
 */
void kreyvium_soft_load(kreyvium_state *state, const uint32_t key[KREYVIUM_KEY_WORDS], const uint32_t iv[KREYVIUM_IV_WORDS]) {
    size_t i;

    for (i = 0; i < 3; i++) {
        state->a[i] = bit_reverse(key[i]);
        state->b[i] = bit_reverse(iv[i]);
    }

    // IV84..IV127, 66 ones and a zero
    state->c[0] = bit_reverse((iv[2] << 20) | (iv[3] >> 12));
    state->c[1] = bit_reverse((iv[3] << 20) | 0x000FFFFF);
    state->c[2] = 0xFFFFFFFF;
    state->c[3] = 0x00003FFF;

    for (i = 0; i < 4; i++) {
        state->key[i] = key[i];
        state->iv[i] = iv[i];
    }
}

/**
 * @brief Load key and IV, then run the 1152 initialization rounds (pure software)
 * @param state pointer to cipher state
 * @param key 128-bit key, first bit in the MSB of key[0]
 * @param iv 128-bit IV, first bit in the MSB of iv[0]
 * @return void
 */
void kreyvium_soft_init(kreyvium_state *state, const uint32_t key[KREYVIUM_KEY_WORDS], const uint32_t iv[KREYVIUM_IV_WORDS]) {
    size_t i;

    kreyvium_soft_load(state, key, iv);

    for (i = 0; i < KREYVIUM_INIT_STEPS; i++) {
        kreyvium_soft_step(state);
    }
}

/**
 * @brief Generate the next keystream words (pure software)
 * @param state pointer to cipher state
 * @param dst output buffer
 * @param len number of 32-bit keystream words
 * @return void
 */
void kreyvium_soft_generate(kreyvium_state *state, uint32_t *dst, size_t len) {
    size_t i;

    for (i = 0; i < len; i++) {
        dst[i] = kreyvium_soft_step(state);
    }
}

/**
 * @brief Kreyvium encryption (pure software)
 * @description Computes ciphertext = plaintext ^ keystream(key, iv). The same call decrypts. An IV
 *              must not be reused with the same key
 * @param ciphertext output buffer, may be the same as plaintext
 * @param plaintext input buffer
 * @param len number of 32-bit words
 * @param key 128-bit key, first bit in the MSB of key[0]
 * @param iv 128-bit IV, first bit in the MSB of iv[0]
 * @return void
 */
void kreyvium_soft_encrypt(uint32_t *ciphertext, const uint32_t *plaintext, size_t len, const uint32_t *key, const uint32_t *iv) {
    kreyvium_state state;
    size_t i;

    kreyvium_soft_init(&state, key, iv);

    for (i = 0; i < len; i++) {
        ciphertext[i] = plaintext[i] ^ kreyvium_soft_step(&state);
    }
}
