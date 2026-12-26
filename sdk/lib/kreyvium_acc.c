#include "kreyvium_acc.h"
#include "risqrypt.h"
#include "sdk_benchmark.h"


unsigned int kreyvium_cc = 0;


int kreyvium_acc_init(const uint32_t key[4], const uint32_t iv[4]) {

    unsigned int i;

    BENCH_START(kreyvium_cc);

#ifndef BUSY_CHECK_DIS
    if ((KREYVIUM_REGS->ctrl & KREYVIUM_CTRL_BUSY_V)) {
        return -1;
    }
#endif

    for (i = 0; i < 4; i++) {
        KREYVIUM_REGS->key[i] = key[i];
        KREYVIUM_REGS->iv[i] = iv[i];
    }

    KREYVIUM_REGS->ctrl = KREYVIUM_CTRL_START_V;
    while(!(KREYVIUM_REGS->ctrl & KREYVIUM_CTRL_VALID_V));

    BENCH_END(kreyvium_cc);

    return 0;
}


int kreyvium_acc_generate(uint32_t *dst, unsigned int len) {

    unsigned int i;

    BENCH_START(kreyvium_cc);

#ifndef BUSY_CHECK_DIS
    if (!(KREYVIUM_REGS->ctrl & KREYVIUM_CTRL_VALID_V)) {
        return -1;
    }
#endif

    for (i = 0; i < len; i++) {
        dst[i] = KREYVIUM_REGS->data;
        KREYVIUM_REGS->ctrl = KREYVIUM_CTRL_NEXT_V;
    }

    BENCH_END(kreyvium_cc);

    return 0;
}
