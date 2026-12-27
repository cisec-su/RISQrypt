PROJ = kreyvium_profiling

TOOLCHAIN_DIR = ../../../../sdk/toolchain

LIB_DIR = ../../../../sdk/lib

KREYVIUM_DIR = ../../../src/kreyvium

SRC =  main.c
SRC += $(KREYVIUM_DIR)/kreyvium.c
SRC += $(KREYVIUM_DIR)/masked_kreyvium.c

INC = -I$(KREYVIUM_DIR)
INC += -I../../../common

OBJ_DUMP = 1 # Uncomment if disassembly is needed

CFLAGS += -DSDK_BENCHMARK_ENABLED

OPTIMIZATION = -O3 # Default is -O0


include $(TOOLCHAIN_DIR)/makefile
