#include "masked_poly.h"
#include "masked_gadgets.h"
#include "masked_cbd.h"
#include "symmetric.h"
#include "ntt_lite.h"
#include "x2x.h"
#include "util.h"
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <stddef.h>

/**
 * @brief Convert an unmasked polynomial to two arithmetic shares
 * @description Calls masked_gadgets_mask_poly(): r.share[0] + r.share[1] = a (mod Q), each share on
 *              its own uniformly random
 * @param r pointer to output masked polynomial
 * @param a pointer to input unmasked polynomial
 * @return void
 */
void masked_poly_mask(masked_poly *r, const poly *a) {
    masked_gadgets_mask_poly(r, a);
}

/**
 * @brief Add an unmasked polynomial to a masked polynomial
 * @description Computes r = a + b (mod Q). The public value only shifts the share sum, so it is
 *              added to the first share: r.share[0] = a + b.share[0]. The other shares of r are not
 *              written, so call it in place (r == b), as masked_rubato_encrypt() does
 * @param r pointer to output masked polynomial (should alias b)
 * @param a pointer to input unmasked polynomial
 * @param b pointer to input masked polynomial
 * @return void
 */
void masked_poly_add_unmasked(masked_poly *r, const poly *a, const masked_poly *b){
    ntt_lite_add(r->share[0].coeffs,a->coeffs,b->share[0].coeffs);
}

/**
 * @brief Add two masked polynomials
 * @description Computes r = a + b (mod Q) share-wise: r.share[i] = a.share[i] + b.share[i].
 *              Addition is linear, so the shares are never combined. r may alias a or b
 * @param r pointer to output masked polynomial
 * @param a pointer to first input masked polynomial
 * @param b pointer to second input masked polynomial
 * @return void
 */
void masked_poly_add(masked_poly *r, const masked_poly *a, const masked_poly *b){
    /*
     a = a0 + a1
     b = b0 + b1
     r = r0 + r1 := (a0+b0) + (a1+b1)
    */
    size_t i;
    for(i = 0;i<MASKING_N; i++){
        ntt_lite_set_clr_with_twiddle();
        ntt_lite_add(r->share[i].coeffs,a->share[i].coeffs,b->share[i].coeffs);
    }
}

/**
 * @brief Masked multiply by a constant and add: r = CONST * a + b
 * @description Share-wise r.share[i] = (CONST * a.share[i] + b.share[i]) mod Q, where CONST is the
 *              value previously loaded into the accelerator's bound register with
 *              ntt_lite_set_bound(). Kept from the Pasta implementation; not used by Rubato
 * @param r pointer to output masked polynomial
 * @param a pointer to masked polynomial multiplied by CONST
 * @param b pointer to masked addend polynomial
 * @return void
 */
void masked_poly_mult_add_const(masked_poly *r, const masked_poly *a, const masked_poly *b){

    /*
        CONST
        a = a0 a1
        b = b0 b1
        r = r0 r1
        r0 = CONST*a0+b0
        r1 = CONST*a1+b1
        r = CONST*a+b
    */

    size_t i;
    for(i = 0;i<MASKING_N; i++){
        ntt_lite_set_clr_with_twiddle();
        ntt_lite_mul_const(NTT_LITE_OUTPUT_DIS, a->share[i].coeffs);
        ntt_lite_add(r->share[i].coeffs, NTT_LITE_INPUT_DIS, b->share[i].coeffs);
    }

}

/**
 * @brief Recover the unmasked polynomial from its shares
 * @description Computes a = sum of r.share[i] (mod Q) on the accelerator
 * @param a pointer to output unmasked polynomial
 * @param r pointer to input masked polynomial
 * @return void
 */
void masked_poly_unmask(poly *a, const masked_poly *r) {

    size_t i;
    uint32_t *lhs;
    uint32_t *dst;


    for (i = 1; i < MASKING_N; i++) {
        if (i == 1) {
            lhs = (uint32_t*) &r->share[0].coeffs;
        }
        else {
            lhs = NTT_LITE_INPUT_DIS;
        }
        if (i != (MASKING_N - 1)) {
            dst = NTT_LITE_OUTPUT_DIS;
        }
        else {
            dst = (uint32_t*) &a->coeffs;
        }
        ntt_lite_add(dst, lhs, (uint32_t*) &r->share[i].coeffs);
    }
}

/**
 * @brief Masked two-share multiplication with a fresh refresh mask
 * @description Computes C = A * B (mod Q, coefficient-wise) as c0 = a0*b0 - r and c1 = a0*b1 +
 *              a1*b0 + a1*b1 + r, where r is read from the x2x PRNG on every call (after
 *              masked_gadgets_init_q()). A and B must have independent shares; refresh one of them
 *              first when squaring
 * @param C pointer to output masked polynomial
 * @param A pointer to first input masked polynomial
 * @param B pointer to second input masked polynomial
 * @return void
 */
