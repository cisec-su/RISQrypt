PROJ = kreyvium_test

TOOLCHAIN_DIR = ../../../sdk/toolchain

LIB_DIR = ../../../sdk/lib

KREYVIUM_DIR = ../../src/kreyvium

SRC =  main.c
SRC += $(KREYVIUM_DIR)/kreyvium.c
SRC += $(KREYVIUM_DIR)/masked_kreyvium.c
SRC += $(KREYVIUM_DIR)/params.h
SRC += ../../common/unity.c

INC = -I$(KREYVIUM_DIR)
INC += -I../../common

CFLAGS += -DBUSY_CHECK_DIS


OBJ_DUMP = 1 # Uncomment if disassembly is needed

# Optimization level
OPTIMIZATION = -O3 # Default is -O0

include $(TOOLCHAIN_DIR)/makefile
