#include <stdint.h>
#include <stddef.h>
#include "params.h"
#include "rubato_soft.h"
#ifdef MASKING_EN
#include "masked_rubato_soft.h"
#endif


void test() {
    poly key;
    poly plaintext, ciphertext;
    uint64_t nonce = 0x123456789ULL;
    uint64_t block_ctr = 0x0ULL;
    size_t i;

    for (i = 0; i < N; i++) {
        key.coeffs[i] = 1;
    }
    (void) plaintext;

#ifdef MASKING_EN
    masked_rubato_soft_encrypt(&ciphertext, &plaintext, &key, nonce, block_ctr);
#else
    rubato_soft_encrypt(&ciphertext, &plaintext, &key, nonce, block_ctr);
#endif
    (void) ciphertext;
}


int main() {
    test();
}