void masked_poly_mult_mm(masked_poly *C, const masked_poly *A, const masked_poly *B) {
#if MASKING_N != 2
#error "Masking order not supported"
#else
    static poly r;
    masked_gadgets_init_q();
    masked_gadgets_x2x_prng_read(&r, N);

    ntt_lite_set_clr_with_twiddle();

    // c0 = a0*b0 - r
    ntt_lite_pwm(NTT_LITE_OUTPUT_DIS, A->share[0].coeffs, B->share[0].coeffs);
    ntt_lite_sub(C->share[0].coeffs, NTT_LITE_INPUT_DIS, r.coeffs);

    // r' = a0*b1 + r
    ntt_lite_pwm(NTT_LITE_OUTPUT_DIS, A->share[0].coeffs, B->share[1].coeffs);
    ntt_lite_add(NTT_LITE_OUTPUT_DIS, NTT_LITE_INPUT_DIS, (uint32_t*)r.coeffs);

    // r' = (a0*b1 + r) + (b0*a1)
    ntt_lite_mac(NTT_LITE_OUTPUT_DIS, B->share[0].coeffs, A->share[1].coeffs);

    ntt_lite_set_clr_with_twiddle();
    // c1 = a1*b1 + r'
    ntt_lite_mac(C->share[1].coeffs, A->share[1].coeffs, B->share[1].coeffs);
#endif
}

/**
 * @brief Masked polynomial squaring
 * @description Computes B = A^2 as masked_poly_mult_mm(A, refresh(A)), where the refresh is
 *              masked_gadgets_x2x_a_ref(). Kept from the Pasta implementation; not used by Rubato
 * @param B pointer to output masked polynomial
 * @param A pointer to input masked polynomial
 * @return void
 */
void masked_poly_square(masked_poly *B, const masked_poly *A) {
    static masked_poly CC;
    masked_gadgets_x2x_a_ref(&CC, A);
    masked_poly_mult_mm(B,A,&CC);
}

/**
 * @brief Masked polynomial cubing
 * @description Computes BB = A * refresh(A) = A^2 and then B = A * BB with masked_poly_mult_mm().
 *              Kept from the Pasta implementation; not used by Rubato
 * @param B pointer to output masked polynomial
 * @param A pointer to input masked polynomial
 * @return void
 */
void masked_poly_cube(masked_poly *B, const masked_poly *A) {
    static masked_poly CC;
    static masked_poly BB;
    masked_gadgets_x2x_a_ref(&CC, A); 
    masked_poly_mult_mm(&BB,A,&CC);
    masked_poly_mult_mm(B,A,&BB);
}

/**
 * @brief Masked multiply-accumulate: D = A * B + C
 * @description Computes d0 = a0*b0 + c0 and d1 = a0*b1 + a1*b0 + a1*b1 + c1 (mod Q). No fresh
 *              randomness is drawn: the shares of C act as the mask, so A and B must have
 *              independent shares (the Feistel S-box refreshes one operand first)
 * @param D pointer to output masked polynomial
 * @param A pointer to first input masked polynomial
 * @param B pointer to second input masked polynomial
 * @param C pointer to masked addend polynomial
 * @return void
 */
void masked_poly_mac( masked_poly *D, const masked_poly *A, const masked_poly *B, const masked_poly *C){ //affine transform
#if MASKING_N != 2
#error "Masking order not supported"
#else
    //d = a*b + c

    // c0 = a0*b0 + c
    ntt_lite_pwm(NTT_LITE_OUTPUT_DIS, A->share[0].coeffs, B->share[0].coeffs);
    ntt_lite_add(D->share[0].coeffs, NTT_LITE_INPUT_DIS, C->share[0].coeffs);

    // r' = a0*b1 + c
    ntt_lite_pwm(NTT_LITE_OUTPUT_DIS, A->share[0].coeffs, B->share[1].coeffs);
    ntt_lite_add(NTT_LITE_OUTPUT_DIS, NTT_LITE_INPUT_DIS, C->share[1].coeffs);

    // r' = (a0*b1 + c) + (b0*a1)
    ntt_lite_mac(NTT_LITE_OUTPUT_DIS, B->share[0].coeffs, A->share[1].coeffs);
    // c1 = a1*b1 + r'
    ntt_lite_mac(D->share[1].coeffs, A->share[1].coeffs, B->share[1].coeffs);
#endif
}

/**
 * @brief Shift every share of a masked polynomial towards higher coefficient indices
 * @description B[i] = A[i - shift_count] for i >= shift_count and B[i] = 0 below, in every share: B
 *              = [0, ..., 0, A[0], ..., A[N - shift_count - 1]]. Used by the Feistel S-box. B must
 *              not alias A
 * @param B pointer to output masked polynomial
 * @param A pointer to input masked polynomial
 * @param shift_count number of positions to shift (number of leading zeros)
 * @return void
 */
