#include <stdint.h>
#include <stddef.h>
#include "params.h"
#include "rubato_soft.h"
#include "poly_soft.h"
#include "fips202.h"

/**
 * @brief Rubato Feistel S-box layer (pure software)
 * @description Computes B[0] = A[0] and B[i] = (A[i] + A[i-1]^2) mod Q. The previous input
 *              coefficient is kept in a register, so B may alias A
 * @param B pointer to output polynomial
 * @param A pointer to input polynomial, coefficients in [0, Q)
 * @return void
 */
void rubato_soft_sbox_feistel(poly *B, const poly *A) {
    size_t el;
    uint32_t sq_reduced;
    uint32_t prev;
    uint32_t cur;

    prev = (uint32_t)A->coeffs[0];
    B->coeffs[0] = (int32_t)prev;
    for (el = 1; el < N; el++) {
        cur = (uint32_t)A->coeffs[el];
        sq_reduced = MOD_Q_MULT(prev, prev);
        B->coeffs[el] = (sq_reduced + cur) % Q;
        prev = cur;
    }
}

/**
 * @brief Rubato linear layer A = M * B * M^T over Z_Q (pure software)
 * @description B is read as a V x V matrix and M is the V x V circulant matrix of LINEAR_COEFFS.
 *              The first pass computes M * B column by column, the second multiplies the result by
 *              M^T row by row. Intermediate sums are kept in 64 bits and reduced mod Q once at the
 *              end. A may alias B
 * @param A pointer to output polynomial
 * @param B pointer to input polynomial, coefficients in [0, Q)
 * @return void
 */
void rubato_soft_linear_layer(poly *A, const poly *B) {
    static const uint32_t lin_coeffs[] = LINEAR_COEFFS;
    const size_t v = V;
    const size_t coeff_count = LINEAR_COEFFS_COUNT;
    size_t row, col, i;
    size_t src_row, src_col;
    uint64_t acc;
    uint64_t mixed_raw[N];

    for (row = 0; row < v; row++) {
        for (col = 0; col < v; col++) {
            acc = 0;
            src_row = row;
            for (i = 0; i < coeff_count; i++) {
                acc += (uint64_t)lin_coeffs[i] * (uint32_t)B->coeffs[src_row * v + col];
                src_row++;
                if (src_row == v) {
                    src_row = 0;
                }
            }
            mixed_raw[row * v + col] = acc;
        }
    }

    for (row = 0; row < v; row++) {
        for (col = 0; col < v; col++) {
            acc = 0;
            src_col = col;
            for (i = 0; i < coeff_count; i++) {
                acc += (uint64_t)lin_coeffs[i] * mixed_raw[row * v + src_col];
                src_col++;
                if (src_col == v) {
                    src_col = 0;
                }
            }
            A->coeffs[row * v + col] = (int32_t)(acc % (uint64_t)Q);
        }
    }
}

/**
 * @brief Sample all RUBATO_R + 1 round-constant polynomials from one XOF stream
 * @description Absorbs nonce || block_ctr (16 bytes, little-endian) into SHAKE128 or SHAKE256
 *              (XOF_*), squeezes rate blocks and reads them as little-endian 32-bit words, masked
 *              with MODULUS_BIT_MASK and accepted if smaller than Q, until RUBATO_XOF_ELEM_COUNT =
 *              (RUBATO_R + 1) * N coefficients are filled. Unlike the hardware version
 *              (poly_uniform with one stream per round), all rounds share one stream, so the round
 *              constants differ from the hardware ones
 * @param coeffs output array of RUBATO_R + 1 polynomials, coefficients in [0, Q)
 * @param nonce 64-bit nonce
 * @param block_ctr 64-bit block counter
 * @return void
 */
