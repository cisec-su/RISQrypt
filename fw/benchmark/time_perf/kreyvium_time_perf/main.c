#include <stdio.h>
#include <stdint.h>
#include <stddef.h>
#include "params.h"
#include "x2x.h"
#include "util.h"
#include "timer.h"
#include "benchmark.h"
#include "kreyvium.h"
#include "masked_kreyvium.h"

#define LOG_TEST_NUM 0
#define TEST_NUM (1 << LOG_TEST_NUM)

#define TEST_LEN 128     // number of 32-bit words

/* ------------------------------------------------------------------ */
/* Full API                                                           */
/* ------------------------------------------------------------------ */

static void test_api(void) {
    static uint32_t plaintext[TEST_LEN];
    static uint32_t ciphertext[TEST_LEN];
    uint32_t key[KREYVIUM_KEY_WORDS];
    uint32_t iv[KREYVIUM_IV_WORDS];
    uint32_t seed[2] = {1, 1};
    int i;

    for (i = 0; i < TEST_LEN; i++) {
        plaintext[i] = i;
    }

    BENCH_INIT()

    BENCH_START()
    for (i = 0; i < TEST_NUM; i++) {
        kreyvium_key_gen(key, iv);
    }
    BENCH_END_SHIFT_COL(KREYVIUM_KEY_GEN, LOG_TEST_NUM);

    BENCH_START()
    for (i = 0; i < TEST_NUM; i++) {
        kreyvium_encrypt(ciphertext, plaintext, TEST_LEN, key, iv);
    }
    BENCH_END_SHIFT_COL(KREYVIUM_ENCRYPT, LOG_TEST_NUM);

    x2x_seed(seed);
    BENCH_START()
    for (i = 0; i < TEST_NUM; i++) {
        masked_kreyvium_encrypt(ciphertext, plaintext, TEST_LEN, key, iv);
    }
    BENCH_END_SHIFT_COL(MASKED_KREYVIUM_ENCRYPT, LOG_TEST_NUM);
}

/* ------------------------------------------------------------------ */
/* Building blocks (one call each)                                    */
/* ------------------------------------------------------------------ */

static void kreyvium_function_benchmark(void) {
    static uint32_t src[TEST_LEN];
    static uint32_t dst_0[TEST_LEN];
    static uint32_t dst_1[TEST_LEN];
    uint32_t key[KREYVIUM_KEY_WORDS];
    uint32_t key_0[KREYVIUM_KEY_WORDS];
    uint32_t key_1[KREYVIUM_KEY_WORDS];
    uint32_t iv[KREYVIUM_IV_WORDS];
    BENCH_INIT()

    kreyvium_key_gen(key, iv);

    // the key is loaded with the first operation after init, so it includes the initialization rounds
    BENCH_START()
    x2x_kreyvium_unmasked_init(key, iv);
    BENCH_END_COL(X2X_KREYVIUM_UMSK_INIT)

    BENCH_START()
    x2x_kreyvium_unmasked(dst_0, dst_1, src, TEST_LEN);
    BENCH_END_COL(X2X_KREYVIUM_UMSK_FIRST)

    BENCH_START()
    x2x_kreyvium_unmasked(dst_0, dst_1, src, TEST_LEN);
    BENCH_END_COL(X2X_KREYVIUM_UMSK_NEXT)

    BENCH_START()
    masked_kreyvium_mask_key(key_0, key_1, key);
    BENCH_END_COL(MASKED_KREYVIUM_MASK_KEY)

    BENCH_START()
    x2x_kreyvium_init(key_0, key_1, iv);
    BENCH_END_COL(X2X_KREYVIUM_INIT)

    BENCH_START()
    x2x_kreyvium(dst_0, dst_1, src, src, TEST_LEN);
    BENCH_END_COL(X2X_KREYVIUM_FIRST)

    BENCH_START()
    x2x_kreyvium(dst_0, dst_1, src, src, TEST_LEN);
    BENCH_END_COL(X2X_KREYVIUM_NEXT)
}

int main() {
    uint32_t seed[2] = {2, 3};
    x2x_seed(seed);

    print_string("Message length (words): ");
    print_u32_int(TEST_LEN);
    print_string("\n");

    BENCH_LINE();
    BENCH_LINE();
    BENCH_TITLE("Kreyvium");
    BENCH_LINE();
    BENCH_LINE();
    BENCH_HEADER();
    BENCH_LINE();

    test_api();
    BENCH_LINE();

    print_string("\n========== FUNCTION BENCHMARKS ==========\n\n");
    kreyvium_function_benchmark();

    BENCH_LINE();
    BENCH_LINE();
    print_string("Finished\n");
}
