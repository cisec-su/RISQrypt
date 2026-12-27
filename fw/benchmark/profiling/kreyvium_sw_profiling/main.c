#include <stdio.h>
#include <stdint.h>
#include <stddef.h>
#include "util.h"
#include "benchmark.h"
#include "timer.h"
#include "params.h"
#include "kreyvium_soft.h"
#include "masked_kreyvium_soft.h"


#define LOG_TEST_NUM 0
#define TEST_NUM (1 << LOG_TEST_NUM)

#define TEST_LEN 128     // number of 32-bit words

void test_api() {
    static uint32_t plaintext[TEST_LEN];
    static uint32_t ciphertext[TEST_LEN];
    uint32_t key[KREYVIUM_KEY_WORDS];
    uint32_t iv[KREYVIUM_IV_WORDS];
    int i;

    for (i = 0; i < KREYVIUM_KEY_WORDS; i++) {
        key[i] = 1;
        iv[i] = 1;
    }
    for (i = 0; i < TEST_LEN; i++) {
        plaintext[i] = i;
    }

    BENCH_INIT()
    BENCH_LINE();
    BENCH_START()
    for (i = 0; i < TEST_NUM; i++) {
        kreyvium_soft_encrypt(ciphertext, plaintext, TEST_LEN, key, iv);
        (void) ciphertext;
    }
    BENCH_END_SHIFT_COL(KREYVIUM_SOFT_ENCRYPT, LOG_TEST_NUM);
    BENCH_LINE();

    BENCH_LINE();
    BENCH_START()
    for (i = 0; i < TEST_NUM; i++) {
        masked_kreyvium_soft_encrypt(ciphertext, plaintext, TEST_LEN, key, iv);
        (void) ciphertext;
    }
    BENCH_END_SHIFT_COL(MASKED_KREYVIUM_SOFT_ENC, LOG_TEST_NUM);
    BENCH_LINE();
}


/* One call of each function used by the encryption */
void test_functions() {
    static kreyvium_state state;
    static masked_kreyvium_state m_state;
    static uint32_t ks_0[TEST_LEN];
    static uint32_t ks_1[TEST_LEN];
    const uint32_t key[KREYVIUM_KEY_WORDS] = {1, 1, 1, 1};
    const uint32_t iv[KREYVIUM_IV_WORDS] = {1, 1, 1, 1};

    BENCH_INIT()

    BENCH_START()
    kreyvium_soft_init(&state, key, iv);
    BENCH_END_COL(KREYVIUM_SOFT_INIT)

    BENCH_START()
    kreyvium_soft_generate(&state, ks_0, TEST_LEN);
    BENCH_END_COL(KREYVIUM_SOFT_GENERATE)

    BENCH_START()
    masked_kreyvium_soft_init(&m_state, key, iv);
    BENCH_END_COL(MASKED_KREYVIUM_SOFT_INIT)

    BENCH_START()
    masked_kreyvium_soft_generate(&m_state, ks_0, ks_1, TEST_LEN);
    BENCH_END_COL(MASKED_KREYVIUM_SOFT_GEN)
}

int main() {

    BENCH_LINE();
    BENCH_LINE();
    BENCH_TITLE("Kreyvium SW");
    BENCH_LINE();
    BENCH_LINE();
    BENCH_HEADER();
    BENCH_LINE();

    test_api();

    print_string("\n========== FUNCTIONS (one call each) ==========\n\n");
    test_functions();
    BENCH_LINE();

    print_string("Finished\n");

}
