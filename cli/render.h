// SPDX-License-Identifier: GPL-2.0-only

#ifndef PTEYE_RENDER_H
#define PTEYE_RENDER_H

    #include <stdbool.h>
    #include "../include/pteye_ioctl.h"
    #include "options.h"

    #define PTEYE_MAX_LEVELS 5

    void pteye_render(
        const struct pteye_header* header,
        const struct pteye_page* pages,
        size_t displayed_count,
        const struct pteye_options* options
    );

#endif
