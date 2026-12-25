// SPDX-License-Identifier: GPL-2.0-only

#include "json.h"

#include <stddef.h>
#include <stdio.h>
#include <stdint.h>

static void pteye_format_flags(__u64 flags, char buffer[9]) {
    static const char short_flags_names[9] = "VRWXUGAD";

    for (int32_t i = 0; i < 8; i++) {
        bool is_active = flags & (1UL << i);

        if (is_active) {
            buffer[i] = short_flags_names[i];
        } else {
            buffer[i] = '-';
        }
    }

    buffer[8] = '\0';
}

static void pteye_print_json_page(const struct pteye_page* page) {
    char flags[9];

    pteye_format_flags(page->flags, flags);

    printf(
        "    {\n"
        "      \"vaddr\": \"0x%016llx\",\n"
        "      \"pfn\": \"0x%08llx\",\n"
        "      \"flags\": \"%s\"\n"
        "    }",
        page->vaddr,
        page->pfn,
        flags
    );
}

void pteye_print_json(const struct pteye_header* header, const struct pteye_page* pages, size_t displayed_count, bool summary_only) {
    __u32 mode = 12 + 9 * header->levels;

    printf(
        "{\n"
        "  \"pid\": %d,\n"
        "  \"architecture\": \"RISC-V 64\",\n"
        "  \"paging_mode\": \"Sv%u\",\n"
        "  \"levels\": %u,\n"
        "  \"page_size\": %llu,\n"
        "  \"vma_count\": %u,\n"
        "  \"total_pages\": %llu,\n"
        "  \"captured_pages\": %llu,\n"
        "  \"truncated\": %s",
        header->pid,
        mode,
        header->levels,
        header->page_size,
        header->vma_count,
        header->total_pages,
        header->page_count,
        header->truncated ? "true" : "false"
    );

    if (summary_only) {
        printf("\n}\n");
        return;
    }

    printf(
        ",\n"
        "  \"displayed_pages\": %zu,\n"
        "  \"pages\": [\n",
        displayed_count
    );

    for(size_t i = 0; i < displayed_count; i++) {
        pteye_print_json_page(&pages[i]);
        if (i + 1 < displayed_count) {
            printf(",\n");
        }
    }

    printf("\n  ]\n}\n");
}
