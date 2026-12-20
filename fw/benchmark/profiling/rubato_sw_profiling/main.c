#include <stdio.h>
#include <stdint.h>
#include <stddef.h>
#include "util.h"
#include "benchmark.h"
#include "timer.h"
#include "params.h"
#include "rubato_soft.h"
#include "poly_soft.h"
#include "masked_rubato_soft.h"


#define LOG_TEST_NUM 0
#define TEST_NUM (1 << LOG_TEST_NUM)

#define TEST_NONCE      0x123456789ULL
#define TEST_BLOCK_CTR  0x0ULL

void test_api() {
    static poly plaintext;
    static poly ciphertext;
    static poly key;
    int i;

    for (i = 0; i < N; i++) {
        plaintext.coeffs[i] = 1 % Q;
        key.coeffs[i] = 1 % Q;
    }

    BENCH_INIT()
    BENCH_LINE();
    BENCH_START()
    for (i = 0; i < TEST_NUM; i++) {
        rubato_soft_encrypt(&ciphertext, &plaintext, &key, TEST_NONCE, TEST_BLOCK_CTR);
        (void) ciphertext;
    }
    BENCH_END_SHIFT_COL(RUBATO_SOFT_ENCRYPT, LOG_TEST_NUM);
    BENCH_LINE();

    BENCH_LINE();
    BENCH_START()
    for (i = 0; i < TEST_NUM; i++) {
        masked_rubato_soft_encrypt(&ciphertext, &plaintext, &key, TEST_NONCE, TEST_BLOCK_CTR);
        (void) ciphertext;
    }
    BENCH_END_SHIFT_COL(MASKED_RUBATO_SOFT_ENCRYPT, LOG_TEST_NUM);
    BENCH_LINE();
}


/* One call of each layer used by rubato_soft_encrypt */
void test_layers() {
    static poly coeffs[RUBATO_R + 1];
    static poly a, b, c, d;
    size_t i;

    for (i = 0; i < N; i++) {
        a.coeffs[i] = (int32_t)((i + 1) % Q);
        b.coeffs[i] = (int32_t)((7 * i + 3) % Q);
        c.coeffs[i] = (int32_t)((5 * i + 2) % Q);
    }

    BENCH_INIT()

    BENCH_START()
    rubato_soft_sampling(coeffs, TEST_NONCE, TEST_BLOCK_CTR);
    BENCH_END_COL(RUBATO_SOFT_SAMPLING)

    BENCH_START()
    rubato_soft_getnoise(&d, TEST_NONCE, TEST_BLOCK_CTR, RUBATO_R + 1);
    BENCH_END_COL(RUBATO_SOFT_GETNOISE)

    BENCH_START()
    poly_soft_mult_add(&d, &a, &b, &c);
    BENCH_END_COL(POLY_SOFT_MULT_ADD)

    BENCH_START()
    rubato_soft_linear_layer(&d, &a);
    BENCH_END_COL(RUBATO_SOFT_LINEAR_LAYER)

    BENCH_START()
    rubato_soft_sbox_feistel(&d, &a);
    BENCH_END_COL(RUBATO_SOFT_SBOX_FEISTEL)
}


int main() {

    BENCH_LINE();
    BENCH_LINE();
    BENCH_TITLE("Rubato SW");
    BENCH_LINE();
    BENCH_LINE();
    BENCH_HEADER();
    BENCH_LINE();

    test_api();

    print_string("\n========== LAYERS (one call each) ==========\n\n");
    test_layers();
    BENCH_LINE();

    print_string("Finished\n");

}
