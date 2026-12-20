#include <stdio.h>
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include "params.h"
#include "poly.h"
#include "masked_poly.h"
#include "symmetric.h"
#include "ntt_lite.h"
#include "x2x.h"
#include "util.h"
#include "timer.h"
#include "benchmark.h"
#include "rubato.h"
#include "masked_rubato.h"

#define LOG_TEST_NUM 0
#define TEST_NUM (1 << LOG_TEST_NUM)

#define TEST_NONCE      0x123456789ULL
#define TEST_BLOCK_CTR  0x0ULL

static void print_config(void) {
#if defined(PARAM_80_S)
    print_string("Parameter set         : PARAM_80_S\n");
#elif defined(PARAM_80_L)
    print_string("Parameter set         : PARAM_80_L\n");
#elif defined(PARAM_128_S)
    print_string("Parameter set         : PARAM_128_S\n");
#elif defined(PARAM_128_L)
    print_string("Parameter set         : PARAM_128_L\n");
#endif
#if defined(XOF_SHAKE128)
    print_string("XOF                   : SHAKE128\n");
#else
    print_string("XOF                   : SHAKE256\n");
#endif
}

static void init_poly(poly *p, int32_t seed) {
    size_t i;
    for (i = 0; i < N; i++) {
        p->coeffs[i] = (int32_t)(((uint32_t)(seed + 7 * i)) % Q);
    }
}

/* ------------------------------------------------------------------ */
/* Full API                                                           */
/* ------------------------------------------------------------------ */

static void test_api(void) {
    static poly plaintext;
    static poly ciphertext;
    static poly key;
    uint64_t nonce;
    uint64_t block_ctr;
    uint32_t seed[2] = {1, 1};
    int i;

    for (i = 0; i < N; i++) {
        plaintext.coeffs[i] = 1 % Q;
    }

    BENCH_INIT()

    BENCH_START()
    for (i = 0; i < TEST_NUM; i++) {
        rubato_key_gen(&key, &nonce, &block_ctr);
    }
    BENCH_END_SHIFT_COL(RUBATO_KEY_GEN, LOG_TEST_NUM);

    BENCH_START()
    for (i = 0; i < TEST_NUM; i++) {
        rubato_encrypt(&ciphertext, &plaintext, &key, nonce, block_ctr);
        (void) ciphertext;
    }
    BENCH_END_SHIFT_COL(RUBATO_ENCRYPT, LOG_TEST_NUM);

    x2x_seed(seed);
    BENCH_START()
    for (i = 0; i < TEST_NUM; i++) {
        masked_rubato_encrypt(&ciphertext, &plaintext, &key, nonce, block_ctr);
        (void) ciphertext;
    }
    BENCH_END_SHIFT_COL(MASKED_RUBATO_ENCRYPT, LOG_TEST_NUM);
}

/* ------------------------------------------------------------------ */
/* Unmasked building blocks (one call each)                           */
/* ------------------------------------------------------------------ */

static void rubato_layer_benchmark(void) {
    static poly a, b, c, d;
    BENCH_INIT()

    init_poly(&a, 1);
    init_poly(&b, 2);
    init_poly(&c, 3);

    BENCH_START()
    poly_init_q();
    BENCH_END_COL(POLY_INIT_Q)

    poly_init_q();
    BENCH_START()
    poly_add(&d, &a, &b);
    BENCH_END_COL(POLY_ADD)

    poly_init_q();
    BENCH_START()
    poly_sub(&d, &a, &b);
    BENCH_END_COL(POLY_SUB)

    poly_init_q();
    BENCH_START()
    poly_pointwise(&d, &a, &b);
    BENCH_END_COL(POLY_POINTWISE)

    poly_init_q();
    BENCH_START()
    poly_mult_add(&d, &a, &b, &c);
    BENCH_END_COL(POLY_MULT_ADD)

    poly_init_q();
    BENCH_START()
    poly_uniform(&d, TEST_NONCE, TEST_BLOCK_CTR, 0);
    BENCH_END_COL(POLY_UNIFORM)

    poly_init_q();
    BENCH_START()
    poly_getnoise(&d, TEST_NONCE, TEST_BLOCK_CTR, RUBATO_R + 1);
    BENCH_END_COL(POLY_GETNOISE)

    poly_init_q();
    BENCH_START()
    rubato_linear_layer(&d, &a);
    BENCH_END_COL(LINEAR_LAYER)

    poly_init_q();
    BENCH_START()
    rubato_sbox_feistel(&d, &a);
    BENCH_END_COL(RUBATO_SBOX_FEISTEL)
}