void rubato_soft_sampling(poly coeffs[RUBATO_R + 1], uint64_t nonce, uint64_t block_ctr) {
    uint8_t seed[16];
    uint8_t buf[XOF_RATE_BYTES];
    keccak_state state;
    size_t k, accepted, pos;
    size_t r;
    size_t idx;
    uint32_t elem;

    for (r = 0; r < (size_t)(RUBATO_R + 1); r++) {
        for (k = 0; k < N; k++) {
            coeffs[r].coeffs[k] = 0;
        }
    }

    for (k = 0; k < 8; k++) {
        seed[k] = (uint8_t)((nonce >> (8 * k)) & 0xFF);
        seed[8 + k] = (uint8_t)((block_ctr >> (8 * k)) & 0xFF);
    }

#if defined(XOF_SHAKE128)
    shake128_absorb(&state, seed, 16);
#elif defined(XOF_SHAKE256)
    shake256_absorb(&state, seed, 16);
#endif

    accepted = 0;
    while (accepted < RUBATO_XOF_ELEM_COUNT) {
#if defined(XOF_SHAKE128)
        shake128_squeezeblocks(buf, 1, &state);
#elif defined(XOF_SHAKE256)
        shake256_squeezeblocks(buf, 1, &state);
#endif
        pos = 0;
        while (accepted < RUBATO_XOF_ELEM_COUNT && pos + 4 <= XOF_RATE_BYTES) {
            elem = (uint32_t)buf[pos + 0]
                 | ((uint32_t)buf[pos + 1] << 8)
                 | ((uint32_t)buf[pos + 2] << 16)
                 | ((uint32_t)buf[pos + 3] << 24);
            pos += 4;
            elem &= MODULUS_BIT_MASK;
            if (elem < (uint32_t)Q) {
                r = accepted / N;
                idx = accepted % N;
                coeffs[r].coeffs[idx] = (int32_t)elem;
                accepted++;
            }
        }
    }

    // print_string("\n=== COEFFICIENTS ===\n");
    // for (r = 0; r < (size_t)(RUBATO_R + 1); r++) {
    //     for (k = 0; k < N; k++) {
    //         print_u32((uint32_t)coeffs[r].coeffs[k]);
    //         print_string(" ");
    //     }
    //     print_string("\n");
    // }
    // print_string("\n");

}  

/**
 * @brief Sample one polynomial uniformly modulo Q from SHAKE with rejection sampling
 * @description Same sampling as rubato_soft_sampling() for a single polynomial, seeded with nonce
 *              || block_ctr. The masked software code uses it as a deterministic PRNG for masks
 *              (fixed nonce, incrementing counter)
 * @param p pointer to output polynomial, coefficients in [0, Q)
 * @param nonce 64-bit nonce
 * @param block_ctr 64-bit block counter
 * @return void
 */
void rubato_soft_poly_uniform(poly *p, uint64_t nonce, uint64_t block_ctr) {
    uint8_t seed[16];
    uint8_t buf[XOF_RATE_BYTES];
    keccak_state state;
    size_t k, offset, pos;
    uint32_t elem;

    for (k = 0; k < 8; k++) {
        seed[k] = (uint8_t)((nonce >> (8 * k)) & 0xFF);
        seed[8 + k] = (uint8_t)((block_ctr >> (8 * k)) & 0xFF);
    }

#if defined(XOF_SHAKE128)
    shake128_absorb(&state, seed, 16);
#elif defined(XOF_SHAKE256)
    shake256_absorb(&state, seed, 16);
#endif

    offset = 0;
    while (offset < N) {
#if defined(XOF_SHAKE128)
        shake128_squeezeblocks(buf, 1, &state);
#elif defined(XOF_SHAKE256)
        shake256_squeezeblocks(buf, 1, &state);
#endif
        pos = 0;
        while (offset < N && pos + 4 <= XOF_RATE_BYTES) {
            elem = (uint32_t)buf[pos + 0]
                 | ((uint32_t)buf[pos + 1] << 8)
                 | ((uint32_t)buf[pos + 2] << 16)
                 | ((uint32_t)buf[pos + 3] << 24);
            pos += 4;
            elem &= MODULUS_BIT_MASK;
            if (elem < (uint32_t)Q) {
                p->coeffs[offset++] = (int32_t)elem;
            }
        }
    }
}

/**
 * @brief Samples a RUBATO noise polynomial from a discrete Gaussian (CDT sampling).
 * @description Scalar version of gen_noise_b16/b36/b64 of the Rubato AVX2 reference.
 *              Each coefficient consumes one little-endian 32-bit XOF word: bit 0 is
 *              the sign, the upper 31 bits u are compared against every NOISE_CDT
 *              entry, and |e| = #{i : NOISE_CDT[i] < u}. The comparison is the
 *              branch-free (cdt - u) >> 31, so the run time does not depend on u.
 *              The signed value +-|e| is then lifted branch-free to its canonical
 *              representative (-e -> Q - e), so the output can be masked and added
 *              directly by the [0, Q) masked/poly routines.
 * @param e Output noise polynomial, coefficients in canonical form [0, Q).
 * @param nonce Nonce value for stream seed.
 * @param block_ctr Block counter for stream seed.
 * @param poly_ctr XOF domain separator.
 * @return void
 */