void masked_poly_right_shift(masked_poly *B, const masked_poly *A, size_t shift_count) {
    size_t i;

    for(i = 0; i < MASKING_N; i++){
        memset(B->share[i].coeffs, 0, shift_count * sizeof(uint32_t));
        memcpy(B->share[i].coeffs + shift_count, A->share[i].coeffs, (N - shift_count) * sizeof(uint32_t));
    }
}


/**
 * @brief Masked multiply-add with a public factor: d = a * b + c
 * @description a is unmasked (public), b and c are masked (_umm = unmasked, masked, masked).
 *              Multiplying by a public value is linear, so no refresh randomness is needed:
 *              d.share[i] = (a * b.share[i] + c.share[i]) mod Q for every share. Used for the
 *              add-round-key step; d may alias b or c
 * @param d pointer to output masked polynomial
 * @param a pointer to unmasked factor polynomial (round constant)
 * @param b pointer to masked factor polynomial (key)
 * @param c pointer to masked addend polynomial (state)
 * @return void
 */
void masked_poly_mult_add_umm(masked_poly *d, poly *a,const masked_poly *b, const masked_poly *c){
    size_t i;
    for(i = 0; i < MASKING_N; i++){
        ntt_lite_set_clr_with_twiddle();
        ntt_lite_pwm(NTT_LITE_OUTPUT_DIS, a->coeffs, b->share[i].coeffs);
        ntt_lite_add(d->share[i].coeffs, NTT_LITE_INPUT_DIS, c->share[i].coeffs);
    }
}


/**
 * @brief Masked noise sampling, masked counterpart of poly_getnoise_v0() (v0)
 * @description Reference version, selected with RUBATO_USE_MASKED_POLY_GETNOISE_V0. Runs the same
 *              XOF stream in masked Keccak mode, which returns Boolean shares of MASKED_NOISE_BYTES
 *              random bytes, and sums cbd_d/2 masked_cbd2 samples (cbd2 only, e.g. cbd_d = 40 -> 20
 *              x cbd2). Same distribution as poly_getnoise_v0(), but because the unmasked version
 *              groups the bytes into cbd3/cbd2 samples, the sampled values differ from it
 * @param e pointer to output masked noise polynomial
 * @param nonce 64-bit nonce
 * @param block_ctr 64-bit block counter
 * @param poly_ctr XOF domain separator, must differ from the poly_uniform counters
 * @return void
 */
void masked_poly_getnoise_v0(masked_poly *e, uint64_t nonce, uint64_t block_ctr, uint8_t poly_ctr) {
    uint32_t buf[MASKING_N][MASKED_NOISE_BYTES / 4];
    uint32_t *p[MASKING_N] = {buf[0], buf[1]};
    masked_poly tmp;
    size_t i;

    masked_rubato_stream_init(nonce, block_ctr, poly_ctr);
    masked_rubato_stream_squeeze((uint8_t *) buf[0], (uint8_t *) buf[1], MASKED_NOISE_BYTES);

    masked_cbd2(e, p);
    for (i = 1; i < cbd_d/2; i++) {
        p[0] += MASKED_CBD2_WORDS;
        p[1] += MASKED_CBD2_WORDS;
        masked_cbd2(&tmp, p);
        masked_poly_add(e, e, &tmp);
    }
}


/**
 * @brief Masked noise sampling, masked counterpart of poly_getnoise()
 * @description Runs the same XOF stream in masked Keccak mode, so the random bits arrive as Boolean
 *              shares and the noise never exists unmasked. The samples are produced with
 *              masked_cbd2_n() and masked_cbd2_sum_stage_n() in the same layout as poly_getnoise().
 *              For PARAM_80_S, PARAM_80_L and PARAM_128_S both versions use only cbd2, so the noise
 *              is identical to poly_getnoise(). For PARAM_128_L poly_getnoise() uses 2 x cbd3 while
 *              this version uses 3 x cbd2 (128 cbd2 summed in pairs + 64 cbd2): same distribution,
 *              different values
 * @param e pointer to output masked noise polynomial
 * @param nonce 64-bit nonce
 * @param block_ctr 64-bit block counter
 * @param poly_ctr XOF domain separator, must differ from the poly_uniform counters
 * @return void
 */
