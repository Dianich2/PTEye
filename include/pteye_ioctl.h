// SPDX-License-Identifier: GPL-2.0-only

#ifndef PTEYE_IOCTL_H
#define PTEYE_IOCTL_H

#include <linux/ioctl.h>
#include <linux/types.h>

#define PTEYE_IOC_MAGIC 'P'
#define PTEYE_SET_PID _IOW(PTEYE_IOC_MAGIC, 1, __s32)

#define PTEYE_MAGIC 0x50544559
#define PTEYE_ABI_VERSION 1

#define PTEYE_MAX_PAGES 8192UL

struct pteye_header {
    __u32 magic;
    __u32 version;
    __s32 pid;
    __u32 levels;
    __u64 page_size;
    __u64 total_pages;
    __u64 page_count;
    __u32 vma_count;
    __u32 truncated;
};

struct pteye_page {
    __u64 vaddr;
    __u64 pfn;
    __u64 flags;
};

#endif