# SPDX-License-Identifier: GPL-2.0-only

ARCH ?= riscv
CROSS_COMPILE ?= $(CURDIR)/../edu-practice/output/toolchain/bin/riscv64-linux-
KDIR ?= $(CURDIR)/../edu-practice/linux
MODULE_DIR := $(CURDIR)/kernel

.PHONY: all module clean

all: module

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
