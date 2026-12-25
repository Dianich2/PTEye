// SPDX-License-Identifier: GPL-2.0-only

#include "options.h"
#include "../include/pteye_ioctl.h"
#include "colors.h"

#include <unistd.h>
#include <ctype.h>
#include <getopt.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <stdlib.h>
#include <errno.h>
#include <stdio.h>


static const struct option long_options[] = {
    {"help", no_argument, NULL, 'h'},
    {"version", no_argument, NULL, 'v'},
    {"no-color", no_argument, NULL, 'C'},
    {"no-banner", no_argument, NULL, 'B'},
    {"summary", no_argument, NULL, 's'},
    {"json", no_argument, NULL, 'j'},
    {"limit", required_argument, NULL, 'l'},
    {"flags", required_argument, NULL, 'f'},
    {NULL, 0, NULL, 0}
};

static int pteye_parse_limit(const char* arg, size_t *limit) {
    char* end;
    errno = 0;

    if (arg == NULL || *arg == '\0' || strspn(arg, "0123456789") != strlen(arg)) {
        return -1;
    }

    unsigned long limit_ = strtoul(arg, &end, 10);
    if (end == arg || errno == ERANGE || *end != '\0' || limit_ == 0 || limit_ > PTEYE_MAX_PAGES) {
        return -1;
    }

    *limit = (size_t)limit_;
    return 0;
}

static int pteye_parse_flags(const char* arg, uint8_t* mask) {
    static const char short_flags_names[9] = "VRWXUGAD";
    uint8_t mask_ = 0;

    if (arg == NULL || *arg == '\0') {
        return -1;
    }

    size_t arg_len = strlen(arg);
    for(size_t i = 0; i < arg_len; i++) {
        int ch = toupper((unsigned char)arg[i]);

        const char* found = strchr(short_flags_names, ch);
        if (found == NULL) {
            return -1;
        }

        ptrdiff_t idx = found - short_flags_names;
        mask_ |= (1U << idx);
    }

    *mask = mask_;
    return 0;
}

static int pteye_parse_pid(const char* arg, __s32* pid) {
    char* end;
    errno = 0;

    if (arg == NULL || *arg == '\0' || strspn(arg, "0123456789") != strlen(arg)) {
        return -1;
    }

    unsigned long pid_ = strtoul(arg, &end, 10);
    if (end == arg || errno == ERANGE || *end != '\0' || pid_ == 0 || pid_ > INT32_MAX) {
        return -1;
    }

    *pid = (__s32)pid_;
    return 0;
}

void pteye_print_version(bool use_color) {
    printf(
        "%s%sPTEye%s %s%s%s\n"
        "%sThe All-Seeing Eye%s\n\n"
        "  Architecture    RISC-V 64\n"
        "  ABI version     %u\n"
        "  License         GPL-2.0-only\n\n",
        COLOR(use_color, STYLE_BOLD),
        COLOR(use_color, COLOR_LOGO),
        COLOR(use_color, COLOR_RESET),
        COLOR(use_color, COLOR_WHITE),
        PTEYE_VERSION,
        COLOR(use_color, COLOR_RESET),
        COLOR(use_color, COLOR_MUTED),
        COLOR(use_color, COLOR_RESET),
        (unsigned int)PTEYE_ABI_VERSION
    );
}

