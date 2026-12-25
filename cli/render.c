// SPDX-License-Identifier: GPL-2.0-only

#include "render.h"
#include "colors.h"
#include "options.h"
#include "json.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>
#include <stdint.h>
#include <unistd.h>

#define PTEYE_INDEX_BITS 9
#define PTEYE_PAGE_SHIFT 12
#define PTEYE_INDEX_MASK 0x1FFULL

static __u32 pteye_get_idx(uint64_t vaddr, __u32 levels, __u32 depth) {
    __u32 shift = PTEYE_PAGE_SHIFT + PTEYE_INDEX_BITS * (levels - depth - 1);
    __u32 idx = (vaddr >> shift) & PTEYE_INDEX_MASK;

    return idx;
}

static const char* pteye_level_name(__u32 levels, __u32 depth) {
    static const char *const table[3][PTEYE_MAX_LEVELS] = {
        { "PGD", "PMD", "PTE" },
        { "PGD", "PUD", "PMD", "PTE" },
        { "PGD", "P4D", "PUD", "PMD", "PTE" }
    };

    if (levels < 3 || levels > PTEYE_MAX_LEVELS)
        return "UNKNOWN";

    if (depth >= levels)
        return "UNKNOWN";

    return table[levels - 3][depth];

}

static void pteye_print_flags(__u64 flags, bool use_color) {
    static const char short_flags_names[9] = "VRWXUGAD";
    const char* color;
    char symbol;
    printf("[");

    for (int32_t i = 0; i < 8; i++) {
        bool is_active = flags & (1UL << i);

        if (is_active) {
            color = COLOR_ACTIVE;
            symbol = short_flags_names[i];
        } else {
            color = COLOR_INACTIVE;
            symbol = '-';
        }

        printf("%s%c%s", COLOR(use_color, color), symbol, COLOR(use_color, COLOR_RESET));
    }

    printf("]");
}

static const char* pteye_level_color(__u32 levels, __u32 depth) {
    static const char *const color_table[3][PTEYE_MAX_LEVELS] = {
        { COLOR_PGD, COLOR_PMD, COLOR_PTE },
        { COLOR_PGD, COLOR_PUD, COLOR_PMD, COLOR_PTE },
        { COLOR_PGD, COLOR_P4D, COLOR_PUD, COLOR_PMD, COLOR_PTE }
    };

    if (levels < 3 || levels > PTEYE_MAX_LEVELS)
        return COLOR_RESET;

    if (depth >= levels)
        return COLOR_RESET;

    return color_table[levels - 3][depth];
}

static void pteye_print_tree(
    const struct pteye_page* pages,
    size_t begin,
    size_t end,
    __u32 levels,
    __u32 depth,
    bool* has_next,
    bool use_color
) {
    size_t i = begin;

    while (i < end) {
        __u32 idx = pteye_get_idx(pages[i].vaddr, levels, depth);
        size_t j = i + 1;

        while (j < end && pteye_get_idx(pages[j].vaddr, levels, depth) == idx) {
            j++;
        }

        bool last = j == end;
        printf("%s", COLOR(use_color, COLOR_BRANCH));
        for (size_t k = 0; k < depth; k++) {
            if (has_next[k]) {
                printf("│   ");
            } else {
                printf("    ");
            }
        }

        if (last) {
            printf("└── ");
        } else {
            printf("├── ");
        }

        printf("%s", COLOR(use_color, COLOR_RESET));

        printf("%s", COLOR(use_color, pteye_level_color(levels, depth)));
        printf("%s[%03u]", pteye_level_name(levels, depth), idx);
        printf("%s", COLOR(use_color, COLOR_RESET));

        if (depth == levels - 1) {
            printf(
                " %sVA %s 0x%016llx %s │ %sPFN %s 0x%08llx %s │ %s",
                COLOR(use_color, COLOR_MUTED),
                COLOR(use_color, COLOR_ADDRESS),
                pages[i].vaddr,
                COLOR(use_color, COLOR_BRANCH),
                COLOR(use_color, COLOR_MUTED),
                COLOR(use_color, COLOR_ADDRESS),
                pages[i].pfn,
                COLOR(use_color, COLOR_BRANCH),
                COLOR(use_color, COLOR_RESET)
            );

            pteye_print_flags(pages[i].flags, use_color);
            printf("\n");
        } else {
            printf("%s", COLOR(use_color, COLOR_MUTED));
            printf(" (%zu %s)\n", j - i, (j - i == 1 ? "page" : "pages"));
            printf("%s", COLOR(use_color, COLOR_RESET));

            has_next[depth] = !last;
            pteye_print_tree(pages, i, j, levels, depth + 1, has_next, use_color);
        }

        i = j;
    }
}

