#include <stddef.h>
#include <stdint.h>
#include "params.h"
#include "symmetric.h"
#include "keccak.h"
#include "util.h"

/* XOF input (seed, nonce). Kept at file scope: Keccak reads it by DMA, so a local copy
 * of the by-value arguments could be optimized away before the absorb. */
static uint64_t xof_in[2];

/**
 * @brief Initialize a SHAKE128 stream with seed, nonce and domain separator
 * @description Starts the Keccak accelerator in SHAKE128 mode and absorbs seed || nonce (16 bytes)
 *              and a final word holding poly_ctr and the SHAKE padding. The inputs are copied into
 *              a file-scope buffer first, because the accelerator reads them by DMA
 * @param seed 64-bit seed (the Rubato nonce)
 * @param nonce 64-bit nonce (the Rubato block counter)
 * @param poly_ctr domain separator, so every polynomial gets an independent stream
 * @return void
 */
void rubato_shake128_stream_init(uint64_t seed, uint64_t nonce, uint8_t poly_ctr) {
    volatile uint32_t t;
    keccak_init(SHAKE128_RATE >> 3, KECCAK_MASK_DIS);
    xof_in[0] = seed;
    xof_in[1] = nonce;
    keccak_absorb((uint32_t*)&xof_in[0], NULL, sizeof(uint64_t) >> 2);
    keccak_absorb((uint32_t*)&xof_in[1], NULL, sizeof(uint64_t) >> 2);
    t = (SHAKE_PAD << 8) | ((uint32_t)poly_ctr);
    keccak_finish((uint32_t*)&t);
}

/**
 * @brief Squeeze bytes from the SHAKE128 stream
 * @description Reads dst_len pseudorandom bytes from the Keccak accelerator; can be called
 *              repeatedly
 * @param dst output buffer (4-byte aligned)
 * @param dst_len number of bytes to squeeze, must be a multiple of 4
 * @return void
 */
void rubato_shake128_squeeze(uint8_t *dst, unsigned int dst_len) {
    keccak_squeeze((uint32_t*) dst, NULL, dst_len >> 2);
}

/**
 * @brief Squeeze full SHAKE128 blocks from the stream
 * @description Reads num_blocks * SHAKE128_RATE pseudorandom bytes from the Keccak accelerator
 * @param dst output buffer of num_blocks * SHAKE128_RATE bytes (4-byte aligned)
 * @param num_blocks number of SHAKE128 blocks to squeeze
 * @return void
 */
void rubato_shake128_squeezeblocks(uint8_t *dst, unsigned int num_blocks) {
    keccak_squeeze((uint32_t*) dst, NULL, num_blocks*(SHAKE128_RATE >> 2));
}

/**
 * @brief Initialize a SHAKE256 stream with seed, nonce and domain separator
 * @description SHAKE256 version of rubato_shake128_stream_init()
 * @param seed 64-bit seed (the Rubato nonce)
 * @param nonce 64-bit nonce (the Rubato block counter)
 * @param poly_ctr domain separator, so every polynomial gets an independent stream
 * @return void
 */
void rubato_shake256_stream_init(uint64_t seed, uint64_t nonce, uint8_t poly_ctr) {
    volatile uint32_t t;
    keccak_init(SHAKE256_RATE >> 3, KECCAK_MASK_DIS);
    xof_in[0] = seed;
    xof_in[1] = nonce;
    keccak_absorb((uint32_t*)&xof_in[0], NULL, sizeof(uint64_t) >> 2);
    keccak_absorb((uint32_t*)&xof_in[1], NULL, sizeof(uint64_t) >> 2);
    t = (SHAKE_PAD << 8) | ((uint32_t)poly_ctr);
    keccak_finish((uint32_t*)&t);
}

/**
 * @brief Squeeze bytes from the SHAKE256 stream
 * @description Reads dst_len pseudorandom bytes from the Keccak accelerator; can be called
 *              repeatedly
 * @param dst output buffer (4-byte aligned)
 * @param dst_len number of bytes to squeeze, must be a multiple of 4
 * @return void
 */
void rubato_shake256_squeeze(uint8_t *dst, unsigned int dst_len) {
    keccak_squeeze((uint32_t*) dst, NULL, dst_len >> 2);
}

