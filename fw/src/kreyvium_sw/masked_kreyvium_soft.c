#include <stdint.h>
#include <stddef.h>
#include "params.h"
#include "kreyvium_soft.h"
#include "masked_kreyvium_soft.h"

/* RNG counter for the masks */
static uint32_t g_masked_kreyvium_rng_ctr = 1u;

/**
 * @brief Masked two-share AND (pure software)
 * @description Computes c = a & b as c0 = a0*b0 ^ (a0*b1 ^ r) and c1 = a1*b1 ^ (a1*b0 ^ r)
 * @param c output shares
 * @param a0 share 0 of the first input
 * @param a1 share 1 of the first input
 * @param b0 share 0 of the second input
 * @param b1 share 1 of the second input
 * @param r fresh random word
 * @return void
 */
static inline void masked_and(uint32_t c[MASKING_N], uint32_t a0, uint32_t a1, uint32_t b0, uint32_t b1, uint32_t r) {
    uint32_t t0, t1;

    t0 = (a0 & b1) ^ r;
    t1 = (a1 & b0) ^ r;

    c[0] = t0 ^ (a0 & b0);
    c[1] = t1 ^ (a1 & b1);
}

/**
 * @brief Run 32 masked Kreyvium rounds at once (pure software)
 * @description Same as the unmasked step, with the linear part computed on each share and the three
 *              AND gates computed with masked_and(). The IV is public and only present in share 0
 * @param state pointer to masked cipher state
 * @param z output shares of 32 keystream bits, first bit in the MSB
 * @return void
 */
static inline void masked_kreyvium_soft_step(masked_kreyvium_state *state, uint32_t z[MASKING_N]) {
    kreyvium_state *s0 = &state->share[0];
    kreyvium_state *s1 = &state->share[1];
    kreyvium_state *s;
    uint32_t and1[MASKING_N], and2[MASKING_N], and3[MASKING_N];
    uint32_t r[3];
    uint32_t t1, t2, t3;
    uint32_t k, v;
    size_t j;

    kreyvium_soft_generate(&state->rng, r, 3);

    masked_and(and1, TAP(s0->a, 2, 91), TAP(s1->a, 2, 91), TAP(s0->a, 2, 92), TAP(s1->a, 2, 92), r[0]);
    masked_and(and2, TAP(s0->b, 2, 82), TAP(s1->b, 2, 82), TAP(s0->b, 2, 83), TAP(s1->b, 2, 83), r[1]);
    masked_and(and3, TAP(s0->c, 3, 109), TAP(s1->c, 3, 109), TAP(s0->c, 3, 110), TAP(s1->c, 3, 110), r[2]);

    for (j = 0; j < MASKING_N; j++) {
        s = &state->share[j];
        k = s->key[0];
        v = s->iv[0];

        t1 = TAP(s->a, 2, 66) ^ TAP(s->a, 2, 93);
        t2 = TAP(s->b, 2, 69) ^ TAP(s->b, 2, 84);
        t3 = TAP(s->c, 2, 66) ^ TAP(s->c, 3, 111) ^ k;
        z[j] = t1 ^ t2 ^ t3;

        t1 ^= and1[j] ^ TAP(s->b, 2, 78) ^ v;
        t2 ^= and2[j] ^ TAP(s->c, 2, 87);
        t3 ^= and3[j] ^ TAP(s->a, 2, 69);

        s->a[2] = s->a[1];
        s->a[1] = s->a[0];
        s->a[0] = t3;

        s->b[2] = s->b[1];
        s->b[1] = s->b[0];
        s->b[0] = t1;

        s->c[3] = s->c[2];
        s->c[2] = s->c[1];
        s->c[1] = s->c[0];
        s->c[0] = t2;

        s->key[0] = s->key[1];
        s->key[1] = s->key[2];
        s->key[2] = s->key[3];
        s->key[3] = k;

        s->iv[0] = s->iv[1];
        s->iv[1] = s->iv[2];
        s->iv[2] = s->iv[3];
        s->iv[3] = v;
    }
}
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

/**
 * @brief Mask the key, load key and IV, then run the initialization rounds (pure software)
 * @description The masks come from an unmasked Kreyvium instance with a fixed key and an incrementing
 *              global counter as IV, i.e. a deterministic PRNG
 * @param state pointer to masked cipher state
 * @param key unmasked 128-bit key, first bit in the MSB of key[0]
 * @param iv 128-bit IV, first bit in the MSB of iv[0]
 * @return void
 */
void masked_kreyvium_soft_init(masked_kreyvium_state *state, const uint32_t *key, const uint32_t *iv) {
    const uint32_t rng_key[KREYVIUM_KEY_WORDS] = {0x01234567, 0x89abcdef, 0x01234567, 0x89abcdef};
    const uint32_t rng_iv[KREYVIUM_IV_WORDS] = {0, 0, 0, g_masked_kreyvium_rng_ctr++};
    const uint32_t zero[KREYVIUM_IV_WORDS] = {0, 0, 0, 0};
    uint32_t key_0[KREYVIUM_KEY_WORDS];
    uint32_t key_1[KREYVIUM_KEY_WORDS];
    uint32_t z[MASKING_N];
    size_t i;

    kreyvium_soft_init(&state->rng, rng_key, rng_iv);
    kreyvium_soft_generate(&state->rng, key_1, KREYVIUM_KEY_WORDS);

    for (i = 0; i < KREYVIUM_KEY_WORDS; i++) {
        key_0[i] = key[i] ^ key_1[i];
    }

    kreyvium_soft_load(&state->share[0], key_0, iv);
    kreyvium_soft_load(&state->share[1], key_1, zero);

    // the constants are public, share 1 is zero
    for (i = 0; i < 4; i++) {
        state->share[1].c[i] = 0;
    }

    for (i = 0; i < KREYVIUM_INIT_STEPS; i++) {
        masked_kreyvium_soft_step(state, z);
    }
}

/**
 * @brief Generate the shares of the next keystream words (pure software)
 * @param state pointer to masked cipher state
 * @param dst_0 output buffer for share 0
 * @param dst_1 output buffer for share 1
 * @param len number of 32-bit keystream words
 * @return void
 */
void masked_kreyvium_soft_generate(masked_kreyvium_state *state, uint32_t *dst_0, uint32_t *dst_1, size_t len) {
    uint32_t z[MASKING_N];
    size_t i;

    for (i = 0; i < len; i++) {
        masked_kreyvium_soft_step(state, z);
        dst_0[i] = z[0];
        dst_1[i] = z[1];
    }
}
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

/**
 * @brief Masked Kreyvium encryption (pure software)
 * @description Same result as kreyvium_soft_encrypt(), with key, cipher state and keystream kept as
 *              two Boolean shares. The plaintext is added to share 0 and only the ciphertext is
 *              unmasked
 * @param ciphertext output buffer, may be the same as plaintext
 * @param plaintext input buffer
 * @param len number of 32-bit words
 * @param key unmasked 128-bit key, first bit in the MSB of key[0]
 * @param iv 128-bit IV, first bit in the MSB of iv[0]
 * @return void
 */
void masked_kreyvium_soft_encrypt(uint32_t *ciphertext, const uint32_t *plaintext, size_t len, const uint32_t *key, const uint32_t *iv) {
    masked_kreyvium_state state;
    uint32_t z0, z1;
    size_t i;

    masked_kreyvium_soft_init(&state, key, iv);

    for (i = 0; i < len; i++) {
        masked_kreyvium_soft_generate(&state, &z0, &z1, 1);
        z0 ^= plaintext[i];
        ciphertext[i] = z0 ^ z1;
    }
}