static void pteye_print_banner(bool use_color) {
    static const char* const logo[6] = {
        "██████╗ ████████╗███████╗██╗   ██╗███████╗",
        "██╔══██╗╚══██╔══╝██╔════╝╚██╗ ██╔╝██╔════╝",
        "██████╔╝   ██║   █████╗   ╚████╔╝ █████╗  ",
        "██╔═══╝    ██║   ██╔══╝    ╚██╔╝  ██╔══╝  ",
        "██║        ██║   ███████╗   ██║   ███████╗",
        "╚═╝        ╚═╝   ╚══════╝   ╚═╝   ╚══════╝"
    };

    static const char* const logo_gradient_color[6] = {
        "\033[38;2;109;15;43m",
        "\033[38;2;139;20;49m",
        "\033[38;2;169;25;55m",
        "\033[38;2;199;31;62m",
        "\033[38;2;225;42;75m",
        "\033[38;2;250;57;91m"
    };

    for (size_t i = 0; i < sizeof(logo) / sizeof(logo[0]); i++) {
        printf(
            "%s%s%s\n",
            COLOR(use_color, logo_gradient_color[i]),
            logo[i],
            COLOR(use_color, COLOR_RESET)
        );
    }

    printf(
        "\n            %s%sTHE ALL-SEEING EYE%s\n",
        COLOR(use_color, STYLE_BOLD),
        COLOR(use_color, COLOR_WHITE),
        COLOR(use_color, COLOR_RESET)
    );

    printf(
        "       %sProcess Page Table Inspector%s\n\n",
        COLOR(use_color, COLOR_MUTED),
        COLOR(use_color, COLOR_RESET)
    );
}

static void pteye_print_separator(bool use_color) {
    printf("%s", COLOR(use_color, COLOR_BRANCH));
    printf("━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━");
    printf("%s\n", COLOR(use_color, COLOR_RESET));
}

static void pteye_print_section(const char* title, bool use_color) {
    printf(
        "\n  %s*%s  %s%s%s%s\n\n",
        COLOR(use_color, COLOR_ACTIVE),
        COLOR(use_color, COLOR_RESET),
        COLOR(use_color, STYLE_BOLD),
        COLOR(use_color, COLOR_WHITE),
        title,
        COLOR(use_color, COLOR_RESET)
    );
}

