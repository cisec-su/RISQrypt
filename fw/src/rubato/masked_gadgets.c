#include "masked_gadgets.h"
#include "params.h"
#include "x2x.h"
#include "util.h"


/**
 * @brief Configure the x2x masking unit for modulus Q
 * @description Sets the x2x hardware gadget to prime modulus Q with bit width LOGQ (dual mode and
 *              rejection sampling disabled). Must be called before any masked gadget operation
 * @return void
 */
void masked_gadgets_init_q() {
    x2x_set_modulus(Q, LOGQ, X2X_MODULUS_PRIME, X2X_DUAL_MODE_DIS, X2X_REJ_SAMPLE_DIS);
}

/**
 * @brief Mask a polynomial into two arithmetic shares
 * @description Uses the x2x_a_share gadget to produce share[0] + share[1] = a (mod Q), where each
 *              share on its own is uniformly random
 * @param r pointer to output masked polynomial
 * @param a pointer to input unmasked polynomial
 * @return void
 */
void masked_gadgets_mask_poly(masked_poly *r, const poly *a) {
    x2x_a_share((uint32_t*) r->share[1].coeffs, (uint32_t*) r->share[0].coeffs, (uint32_t*) a->coeffs, N);
}


/**
 * @brief Refresh the arithmetic shares of a masked polynomial
 * @description Re-randomizes the two shares with fresh randomness from the x2x unit (a random mask
 *              is added to one share and subtracted from the other), so r holds the same value as a
 *              with shares independent of a's. Used before multiplying a masked value with itself
 *              (S-box square) so the two operands do not share randomness
 * @param r pointer to output masked polynomial
 * @param a pointer to input masked polynomial
 * @return void
 */
void masked_gadgets_x2x_a_ref(masked_poly *r, const masked_poly *a) {
    x2x_a_ref(
        (uint32_t *)r->share[0].coeffs,
        (uint32_t *)r->share[1].coeffs,
        (uint32_t *)a->share[0].coeffs,
        (uint32_t *)a->share[1].coeffs,
        N);
}

/**
 * @brief Read random words from the x2x PRNG
 * @description Fills the first len coefficients of r with fresh random words. Used for the refresh
 *              mask in masked_poly_mult_mm()
 * @param r pointer to output polynomial
 * @param len number of 32-bit words to read
 * @return void
 */
void masked_gadgets_x2x_prng_read(poly *r, size_t len) {
    x2x_prng_read((uint32_t*)r, len);

}

