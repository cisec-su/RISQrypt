#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include "params.h"
#include "symmetric.h"
#include "ntt_lite.h"
#include "masked_poly.h"
#include "masked_gadgets.h"
#include "rubato.h"
#include "poly.h"
#include "util.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

/**
 * @brief Masked Rubato Feistel S-box layer
 * @description Computes B[0] = A[0] and B[i] = A[i] + A[i-1]^2 (mod Q) on shares. A is shifted by
 *              one position per share (masked_poly_right_shift), a refreshed copy of the shifted
 *              value is made with masked_gadgets_x2x_a_ref(), and masked_poly_mac() computes B =
 *              shift(A) * refresh(shift(A)) + A. B may alias A
 * @param B pointer to output masked polynomial
 * @param A pointer to input masked polynomial
 * @return void
 */
void masked_rubato_sbox_feistel(masked_poly *B, const masked_poly *A) {
    // Feistel function implementation: B[0]=A[0], B[i]=A[i]+A[i-1]^2 mod Q
    static masked_poly A_shifted, A_refreshed; // 0 a0 a1 a2 a3 a4 ... a126
    masked_poly_right_shift(&A_shifted,A,1);
    masked_gadgets_x2x_a_ref(&A_refreshed, &A_shifted);
    masked_poly_mac(B,&A_shifted,&A_refreshed,A);
}
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

/**
 * @brief Masked encryption of one Rubato block
 * @description Same structure as rubato_encrypt(), with state and key kept as two arithmetic shares
 *              mod Q. Both are masked at the start; the round constants are public, so
 *              add-round-key uses masked_poly_mult_add_umm(); the linear layer is applied to each
 *              share; the S-box uses masked_rubato_sbox_feistel(); the noise is sampled masked
 *              (RUBATO_MASKED_POLY_GETNOISE); the plaintext is added to share 0 and only the
 *              ciphertext is unmasked. The result equals rubato_encrypt() except for the noise
 *              term, which can differ (see masked_poly_getnoise)
 * @param ciphertext pointer to output polynomial, all N coefficients in [0, Q)
 * @param plaintext pointer to input plaintext polynomial, coefficients in [0, Q)
 * @param key pointer to unmasked secret key polynomial, coefficients in [0, Q) (not modified)
 * @param nonce 64-bit nonce
 * @param block_ctr 64-bit block counter
 * @return void
 */
void masked_rubato_encrypt(poly *ciphertext, const poly *plaintext, poly *key, uint64_t nonce, uint64_t block_ctr){
    
    size_t r;
    size_t i;
    poly rnd;
    poly state;
    masked_poly m_state;
    masked_poly m_key;
    masked_poly m_noise;
    static const int32_t state_init[N] = RUBATO_STATE_INIT;


    poly_init_q();
    ntt_lite_set_bound(0);
    ntt_lite_add_const(state.coeffs, state_init);

    masked_gadgets_init_q();
    masked_poly_mask(&m_state,&state);
    masked_poly_mask(&m_key,key);

    for (r = 0; r < (size_t) RUBATO_R; r++) {

        poly_uniform(&rnd, nonce, block_ctr, r);
        masked_poly_mult_add_umm(&m_state,&rnd,&m_key,&m_state);

        for (i = 0; i < MASKING_N; i++) {
            RUBATO_LINEAR_LAYER(&m_state.share[i], &m_state.share[i]);
        }

        masked_rubato_sbox_feistel(&m_state, &m_state);
    }

    for (i = 0; i < MASKING_N; i++) {
        RUBATO_LINEAR_LAYER(&m_state.share[i], &m_state.share[i]);
    }


    poly_uniform(&rnd, nonce, block_ctr, RUBATO_R);
    masked_poly_mult_add_umm(&m_state,&rnd,&m_key,&m_state);
    RUBATO_MASKED_POLY_GETNOISE(&m_noise, nonce, block_ctr, RUBATO_R + 1);
    masked_poly_add(&m_state, &m_state, &m_noise); // + noise
    masked_poly_add_unmasked(&m_state, plaintext, &m_state); // + plaintext
    masked_poly_unmask(ciphertext, &m_state);

}