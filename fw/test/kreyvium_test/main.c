#include <stdint.h>
#include <stddef.h>
#include "params.h"
#include "x2x.h"
#include "util.h"
#include "timer.h"
#include "unity.h"
#include "benchmark.h"
#include "kreyvium.h"
#include "masked_kreyvium.h"

////////////////////////////////////////////////////////////////
/**
    key       = 00 01 .. 0F
    iv        = 10 11 .. 1F
    plaintext = 20 21 .. 6F
*/

#define TEST_LEN     KREYVIUM_BLOCK_WORDS //5      // one full x2x block and a partial one

static const uint32_t KREYVIUM_KEY[KREYVIUM_KEY_WORDS] = {
    0x00010203, 0x04050607, 0x08090a0b, 0x0c0d0e0f
};

static const uint32_t KREYVIUM_IV[KREYVIUM_IV_WORDS] = {
    0x10111213, 0x14151617, 0x18191a1b, 0x1c1d1e1f
};

static const uint32_t KREYVIUM_PLAINTEXT[20] = {
    0x20212223, 0x24252627, 0x28292a2b, 0x2c2d2e2f,
    0x30313233, 0x34353637, 0x38393a3b, 0x3c3d3e3f,
    0x40414243, 0x44454647, 0x48494a4b, 0x4c4d4e4f,
    0x50515253, 0x54555657, 0x58595a5b, 0x5c5d5e5f,
    0x60616263, 0x64656667, 0x68696a6b, 0x6c6d6e6f
};

static const uint32_t TEST_EXP_CIPHERTEXT[20] = {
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


void masked_kreyvium_test() {
    uint32_t ciphertext[TEST_LEN];

    BENCH_INIT()

    /* perform encryption */
    BENCH_START()
    masked_kreyvium_encrypt(ciphertext, KREYVIUM_PLAINTEXT, TEST_LEN, KREYVIUM_KEY, KREYVIUM_IV);
    BENCH_END(MASKED_KREYVIUM_ENCRYPT)

    // print_u32_arr(ciphertext, TEST_LEN);
    TEST_ASSERT_EQUAL_HEX32_ARRAY(TEST_EXP_CIPHERTEXT, ciphertext, TEST_LEN);

    /* the same call decrypts, in place */
    masked_kreyvium_encrypt(ciphertext, ciphertext, TEST_LEN, KREYVIUM_KEY, KREYVIUM_IV);
    TEST_ASSERT_EQUAL_HEX32_ARRAY(KREYVIUM_PLAINTEXT, ciphertext, TEST_LEN);
}

void kreyvium_test() {
    uint32_t ciphertext[TEST_LEN];

    BENCH_INIT()

    /* perform encryption */
    BENCH_START()
    kreyvium_encrypt(ciphertext, KREYVIUM_PLAINTEXT, TEST_LEN, KREYVIUM_KEY, KREYVIUM_IV);
    BENCH_END(KREYVIUM_ENCRYPT)

    // print_u32_arr(ciphertext, TEST_LEN);
    TEST_ASSERT_EQUAL_HEX32_ARRAY(TEST_EXP_CIPHERTEXT, ciphertext, TEST_LEN);

    /* the same call decrypts, in place */
    kreyvium_encrypt(ciphertext, ciphertext, TEST_LEN, KREYVIUM_KEY, KREYVIUM_IV);
    TEST_ASSERT_EQUAL_HEX32_ARRAY(KREYVIUM_PLAINTEXT, ciphertext, TEST_LEN);
}

/* cycles of the initialization and of one 16-word block, the initialization rounds run in the first block */
void kreyvium_cycles_test() {
    uint32_t dst_0[KREYVIUM_BLOCK_WORDS];
    uint32_t dst_1[KREYVIUM_BLOCK_WORDS];

    BENCH_INIT()

    BENCH_START()
    x2x_kreyvium_unmasked_init(KREYVIUM_KEY, KREYVIUM_IV);
    BENCH_END(KREYVIUM_INIT)

    BENCH_START()
    x2x_kreyvium_unmasked(dst_0, dst_1, (uint32_t *)KREYVIUM_PLAINTEXT, KREYVIUM_BLOCK_WORDS);
    BENCH_END(KREYVIUM)

    TEST_ASSERT_EQUAL_HEX32_ARRAY(TEST_EXP_CIPHERTEXT, dst_0, KREYVIUM_BLOCK_WORDS);
}

void masked_kreyvium_cycles_test() {
    uint32_t key_0[KREYVIUM_KEY_WORDS];
    uint32_t key_1[KREYVIUM_KEY_WORDS];
    uint32_t share_0[KREYVIUM_BLOCK_WORDS];
    uint32_t share_1[KREYVIUM_BLOCK_WORDS];
    size_t i;

    BENCH_INIT()

    masked_kreyvium_mask_key(key_0, key_1, KREYVIUM_KEY);
    for (i = 0; i < KREYVIUM_BLOCK_WORDS; i++) {
        share_1[i] = 0;
    }

    BENCH_START()
    x2x_kreyvium_init(key_0, key_1, KREYVIUM_IV);
    BENCH_END(MASKED_KREYVIUM_INIT)

    BENCH_START()
    x2x_kreyvium(share_0, share_1, (uint32_t *)KREYVIUM_PLAINTEXT, share_1, KREYVIUM_BLOCK_WORDS);
    BENCH_END(MASKED_KREYVIUM)

    for (i = 0; i < KREYVIUM_BLOCK_WORDS; i++) {
        share_0[i] ^= share_1[i];
    }
    TEST_ASSERT_EQUAL_HEX32_ARRAY(TEST_EXP_CIPHERTEXT, share_0, KREYVIUM_BLOCK_WORDS);
}

int main() {

    uint32_t seed[2] = {1, 1};
    UnityBegin("main.c");
    x2x_seed(seed);
    print_string("\n --- Kreyvium Test Start --- \n");
    RUN_TEST(kreyvium_test);
    RUN_TEST(masked_kreyvium_test);
    RUN_TEST(kreyvium_cycles_test);
    RUN_TEST(masked_kreyvium_cycles_test);
    return(UnityEnd());
}
