// SPDX-License-Identifier: GPL-2.0-only

#ifndef PTEYE_OPTIONS_H
#define PTEYE_OPTIONS_H

#include <linux/types.h>
#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>

#define PTEYE_VERSION "0.8.0"

struct pteye_options {
    __s32 pid;
    bool no_color;
    bool no_banner;
    bool summary;
    bool json;
    size_t limit;
    uint8_t flags_mask;
};

int pteye_parse_options(int argc, char* argv[], struct pteye_options* options);
void pteye_print_help(bool use_color);
void pteye_print_version(bool use_color);

#endif
