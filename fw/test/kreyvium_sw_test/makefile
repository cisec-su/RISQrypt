PROJ = kreyvium_sw_test

TOOLCHAIN_DIR = ../../../sdk/toolchain

LIB_DIR = ../../../sdk/lib

KREYVIUM_SW_DIR = ../../src/kreyvium_sw

SRC =  main.c
SRC += $(KREYVIUM_SW_DIR)/kreyvium_soft.c
SRC += $(KREYVIUM_SW_DIR)/masked_kreyvium_soft.c
SRC += ../../common/unity.c

INC = -I$(KREYVIUM_SW_DIR)
INC += -I../../common

CFLAGS += -DBUSY_CHECK_DIS


OBJ_DUMP = 1 # Uncomment if disassembly is needed

# Optimization level
OPTIMIZATION = -O3 # Default is -O0

include $(TOOLCHAIN_DIR)/makefile
