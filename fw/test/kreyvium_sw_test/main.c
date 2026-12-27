#include <stdint.h>
#include <stddef.h>
#include "params.h"
#include "util.h"
#include "timer.h"
#include "unity.h"
#include "benchmark.h"
#include "kreyvium_soft.h"
#include "masked_kreyvium_soft.h"

////////////////////////////////////////////////////////////////
/**
    key       = 00 01 .. 0F
    iv        = 10 11 .. 1F
    plaintext = 20 21 .. 6F
*/

#define TEST_LEN     20      // number of 32-bit words
#define KS_LEN       16      // keystream words of the cycle tests, same as one x2x block

static const uint32_t KREYVIUM_KEY[KREYVIUM_KEY_WORDS] = {
    0x00010203, 0x04050607, 0x08090a0b, 0x0c0d0e0f
};

static const uint32_t KREYVIUM_IV[KREYVIUM_IV_WORDS] = {
    0x10111213, 0x14151617, 0x18191a1b, 0x1c1d1e1f
};

static const uint32_t KREYVIUM_PLAINTEXT[TEST_LEN] = {
    0x20212223, 0x24252627, 0x28292a2b, 0x2c2d2e2f,
    0x30313233, 0x34353637, 0x38393a3b, 0x3c3d3e3f,
    0x40414243, 0x44454647, 0x48494a4b, 0x4c4d4e4f,
    0x50515253, 0x54555657, 0x58595a5b, 0x5c5d5e5f,
    0x60616263, 0x64656667, 0x68696a6b, 0x6c6d6e6f
};

static const uint32_t TEST_EXP_CIPHERTEXT[TEST_LEN] = {
    0x6a4821d0, 0x050fc3ad, 0x397530a3, 0x2a8a0ada,
    0x06cdccbc, 0x98dcc61b, 0xbce67bb9, 0x4ae6d66b,
    0xea1df4f8, 0xa67f5b49, 0x538ee8e5, 0x8ccf5e09,
    0xb966325d, 0x2d8019eb, 0xf805bbfc, 0x49cae415,
    0xc4ff65f1, 0x2453898e, 0x6379aed1, 0xaa7edb07
};


void setUp(void)
{
}

void tearDown(void)
{
}


void kreyvium_test() {
    uint32_t ciphertext[TEST_LEN];

    BENCH_INIT()

    /* perform encryption */
    BENCH_START()
    kreyvium_soft_encrypt(ciphertext, KREYVIUM_PLAINTEXT, TEST_LEN, KREYVIUM_KEY, KREYVIUM_IV);
    BENCH_END(KREYVIUM_SOFT_ENCRYPT)

    // print_u32_arr(ciphertext, TEST_LEN);
    TEST_ASSERT_EQUAL_HEX32_ARRAY(TEST_EXP_CIPHERTEXT, ciphertext, TEST_LEN);

    /* the same call decrypts, in place */
    kreyvium_soft_encrypt(ciphertext, ciphertext, TEST_LEN, KREYVIUM_KEY, KREYVIUM_IV);
    TEST_ASSERT_EQUAL_HEX32_ARRAY(KREYVIUM_PLAINTEXT, ciphertext, TEST_LEN);
}

void masked_kreyvium_test() {
    uint32_t ciphertext[TEST_LEN];

    BENCH_INIT()

    /* perform encryption */
    BENCH_START()
    masked_kreyvium_soft_encrypt(ciphertext, KREYVIUM_PLAINTEXT, TEST_LEN, KREYVIUM_KEY, KREYVIUM_IV);
    BENCH_END(MASKED_KREYVIUM_SOFT_ENCRYPT)

    // print_u32_arr(ciphertext, TEST_LEN);
    TEST_ASSERT_EQUAL_HEX32_ARRAY(TEST_EXP_CIPHERTEXT, ciphertext, TEST_LEN);

    /* the same call decrypts, in place */
    masked_kreyvium_soft_encrypt(ciphertext, ciphertext, TEST_LEN, KREYVIUM_KEY, KREYVIUM_IV);
    TEST_ASSERT_EQUAL_HEX32_ARRAY(KREYVIUM_PLAINTEXT, ciphertext, TEST_LEN);
}

/* cycles of the initialization and of KS_LEN keystream words */
void kreyvium_cycles_test() {
    kreyvium_state state;
    uint32_t ks[KS_LEN];
    size_t i;

    BENCH_INIT()

    BENCH_START()
    kreyvium_soft_init(&state, KREYVIUM_KEY, KREYVIUM_IV);
    BENCH_END(KREYVIUM_SOFT_INIT)

    BENCH_START()
    kreyvium_soft_generate(&state, ks, KS_LEN);
    BENCH_END(KREYVIUM_SOFT_GENERATE)

    for (i = 0; i < KS_LEN; i++) {
        ks[i] ^= KREYVIUM_PLAINTEXT[i];
    }
    TEST_ASSERT_EQUAL_HEX32_ARRAY(TEST_EXP_CIPHERTEXT, ks, KS_LEN);
}

void masked_kreyvium_cycles_test() {
    masked_kreyvium_state state;
    uint32_t ks_0[KS_LEN];
    uint32_t ks_1[KS_LEN];
    size_t i;

    BENCH_INIT()

    BENCH_START()
    masked_kreyvium_soft_init(&state, KREYVIUM_KEY, KREYVIUM_IV);
    BENCH_END(MASKED_KREYVIUM_SOFT_INIT)

    BENCH_START()
    masked_kreyvium_soft_generate(&state, ks_0, ks_1, KS_LEN);
    BENCH_END(MASKED_KREYVIUM_SOFT_GENERATE)

    for (i = 0; i < KS_LEN; i++) {
        ks_0[i] ^= ks_1[i] ^ KREYVIUM_PLAINTEXT[i];
    }
    TEST_ASSERT_EQUAL_HEX32_ARRAY(TEST_EXP_CIPHERTEXT, ks_0, KS_LEN);
}

int main() {
    UnityBegin("main.c");
    print_string("\n --- Kreyvium SW Test Start --- \n");
    RUN_TEST(kreyvium_test);
    RUN_TEST(masked_kreyvium_test);
    RUN_TEST(kreyvium_cycles_test);
    RUN_TEST(masked_kreyvium_cycles_test);
    return(UnityEnd());
}