void pteye_print_help(bool use_color) {
    const char* accent = COLOR(use_color, COLOR_ACTIVE);
    const char* muted = COLOR(use_color, COLOR_MUTED);
    const char* white = COLOR(use_color, COLOR_WHITE);
    const char* bold = COLOR(use_color, STYLE_BOLD);
    const char* reset = COLOR(use_color, COLOR_RESET);

    printf(
        "\n%s%sPTEye%s %s- The All-Seeing Eye%s\n",
        bold, accent, reset, white, reset
    );

    printf(
        "%sProcess Page Table Inspector for RISC-V 64%s\n\n",
        muted, reset
    );

    printf(
        "  %s*%s  %s%sUSAGE%s\n\n",
        accent, reset, bold, white, reset
    );

    printf("    pteye [options] <pid>\n\n");

    printf(
        "  %s*%s  %s%sOPTIONS%s\n\n",
        accent, reset, bold, white, reset
    );

    printf(
        "    %s-h, --help%s          Show this help and exit\n"
        "    %s-v, --version%s       Show version information\n"
        "    %s-C, --no-color%s      Disable colored output\n"
        "    %s-B, --no-banner%s     Hide the ASCII banner\n"
        "    %s-s, --summary%s       Show process statistics only\n"
        "    %s-j, --json%s          Output snapshot in JSON format\n"
        "    %s-l, --limit N%s       Display at most N pages (1-%lu)\n"
        "    %s-f, --flags FLAGS%s   Show pages with all specified flags\n\n",
        accent, reset,
        accent, reset,
        accent, reset,
        accent, reset,
        accent, reset,
        accent, reset,
        accent, reset, PTEYE_MAX_PAGES,
        accent, reset
    );

    printf(
        "  %s*%s  %s%sPAGE FLAGS%s\n\n",
        accent, reset, bold, white, reset
    );

    printf(
        "    %sV%s  Valid         %sR%s  Read"
        "          %sW%s  Write         %sX%s  Execute\n"
        "    %sU%s  User          %sG%s  Global"
        "        %sA%s  Accessed      %sD%s  Dirty\n\n",
        accent, reset, accent, reset,
        accent, reset, accent, reset,
        accent, reset, accent, reset,
        accent, reset, accent, reset
    );

    printf(
        "  %s*%s  %s%sEXAMPLES%s\n\n",
        accent, reset, bold, white, reset
    );

    printf(
        "    %spteye 1%s\n"
        "    %spteye --summary 1%s\n"
        "    %spteye --limit 20 1%s\n"
        "    %spteye --flags RW 1%s\n"
        "    %spteye --flags RX --limit 10 1%s\n"
        "    %spteye --no-banner --no-color 1%s\n"
        "    %spteye --json 1 > snapshot.json%s\n\n",
        muted, reset,
        muted, reset,
        muted, reset,
        muted, reset,
        muted, reset,
        muted, reset,
        muted, reset
    );
}

int pteye_parse_options(int argc, char** argv, struct pteye_options* options) {
    memset(options, 0, sizeof(*options));

    int opt;
    bool help = false;
    bool version = false;

    while((opt = getopt_long(argc, argv, "hvCBsjl:f:", long_options, NULL)) != -1) {
        switch(opt) {
            case 'h': {
                help = true;
                break;
            }
            case 'v': {
                version = true;
                break;
            }
            case 'C': {
                options->no_color = true;
                break;
            }
            case 'B': {
                options->no_banner = true;
                break;
            }
            case 's': {
                options->summary = true;
                break;
            }
            case 'j': {
                options->json = true;
                break;
            }
            case 'l': {
                int err = pteye_parse_limit(optarg, &options->limit);
                if (err != 0) {
                    fprintf(stderr, "Invalid limit\n");
                    return -1;
                }
                break;
            }
            case 'f': {
                int err = pteye_parse_flags(optarg, &options->flags_mask);
                if (err != 0) {
                    fprintf(stderr, "Invalid flags\n");
                    return -1;
                }
                break;
            }
            default: {
                return -1;
            }
        }
    }

    if (help || version) {
        bool use_color = isatty(STDOUT_FILENO) && !options->no_color;

        if (help) {
            pteye_print_help(use_color);
        } else {
            pteye_print_version(use_color);
        }

        return 1;
    }

    if (argc - optind != 1) {
        fprintf(stderr, "Expected exactly one PID\n");
        return -1;
    }

    int err = pteye_parse_pid(argv[optind], &options->pid);
    if (err != 0) {
        fprintf(stderr, "Invalid PID\n");
        return -1;
    }

    return 0;
}