void masked_poly_getnoise(masked_poly *e, uint64_t nonce, uint64_t block_ctr, uint8_t poly_ctr) {
#if defined(PARAM_80_S)
    uint32_t random[MASKING_N][160 / sizeof(uint32_t)];
    uint32_t reduced256[MASKING_N][16];
    uint32_t reduced64[MASKING_N][16];
    uint32_t *random_share[MASKING_N] = {random[0], random[1]};
    uint32_t *random64_share[MASKING_N] = {
        random[0] + (128 / sizeof(uint32_t)),
        random[1] + (128 / sizeof(uint32_t))
    };
    size_t i;

    masked_rubato_stream_init(nonce, block_ctr, poly_ctr);
    masked_rubato_stream_squeeze((uint8_t *)random[0], (uint8_t *)random[1], sizeof(random[0]));

    masked_cbd2_sum_stage_n((uint32_t *[MASKING_N]){reduced256[0], reduced256[1]}, random_share, 256, 8, 3);
    masked_cbd2_sum_stage_n((uint32_t *[MASKING_N]){reduced64[0], reduced64[1]}, random64_share, 64, 6, 1);

    ntt_lite_set_ctrl(4, LOGQ, NTT_LITE_MODE_SINGLE);
    for (i = 0; i < MASKING_N; i++) {
        ntt_lite_add(e->share[i].coeffs, reduced256[i], reduced64[i]);
    }
#elif defined(PARAM_80_L)
    uint32_t random[MASKING_N][32 / sizeof(uint32_t)];
    uint32_t *random_share[MASKING_N] = {random[0], random[1]};
    uint32_t *dst_share[MASKING_N] = {
        (uint32_t *)e->share[0].coeffs,
        (uint32_t *)e->share[1].coeffs
    };

    masked_rubato_stream_init(nonce, block_ctr, poly_ctr);
    masked_rubato_stream_squeeze((uint8_t *)random[0], (uint8_t *)random[1], sizeof(random[0]));
    ntt_lite_set_ctrl(6, LOGQ, NTT_LITE_MODE_SINGLE);
    masked_cbd2_n(dst_share, random_share, 64);
#elif defined(PARAM_128_S)
    uint32_t random[MASKING_N][144 / sizeof(uint32_t)];
    uint32_t cbd16_a[MASKING_N][16];
    uint32_t cbd16_b[MASKING_N][16];
    uint32_t reduced256[MASKING_N][16];
    uint32_t *random_share[MASKING_N] = {random[0], random[1]};
    uint32_t *random16_a_share[MASKING_N] = {
        random[0] + (128 / sizeof(uint32_t)),
        random[1] + (128 / sizeof(uint32_t))
    };
    uint32_t *random16_b_share[MASKING_N] = {
        random[0] + (136 / sizeof(uint32_t)),
        random[1] + (136 / sizeof(uint32_t))
    };
    size_t i;

    masked_rubato_stream_init(nonce, block_ctr, poly_ctr);
    masked_rubato_stream_squeeze((uint8_t *)random[0], (uint8_t *)random[1], sizeof(random[0]));

    masked_cbd2_sum_stage_n((uint32_t *[MASKING_N]){reduced256[0], reduced256[1]}, random_share, 256, 8, 3);

    ntt_lite_set_ctrl(4, LOGQ, NTT_LITE_MODE_SINGLE);
    masked_cbd2_n((uint32_t *[MASKING_N]){cbd16_a[0], cbd16_a[1]}, random16_a_share, 16);
    masked_cbd2_n((uint32_t *[MASKING_N]){cbd16_b[0], cbd16_b[1]}, random16_b_share, 16);
    for (i = 0; i < MASKING_N; i++) {
        ntt_lite_add(e->share[i].coeffs, reduced256[i], cbd16_a[i]);
        ntt_lite_add(e->share[i].coeffs, e->share[i].coeffs, cbd16_b[i]);
    }
#else //defined(PARAM_128_L)
    uint32_t random[MASKING_N][96 / sizeof(uint32_t)];
    uint32_t cbd64[MASKING_N][64];
    uint32_t reduced128[MASKING_N][64];
    uint32_t *random_share[MASKING_N] = {random[0], random[1]};
    uint32_t *cbd64_share[MASKING_N] = {cbd64[0], cbd64[1]};
    uint32_t *random64_share[MASKING_N] = {
        random[0] + (64 / sizeof(uint32_t)),
        random[1] + (64 / sizeof(uint32_t))
    };
    size_t i;

    masked_rubato_stream_init(nonce, block_ctr, poly_ctr);
    masked_rubato_stream_squeeze((uint8_t *)random[0], (uint8_t *)random[1], sizeof(random[0]));

    masked_cbd2_sum_stage_n((uint32_t *[MASKING_N]){reduced128[0], reduced128[1]}, random_share, 128, 7, 0);

    ntt_lite_set_ctrl(6, LOGQ, NTT_LITE_MODE_SINGLE);
    masked_cbd2_n(cbd64_share, random64_share, 64);
    for (i = 0; i < MASKING_N; i++) {
        ntt_lite_add(e->share[i].coeffs, reduced128[i], cbd64[i]);
    }
#endif
}
