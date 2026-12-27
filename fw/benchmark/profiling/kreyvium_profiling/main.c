#include <stdio.h>
#include <stdint.h>
#include <stddef.h>
#include "x2x.h"
#include "util.h"
#include "benchmark.h"
#include "timer.h"
#include "params.h"
#include "kreyvium.h"
#include "masked_kreyvium.h"


#define LOG_TEST_NUM 0
#define TEST_NUM (1 << LOG_TEST_NUM)

#define TEST_LEN 128     // number of 32-bit words


extern unsigned int x2x_cc;


void reset_modules_cc() {
    x2x_cc = 0;
}


void print_modules_cc(unsigned int time) {
    BENCH_END_SHIFT_COL_T(X2X, LOG_TEST_NUM, x2x_cc);
    time = time - x2x_cc;
    BENCH_END_SHIFT_COL_T(SW, LOG_TEST_NUM, time);
}

void test_api() {
    static uint32_t plaintext[TEST_LEN];
    static uint32_t ciphertext[TEST_LEN];
    uint32_t key[KREYVIUM_KEY_WORDS];
    uint32_t iv[KREYVIUM_IV_WORDS];
    int i;

    kreyvium_key_gen(key, iv);
    for (i = 0; i < TEST_LEN; i++) {
        plaintext[i] = i;
    }

    BENCH_INIT()
    BENCH_LINE();
    reset_modules_cc();
    BENCH_START()
    for (i = 0; i < TEST_NUM; i++) {
        kreyvium_encrypt(ciphertext, plaintext, TEST_LEN, key, iv);
        (void) ciphertext;
    }
    BENCH_END_SHIFT_COL(KREYVIUM_ENCRYPT, LOG_TEST_NUM);
    print_modules_cc(time);
    BENCH_LINE();

    BENCH_LINE();
    reset_modules_cc();
    BENCH_START()
    for (i = 0; i < TEST_NUM; i++) {
        masked_kreyvium_encrypt(ciphertext, plaintext, TEST_LEN, key, iv);
        (void) ciphertext;
    }
    BENCH_END_SHIFT_COL(MASKED_KREYVIUM_ENCRYPT, LOG_TEST_NUM);
    print_modules_cc(time);
    BENCH_LINE();
}

int main() {

    uint32_t seed[2] = {1, 1};
    x2x_seed(seed);

    BENCH_LINE();
    BENCH_LINE();
    BENCH_TITLE("Kreyvium");
    BENCH_LINE();
    BENCH_LINE();
    BENCH_HEADER();
    BENCH_LINE();

    test_api();
    BENCH_LINE();

    print_string("Finished\n");

}
