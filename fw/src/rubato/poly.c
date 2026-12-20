#include <stdint.h>
#include <stddef.h>
#include "params.h"
#include "poly.h"
#include "cbd.h"
#include "symmetric.h"
#include "ntt_lite.h"
#include "util.h"

/**
 * @brief Configure the NTT-lite accelerator for Rubato arithmetic modulo Q
 * @description Loads Q, the Barrett constant mu = floor(2^64 / Q), log2(N) (4 for N=16, 6 for
 *              N=64), LOGQ and inv2 = (Q + 1) / 2 into the accelerator in single mode, then sets
 *              the bound register to 0 so that ntt_lite_add_const() acts as a plain copy. Must be
 *              called before any other hardware polynomial operation; rubato_encrypt() and
 *              masked_rubato_encrypt() call it first
 * @return void
 */
void poly_init_q(void) {
    const uint32_t q = (uint32_t)Q;
    /* mu = floor(2^64 / Q), split as mu[0]=low32 and mu[1]=high32 for ntt_lite_load_q */
    const uint32_t mu[2] = {
#if (Q == 0x3EE0001)
        0x25271FC5u, 0x00000041u
#elif (Q == 0x1FC0001)
        0x0203C70Du, 0x00000081u
#else
#error "Unsupported Q for HW mu constants"
#endif
    };
    const uint32_t inv2 = (q + 1u) >> 1;
    uint32_t logn;

#if defined(PARAM_80_S) || defined(PARAM_128_S)
    logn = 4u;
#elif defined(PARAM_80_L) || defined(PARAM_128_L)
    logn = 6u;
#else
#error "Unsupported RUBATO parameter set"
#endif

    ntt_lite_load_q(q, mu, logn, LOGQ, inv2, NTT_LITE_MODE_SINGLE);
    ntt_lite_set_bound(0);
}


/**
 * @brief Add two polynomials modulo Q
 * @description Coefficient-wise addition c[i] = (a[i] + b[i]) mod Q on the hardware accelerator.
 *              Inputs and output are in [0, Q); c may alias a or b
 * @param c pointer to output polynomial
 * @param a pointer to first summand polynomial
 * @param b pointer to second summand polynomial
 * @return void
 */
void poly_add(poly *c, const poly *a, const poly *b) {
    ntt_lite_add((uint32_t*)c->coeffs, (uint32_t*)a->coeffs, (uint32_t*)b->coeffs);
}


/**
 * @brief Subtract two polynomials modulo Q
 * @description Coefficient-wise subtraction c[i] = (a[i] - b[i]) mod Q on the hardware accelerator.
 *              Inputs and output are in [0, Q); c may alias a or b
 * @param c pointer to output polynomial
 * @param a pointer to minuend polynomial
 * @param b pointer to subtrahend polynomial
 * @return void
 */
void poly_sub(poly *c, const poly *a, const poly *b) {
    ntt_lite_sub((uint32_t*) c->coeffs, (uint32_t*) a->coeffs, (uint32_t*) b->coeffs);
}

/**
 * @brief Coefficient-wise multiplication of two polynomials modulo Q
 * @description Computes c[i] = (a[i] * b[i]) mod Q on the hardware accelerator (Barrett reduction,
 *              no Montgomery factor). No NTT is involved: Rubato works directly on the coefficient
 *              vector. c may alias a or b
 * @param c pointer to output polynomial
 * @param a pointer to first input polynomial
 * @param b pointer to second input polynomial
 * @return void
 */
void poly_pointwise(poly *c, const poly *a, const poly *b) {
    ntt_lite_pwm((uint32_t*)c->coeffs, (uint32_t*)a->coeffs, (uint32_t*)b->coeffs);
}

/**
 * @brief Multiply-add of polynomials modulo Q: D = A * B + C
 * @description Computes D[i] = (A[i] * B[i] + C[i]) mod Q. The product stays in the accelerator and
 *              is chained directly into the addition, so it is never written to memory. Used for
 *              the add-round-key step (state = rc * key + state); D may alias any input
 * @param D pointer to output polynomial
 * @param A pointer to first factor polynomial
 * @param B pointer to second factor polynomial
 * @param C pointer to addend polynomial
 * @return void
 */
void poly_mult_add(poly *D, const poly *A, const poly *B, const poly *C) {
    ntt_lite_pwm(NTT_LITE_OUTPUT_DIS, A->coeffs, B->coeffs); // tmp = A * B
    ntt_lite_add(D->coeffs, NTT_LITE_INPUT_DIS, C->coeffs);
}