/* ------------------------------------------------------------------ */
/* Masked building blocks (one call each)                             */
/* ------------------------------------------------------------------ */

static void masked_rubato_layer_benchmark(void) {
    static poly a, u;
    static masked_poly ma, mb, mc, md;
    uint32_t seed[2] = {5, 7};
    BENCH_INIT()

    x2x_seed(seed);
    init_poly(&a, 1);
    init_poly(&u, 4);

    poly_init_q();
    BENCH_START()
    masked_poly_mask(&ma, &a);
    BENCH_END_COL(MASKED_POLY_MASK)

    masked_poly_mask(&mb, &u);
    masked_poly_mask(&mc, &a);

    poly_init_q();
    BENCH_START()
    masked_poly_unmask(&a, &ma);
    BENCH_END_COL(MASKED_POLY_UNMASK)

    poly_init_q();
    BENCH_START()
    masked_poly_add(&md, &ma, &mb);
    BENCH_END_COL(MASKED_POLY_ADD)

    poly_init_q();
    BENCH_START()
    masked_poly_mult_mm(&md, &ma, &mb);
    BENCH_END_COL(MASKED_POLY_MULT_MM)

    poly_init_q();
    BENCH_START()
    masked_poly_mult_add_umm(&md, &u, &ma, &mb);
    BENCH_END_COL(MASKED_POLY_MULT_ADD_UMM)

    poly_init_q();
    BENCH_START()
    masked_poly_mac(&md, &ma, &mb, &mc);
    BENCH_END_COL(MASKED_POLY_MAC)

    poly_init_q();
    BENCH_START()
    masked_poly_getnoise(&md, TEST_NONCE, TEST_BLOCK_CTR, RUBATO_R + 1);
    BENCH_END_COL(MASKED_POLY_GETNOISE)

    poly_init_q();
    BENCH_START()
    masked_rubato_sbox_feistel(&md, &ma);
    BENCH_END_COL(MASKED_SBOX_FEISTEL)
}

/* ------------------------------------------------------------------ */
/* Keccak / XOF                                                       */
/* ------------------------------------------------------------------ */

static void xof_benchmark(void) {
    static uint32_t buf[(RUBATO_STREAM_BLOCKBYTES * 2) / 4];
    static uint32_t buf1[(RUBATO_STREAM_BLOCKBYTES * 2) / 4];
    BENCH_INIT()

    BENCH_START()
    rubato_stream_init(TEST_NONCE, TEST_BLOCK_CTR, 0);
    BENCH_END_COL(XOF_INIT)

    BENCH_START()
    rubato_stream_squeeze((uint8_t *)buf, 4 * N);
    BENCH_END_COL(XOF_SQUEEZE_4N_BYTES)

    rubato_stream_init(TEST_NONCE, TEST_BLOCK_CTR, 0);
    BENCH_START()
    rubato_stream_squeezeblocks((uint8_t *)buf, 2);
    BENCH_END_COL(XOF_SQUEEZEBLOCKS_2)

    BENCH_START()
    masked_rubato_stream_init(TEST_NONCE, TEST_BLOCK_CTR, 0);
    BENCH_END_COL(MASKED_XOF_INIT)

    BENCH_START()
    masked_rubato_stream_squeeze((uint8_t *)buf, (uint8_t *)buf1, 4 * N);
    BENCH_END_COL(MASKED_XOF_SQUEEZE_4N)
}

int main() {
    uint32_t seed[2] = {2, 3};
    x2x_seed(seed);

    print_config();

    BENCH_LINE();
    BENCH_LINE();
    BENCH_TITLE("Rubato");
    BENCH_LINE();
    BENCH_LINE();
    BENCH_HEADER();
    BENCH_LINE();

    test_api();
    BENCH_LINE();

    print_string("\n========== LAYER BENCHMARKS ==========\n\n");
    rubato_layer_benchmark();
    BENCH_LINE();

    print_string("\n========== MASKED LAYER BENCHMARKS ==========\n\n");
    masked_rubato_layer_benchmark();
    BENCH_LINE();

    print_string("\n========== XOF BENCHMARKS ==========\n\n");
    xof_benchmark();

    BENCH_LINE();
    BENCH_LINE();
    print_string("Finished\n");
}
