PROJ = rubato_time_perf

TOOLCHAIN_DIR = ../../../../sdk/toolchain

LIB_DIR = ../../../../sdk/lib

RUBATO_DIR = ../../../src/rubato

SRC =  main.c
SRC += $(RUBATO_DIR)/cbd.c
SRC += $(RUBATO_DIR)/masked_cbd.c
SRC += $(RUBATO_DIR)/masked_gadgets.c
SRC += $(RUBATO_DIR)/masked_rubato.c
SRC += $(RUBATO_DIR)/masked_poly.c
SRC += $(RUBATO_DIR)/rubato.c
SRC += $(RUBATO_DIR)/poly.c
SRC += $(RUBATO_DIR)/symmetric.c
INC = -I$(RUBATO_DIR)
INC += -I../../../common

OBJ_DUMP = 1 # Uncomment if disassembly is needed

CFLAGS += -DSDK_BENCHMARK_ENABLED

OPTIMIZATION = -O3 # Default is -O0


include $(TOOLCHAIN_DIR)/makefile
