PROJ = kreyvium_sw_code_size

TOOLCHAIN_DIR = ../../../../sdk/toolchain

LIB_DIR = ../../../../sdk/lib

KREYVIUM_SW_DIR = ../../../src/kreyvium_sw

SRC =  main.c
SRC += $(KREYVIUM_SW_DIR)/kreyvium_soft.c

ifdef MASKING_EN
SRC += $(KREYVIUM_SW_DIR)/masked_kreyvium_soft.c
CFLAGS += -DMASKING_EN
endif

INC = -I$(KREYVIUM_SW_DIR)


OBJ_DUMP = 1 # Uncomment if disassembly is needed

OPTIMIZATION = -O3 # Default is -O0


include $(TOOLCHAIN_DIR)/makefile