#define POLY_UNIFORM_BLOCKS 2
#define POLY_UNIFORM_WORDS  ((POLY_UNIFORM_BLOCKS * RUBATO_STREAM_BLOCKBYTES) / 4)

/**
 * @brief Sample a polynomial uniformly modulo Q (round constants)
 * @description Initializes a fresh XOF stream from (nonce, block_ctr, poly_ctr), squeezes
 *              POLY_UNIFORM_BLOCKS rate blocks and rejection-samples them on the accelerator:
 *              LOGQ-bit candidates are accepted if they are smaller than Q, until N coefficients
 *              are filled. The bound register is set to Q and inv2 to the number of input words for
 *              the rejection sampling, and the bound is reset to 0 afterwards so that later
 *              hardware operations see the expected state
 * @param p pointer to output polynomial, coefficients in [0, Q)
 * @param nonce 64-bit nonce
 * @param block_ctr 64-bit block counter
 * @param poly_ctr XOF domain separator; the round index, so every round gets an independent
 *                 polynomial
 * @return void
 */
void poly_uniform(poly *p, uint64_t nonce, uint64_t block_ctr, uint8_t poly_ctr) {
    uint32_t buf[POLY_UNIFORM_WORDS];

    rubato_stream_init(nonce, block_ctr, poly_ctr);

    ntt_lite_set_bound(Q);
    ntt_lite_set_inv2(POLY_UNIFORM_WORDS);

    rubato_stream_squeezeblocks((uint8_t *)buf, POLY_UNIFORM_BLOCKS);
    ntt_lite_rejsamp((uint32_t *)p->coeffs, buf, LOGQ, NTT_LITE_REJSAMP_CENTER_DIS);

    ntt_lite_set_bound(0);

    // for (size_t i = 0; i < N; i++)
    // {
    //     /* code */
    //     p->coeffs[i] = 1;
    // }
    

}


#if (3*NOISE_CBD3_CNT + 2*NOISE_CBD2_CNT) != cbd_d
#error "NOISE_CBD3_CNT/NOISE_CBD2_CNT in params.h do not match cbd_d"
#endif

/**
 * @brief Sample a noise polynomial from a centered binomial distribution with parameter cbd_d (v0)
 * @description Reference version, selected with RUBATO_USE_POLY_GETNOISE_V0. Initializes a fresh
 *              XOF stream with (nonce, block_ctr, poly_ctr), squeezes NOISE_BYTES and sums
 *              NOISE_CBD3_CNT cbd3 and NOISE_CBD2_CNT cbd2 samples of N coefficients each (e.g.
 *              cbd_d = 40 -> 12 x cbd3 + 2 x cbd2, cbd_d = 6 -> 2 x cbd3)
 * @param e pointer to output noise polynomial, coefficients mod Q
 * @param nonce 64-bit nonce
 * @param block_ctr 64-bit block counter
 * @param poly_ctr XOF domain separator, must differ from the poly_uniform counters
 * @return void
 */
void poly_getnoise_v0(poly *e, uint64_t nonce, uint64_t block_ctr, uint8_t poly_ctr) {
    uint32_t buf[NOISE_BYTES / 4];
    const uint8_t *p = (const uint8_t *) buf;
    poly tmp;
    size_t i;

    rubato_stream_init(nonce, block_ctr, poly_ctr);
    rubato_stream_squeeze((uint8_t *) buf, NOISE_BYTES);

    for (i = 0; i < NOISE_CBD3_CNT; i++) {
        if (i == 0) {
            cbd3(e, p);
        } else {
            cbd3(&tmp, p);
            poly_add(e, e, &tmp);
        }
        p += NOISE_CBD3_BYTES;
    }

    for (i = 0; i < NOISE_CBD2_CNT; i++) {
        if ((NOISE_CBD3_CNT == 0) && (i == 0)) {
            cbd2(e, p);
        } else {
            cbd2(&tmp, p);
            poly_add(e, e, &tmp);
        }
        p += NOISE_CBD2_BYTES;
    }
}

