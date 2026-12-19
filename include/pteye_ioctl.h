// SPDX-License-Identifier: GPL-2.0-only

#ifndef PTEYE_IOCTL_H
#define PTEYE_IOCTL_H

#include <linux/ioctl.h>
#include <linux/types.h>

#define PTEYE_IOC_MAGIC 'P'
#define PTEYE_SET_PID _IOW(PTEYE_IOC_MAGIC, 1, __s32)

#endif