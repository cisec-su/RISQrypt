#ifndef KREYVIUM_REGS_H
#define KREYVIUM_REGS_H


#include <stdint.h>


typedef volatile uint32_t IO;

typedef volatile uint32_t I;

typedef const volatile uint32_t O;


typedef struct
{
    IO ctrl;                     // BASE_ADDR + 0x0000
    O data;                      // BASE_ADDR + 0x0004
    O rfu_0x08[2];               // BASE_ADDR + 0x0008 to BASE_ADDR + 0x000C
    I key[4];                    // BASE_ADDR + 0x0010 to BASE_ADDR + 0x001C
    I iv[4];                     // BASE_ADDR + 0x0020 to BASE_ADDR + 0x002C
} kreyvium_regs_t;


#define KREYVIUM_CTRL_START_S     ((uint32_t) 0)
#define KREYVIUM_CTRL_START_M     ((uint32_t) 0x1)
#define KREYVIUM_CTRL_START_V     (KREYVIUM_CTRL_START_M << KREYVIUM_CTRL_START_S)

#define KREYVIUM_CTRL_NEXT_S      ((uint32_t) 1)
#define KREYVIUM_CTRL_NEXT_M      ((uint32_t) 0x1)
#define KREYVIUM_CTRL_NEXT_V      (KREYVIUM_CTRL_NEXT_M << KREYVIUM_CTRL_NEXT_S)

#define KREYVIUM_CTRL_BUSY_S      ((uint32_t) 30)
#define KREYVIUM_CTRL_BUSY_M      ((uint32_t) 0x1)
#define KREYVIUM_CTRL_BUSY_V      (KREYVIUM_CTRL_BUSY_M << KREYVIUM_CTRL_BUSY_S)

#define KREYVIUM_CTRL_VALID_S     ((uint32_t) 31)
#define KREYVIUM_CTRL_VALID_M     ((uint32_t) 0x1)
#define KREYVIUM_CTRL_VALID_V     (KREYVIUM_CTRL_VALID_M << KREYVIUM_CTRL_VALID_S)


#endif // KREYVIUM_REGS_H