void rubato_soft_getnoise(poly *e, uint64_t nonce, uint64_t block_ctr, uint8_t poly_ctr) {
    static const uint32_t cdt[NOISE_CDT_LEN] = NOISE_CDT;
    uint8_t seed[17];
    uint8_t buf[NOISE_CDT_BLOCKS * XOF_RATE_BYTES];
    keccak_state state;
    size_t i, k;
    uint32_t u, sign, mag;

    for (i = 0; i < 8; i++) {
        seed[i] = (uint8_t)((nonce >> (8 * i)) & 0xFF);
        seed[8 + i] = (uint8_t)((block_ctr >> (8 * i)) & 0xFF);
    }
    seed[16] = poly_ctr;

#if defined(XOF_SHAKE128)
    shake128_absorb(&state, seed, sizeof(seed));
    shake128_squeezeblocks(buf, NOISE_CDT_BLOCKS, &state);
#elif defined(XOF_SHAKE256)
    shake256_absorb(&state, seed, sizeof(seed));
    shake256_squeezeblocks(buf, NOISE_CDT_BLOCKS, &state);
#endif

    for (k = 0; k < N; k++) {
        u = (uint32_t)buf[4 * k + 0]
          | ((uint32_t)buf[4 * k + 1] << 8)
          | ((uint32_t)buf[4 * k + 2] << 16)
          | ((uint32_t)buf[4 * k + 3] << 24);
        sign = u & 1u;
        u >>= 1;

        mag = 0;
        /* scan the whole table: fixed trip count, no data-dependent branch */
        for (i = 0; i < NOISE_CDT_LEN; i++) {
            mag += (cdt[i] - u) >> 31;
        }
        /* conditional negation: sign ? -mag : mag, then branch-free lift
           [-q,0) -> [0,q) (the sign is secret, so no branch) */
        int32_t v = (int32_t)((mag ^ (0u - sign)) + sign);
        e->coeffs[k] = v + (Q & (v >> 31));
    }
}

/**
 * @brief Encrypt one Rubato block (pure software)
 * @description Runs RUBATO_R rounds of (add-round-key, linear layer, Feistel S-box), a final linear
 *              layer and add-round-key to obtain the keystream, then computes c = keystream + noise
 *              + plaintext (mod Q) over all N coefficients. The round constants come from
 *              rubato_soft_sampling() and the noise from rubato_soft_getnoise(). Truncation to
 *              RUBATO_OUTPUTSIZE is left to the caller
 * @param ciphertext pointer to output polynomial, all N coefficients in [0, Q)
 * @param plaintext pointer to input plaintext polynomial, coefficients in [0, Q)
 * @param key pointer to secret key polynomial, coefficients in [0, Q)
 * @param nonce 64-bit nonce
 * @param block_ctr 64-bit block counter
 * @return void
 */
void rubato_soft_encrypt(poly *ciphertext, const poly *plaintext, const poly *key, uint64_t nonce, uint64_t block_ctr) {
    poly coeffs[RUBATO_R + 1];
    poly state;
    size_t r;
    size_t i;
    poly keystream;
    poly noise;

    rubato_soft_sampling(coeffs, nonce, block_ctr);

    for (i = 0; i < N; i++) {
        state.coeffs[i] = (int32_t)(i + 1);
    }

    for (r = 0; r < (size_t)RUBATO_R; r++) {
        poly_soft_mult_add(&state, &coeffs[r], key, &state);
        rubato_soft_linear_layer(&state, &state);
        rubato_soft_sbox_feistel(&state, &state);
    }

    rubato_soft_linear_layer(&state, &state);
    poly_soft_mult_add(&keystream, &coeffs[RUBATO_R], key, &state);
    rubato_soft_getnoise(&noise, nonce, block_ctr, RUBATO_R + 1);
    poly_soft_pointwise_add(ciphertext, &keystream, &noise); /* + noise */
    poly_soft_pointwise_add(ciphertext, ciphertext, plaintext);    /* + plaintext */
}