/**
 * @brief Sample a noise polynomial from a centered binomial distribution with parameter cbd_d
 * @description Same distribution as poly_getnoise_v0(), with fewer accelerator calls: one large
 *              batch of cbd samples is drawn with a wider accelerator size and neighbouring samples
 *              are summed with ntt_lite_sum_stage(). Per parameter set:
 *              PARAM_80_S (cbd_d = 40): 256 cbd2 summed 16 per coefficient + 64 cbd2 summed 4 per
 *              coefficient (20 x cbd2);
 *              PARAM_80_L (cbd_d = 2): 64 cbd2, one per coefficient;
 *              PARAM_128_S (cbd_d = 36): 256 cbd2 summed 16 per coefficient + 2 x 16 cbd2 (18 x
 *              cbd2);
 *              PARAM_128_L (cbd_d = 6): 2 x 64 cbd3 (2 x cbd3).
 *              The accelerator size is set back to N before returning
 * @param e pointer to output noise polynomial, coefficients mod Q
 * @param nonce 64-bit nonce
 * @param block_ctr 64-bit block counter
 * @param poly_ctr XOF domain separator, must differ from the poly_uniform counters
 * @return void
 */
void poly_getnoise(poly *e, uint64_t nonce, uint64_t block_ctr, uint8_t poly_ctr) {
#if defined(PARAM_80_S)
    uint32_t random[160 / sizeof(uint32_t)];
    uint32_t reduced256[16];
    uint32_t reduced64[16];

    rubato_stream_init(nonce, block_ctr, poly_ctr);
    rubato_stream_squeeze((uint8_t *)random, sizeof(random));
    ntt_lite_set_ctrl(8, LOGQ, NTT_LITE_MODE_SINGLE);
    ntt_lite_cbd(NTT_LITE_OUTPUT_DIS, random, 2);
    ntt_lite_sum_stage(reduced256, NTT_LITE_INPUT_DIS, 3);

    ntt_lite_set_ctrl(6, LOGQ, NTT_LITE_MODE_SINGLE);
    ntt_lite_cbd(NTT_LITE_OUTPUT_DIS, random + (128 / sizeof(uint32_t)), 2);
    ntt_lite_sum_stage(reduced64, NTT_LITE_INPUT_DIS, 1);

    ntt_lite_set_ctrl(4, LOGQ, NTT_LITE_MODE_SINGLE);
    ntt_lite_add((uint32_t *)e->coeffs, reduced256, reduced64);
#elif defined(PARAM_80_L)
    uint32_t random[32 / sizeof(uint32_t)];

    rubato_stream_init(nonce, block_ctr, poly_ctr);
    rubato_stream_squeeze((uint8_t *)random, sizeof(random));
    ntt_lite_set_ctrl(6, LOGQ, NTT_LITE_MODE_SINGLE);
    ntt_lite_cbd((uint32_t *)e->coeffs, random, 2);
#elif defined(PARAM_128_S)
    uint32_t random[144 / sizeof(uint32_t)];
    uint32_t reduced256[16];
    uint32_t reduced16_a[16];
    uint32_t reduced16_b[16];

    rubato_stream_init(nonce, block_ctr, poly_ctr);
    rubato_stream_squeeze((uint8_t *)random, sizeof(random));

    ntt_lite_set_ctrl(8, LOGQ, NTT_LITE_MODE_SINGLE);
    ntt_lite_cbd(NTT_LITE_OUTPUT_DIS, random, 2);
    ntt_lite_sum_stage(reduced256, NTT_LITE_INPUT_DIS, 3);

    ntt_lite_set_ctrl(4, LOGQ, NTT_LITE_MODE_SINGLE);
    ntt_lite_cbd(reduced16_a, random + (128 / sizeof(uint32_t)), 2);
    ntt_lite_cbd(reduced16_b, random + (136 / sizeof(uint32_t)), 2);
    ntt_lite_add((uint32_t *)e->coeffs, reduced256, reduced16_a);
    ntt_lite_add((uint32_t *)e->coeffs, (uint32_t *)e->coeffs, reduced16_b);
#else //defined(PARAM_128_L)

    uint32_t random[96 / sizeof(uint32_t)];
    uint32_t cbd64[64];

    rubato_stream_init(nonce, block_ctr, poly_ctr);
    rubato_stream_squeeze((uint8_t *)random, sizeof(random));

    ntt_lite_set_ctrl(6, LOGQ, NTT_LITE_MODE_SINGLE);
    ntt_lite_cbd((uint32_t *)e->coeffs, random, 3);
    ntt_lite_cbd(cbd64, random + (48 / sizeof(uint32_t)), 3);
    ntt_lite_add((uint32_t *)e->coeffs, (uint32_t *)e->coeffs, cbd64);
#endif
}
