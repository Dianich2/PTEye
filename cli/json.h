// SPDX-License-Identifier: GPL-2.0-only

#ifndef PTEYE_JSON_H
#define PTEYE_JSON_H

#include "../include/pteye_ioctl.h"
#include <stdbool.h>
#include <stddef.h>

void pteye_print_json(
    const struct pteye_header* header,
    const struct pteye_page* pages,
    size_t displayed_count,
    bool summary_only
);

#endif
