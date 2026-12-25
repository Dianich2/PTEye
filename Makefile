# SPDX-License-Identifier: GPL-2.0-only

ARCH ?= riscv
CROSS_COMPILE ?= $(CURDIR)/../edu-practice/output/toolchain/bin/riscv64-linux-
KDIR ?= $(CURDIR)/../edu-practice/linux
MODULE_DIR := $(CURDIR)/kernel
CLI_DIR := $(CURDIR)/cli
BIN_DIR := $(CURDIR)/bin
CLI_CC := $(CROSS_COMPILE)gcc
CLI_CFLAGS := -Wall -Wextra -O2 -g -static
CLI_SRCS := $(CLI_DIR)/pteye.c $(CLI_DIR)/render.c $(CLI_DIR)/options.c $(CLI_DIR)/json.c

.PHONY: all module clean cli

all: module cli

module:
	$(MAKE) -C $(KDIR) \
    ARCH=$(ARCH) \
    CROSS_COMPILE=$(CROSS_COMPILE) \
    M=$(MODULE_DIR) \
    modules

clean:
	$(MAKE) -C $(KDIR) \
	ARCH=$(ARCH) \
    CROSS_COMPILE=$(CROSS_COMPILE) \
	M=$(MODULE_DIR) \
	clean
	rm -f $(BIN_DIR)/pteye

cli:
	mkdir -p $(BIN_DIR)
	$(CLI_CC) $(CLI_CFLAGS) $(CLI_SRCS) -o $(BIN_DIR)/pteye
