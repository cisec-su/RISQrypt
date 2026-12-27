PROJ = kreyvium_code_size

TOOLCHAIN_DIR = ../../../../sdk/toolchain

LIB_DIR = ../../../../sdk/lib

KREYVIUM_DIR = ../../../src/kreyvium

SRC =  main.c
SRC += $(KREYVIUM_DIR)/kreyvium.c
SRC += $(KREYVIUM_DIR)/masked_kreyvium.c

INC = -I$(KREYVIUM_DIR)


OBJ_DUMP = 1 # Uncomment if disassembly is needed

ifdef MASKING_EN
CFLAGS += -DMASKING_EN
endif

OPTIMIZATION = -O3 # Default is -O0


include $(TOOLCHAIN_DIR)/makefile