/**
 * @brief Squeeze full SHAKE256 blocks from the stream
 * @description Reads num_blocks * SHAKE256_RATE pseudorandom bytes from the Keccak accelerator
 * @param dst output buffer of num_blocks * SHAKE256_RATE bytes (4-byte aligned)
 * @param num_blocks number of SHAKE256 blocks to squeeze
 * @return void
 */
void rubato_shake256_squeezeblocks(uint8_t *dst, unsigned int num_blocks) {
    keccak_squeeze((uint32_t*) dst, NULL, num_blocks*(SHAKE256_RATE >> 2));
}

/**
 * @brief Initialize a masked SHAKE128 stream with public seed, nonce and domain separator
 * @description Same input as rubato_shake128_stream_init(), but Keccak runs in masked mode, so the
 *              squeezed output is returned as two Boolean shares (dst_0 ^ dst_1 equals the unmasked
 *              stream). The public inputs are absorbed with keccak_absorb_public()
 * @param seed 64-bit seed (the Rubato nonce)
 * @param nonce 64-bit nonce (the Rubato block counter)
 * @param poly_ctr domain separator
 * @return void
 */
void rubato_masked_shake128_stream_init(uint64_t seed, uint64_t nonce, uint8_t poly_ctr) {
    volatile uint32_t t;
    keccak_init(SHAKE128_RATE >> 3, KECCAK_MASK_EN);
    xof_in[0] = seed;
    xof_in[1] = nonce;
    keccak_absorb_public((uint32_t*)&xof_in[0], sizeof(uint64_t) >> 2);
    keccak_absorb_public((uint32_t*)&xof_in[1], sizeof(uint64_t) >> 2);
    t = (SHAKE_PAD << 8) | ((uint32_t)poly_ctr);
    keccak_finish((uint32_t*)&t);
}

/**
 * @brief Squeeze Boolean-shared bytes from the masked SHAKE128 stream
 * @description dst_0 ^ dst_1 equals the bytes the unmasked stream would return
 * @param dst_0 output buffer for share 0 (4-byte aligned)
 * @param dst_1 output buffer for share 1 (4-byte aligned)
 * @param dst_len number of bytes per share, must be a multiple of 4
 * @return void
 */
void rubato_masked_shake128_squeeze(uint8_t *dst_0, uint8_t *dst_1, unsigned int dst_len) {
    keccak_squeeze((uint32_t*) dst_0, (uint32_t*) dst_1, dst_len >> 2);
}

/**
 * @brief Initialize a masked SHAKE256 stream with public seed, nonce and domain separator
 * @description SHAKE256 version of rubato_masked_shake128_stream_init()
 * @param seed 64-bit seed (the Rubato nonce)
 * @param nonce 64-bit nonce (the Rubato block counter)
 * @param poly_ctr domain separator
 * @return void
 */
void rubato_masked_shake256_stream_init(uint64_t seed, uint64_t nonce, uint8_t poly_ctr) {
    volatile uint32_t t;
    keccak_init(SHAKE256_RATE >> 3, KECCAK_MASK_EN);
    xof_in[0] = seed;
    xof_in[1] = nonce;
    keccak_absorb_public((uint32_t*)&xof_in[0], sizeof(uint64_t) >> 2);
    keccak_absorb_public((uint32_t*)&xof_in[1], sizeof(uint64_t) >> 2);
    t = (SHAKE_PAD << 8) | ((uint32_t)poly_ctr);
    keccak_finish((uint32_t*)&t);
}

/**
 * @brief Squeeze Boolean-shared bytes from the masked SHAKE256 stream
 * @description dst_0 ^ dst_1 equals the bytes the unmasked stream would return
 * @param dst_0 output buffer for share 0 (4-byte aligned)
 * @param dst_1 output buffer for share 1 (4-byte aligned)
 * @param dst_len number of bytes per share, must be a multiple of 4
 * @return void
 */
void rubato_masked_shake256_squeeze(uint8_t *dst_0, uint8_t *dst_1, unsigned int dst_len) {
    keccak_squeeze((uint32_t*) dst_0, (uint32_t*) dst_1, dst_len >> 2);
}
