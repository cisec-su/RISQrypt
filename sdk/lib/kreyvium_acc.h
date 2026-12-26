#ifndef KREYVIUM_ACC_H
#define KREYVIUM_ACC_H


#include <stdint.h>


int kreyvium_acc_init(const uint32_t key[4], const uint32_t iv[4]);


int kreyvium_acc_generate(uint32_t *dst, unsigned int len);


#endif