static void pteye_print_summary(const struct pteye_header* header, bool use_color, size_t displayed_count, bool summary_only) {
    const char* muted = COLOR(use_color, COLOR_MUTED);
    const char* white = COLOR(use_color, COLOR_WHITE);
    const char* reset = COLOR(use_color, COLOR_RESET);

    const char* status_color = COLOR(
        use_color,
        header->truncated ? COLOR_ERROR : COLOR_ACTIVE
    );

    const char* status = header->truncated ? "TRUNCATED" : "COMPLETE";

    __u32 mode = PTEYE_PAGE_SHIFT + PTEYE_INDEX_BITS * header->levels;

    pteye_print_section("PROCESS SNAPSHOT", use_color);

    printf(
        "    %s%-18s%s%s%-14d%s"
        "%s%-18s%s%s%s%s\n",
        muted, "Target PID", reset,
        white, header->pid, reset,
        muted, "Architecture", reset,
        white, "RISC-V 64", reset
    );

    printf(
        "    %s%-18s%s%sSv%-12u%s"
        "%s%-18s%s%s%u%s\n",
        muted, "Paging mode", reset,
        white, mode, reset,
        muted, "Paging levels", reset,
        white, header->levels, reset
    );

    printf(
        "    %s%-18s%s%s%llu KiB         %s"
        "%s%-18s%s%s%u%s\n",
        muted, "Page size", reset,
        white, header->page_size / 1024, reset,
        muted, "Memory regions", reset,
        white, header->vma_count, reset
    );

    printf(
        "    %s%-18s%s%s%-14llu%s"
        "%s%-18s%s%s%llu KiB%s\n",
        muted, "Virtual pages", reset,
        white, header->total_pages, reset,
        muted, "Virtual memory", reset,
        white,
        header->total_pages * (header->page_size / 1024),
        reset
    );

    printf(
        "    %s%-18s%s%s%-14llu%s",
        muted, "Captured pages", reset,
        white, header->page_count, reset
    );

    if (!summary_only) {
        printf(
            "%s%-18s%s%s%zu%s\n    ",
            muted, "Displayed pages", reset,
            white, displayed_count, reset
        );
    }

    printf(
        "%s%-18s%s%s%s%s\n\n",
        muted, "Snapshot", reset,
        status_color, status, reset
    );
}

static void pteye_print_legend(bool use_color) {
    static const char flags[] = "VRWXUGAD";

    static const char* const descriptions[] = {
        "Valid",
        "Read",
        "Write",
        "Execute",
        "User",
        "Global",
        "Accessed",
        "Dirty"
    };

    const char* active = COLOR(use_color, COLOR_ACTIVE);
    const char* muted = COLOR(use_color, COLOR_MUTED);
    const char* bold = COLOR(use_color, STYLE_BOLD);
    const char* reset = COLOR(use_color, COLOR_RESET);

    pteye_print_section("PAGE FLAGS", use_color);

    for (size_t i = 0; i < 8; i++) {
        if (i % 4 == 0) {
            printf("    ");
        }

        printf(
            "%s%s%c%s  %s%-14s%s",
            bold,
            active,
            flags[i],
            reset,
            muted,
            descriptions[i],
            reset
        );

        if (i % 4 == 3) {
            printf("\n");
        }
    }

    printf("\n");
}

static void pteye_print_footer(bool use_color) {
    printf(
        "\n%s%s%47s%s\n\n",
        COLOR(use_color, STYLE_BOLD),
        COLOR(use_color, COLOR_LOGO),
        "THE EYE CLOSES",
        COLOR(use_color, COLOR_RESET)
    );
}

void pteye_render(const struct pteye_header* header, const struct pteye_page* pages, size_t displayed_count, const struct pteye_options* options) {
    bool use_color = isatty(STDOUT_FILENO) && !options->no_color;
    bool has_next[PTEYE_MAX_LEVELS] = {0};

    if (options->json) {
        pteye_print_json(header, pages, displayed_count, options->summary);
        return;
    }

    if (options->summary) {
        pteye_print_summary(header, use_color, displayed_count, true);
        return;
    }

    if (!options->no_banner) {
        pteye_print_banner(use_color);
        pteye_print_separator(use_color);
    }

    pteye_print_summary(header, use_color, displayed_count, false);
    pteye_print_separator(use_color);

    pteye_print_legend(use_color);
    pteye_print_separator(use_color);

    pteye_print_section("PAGE TABLE TREE", use_color);

    if (displayed_count == 0) {
        const char* message = header->page_count == 0
            ? "No valid user pages found"
            : "No pages match the specified flags";

        printf(
            "    %s%s%s\n",
            COLOR(use_color, COLOR_MUTED),
            message,
            COLOR(use_color, COLOR_RESET)
        );
    } else {
        pteye_print_tree(
            pages,
            0,
            displayed_count,
            header->levels,
            0,
            has_next,
            use_color
        );
    }

    printf("\n");

    if (!options->no_banner) {
        pteye_print_separator(use_color);
        pteye_print_footer(use_color);
    }
}
