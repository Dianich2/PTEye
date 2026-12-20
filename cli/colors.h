// SPDX-License-Identifier: GPL-2.0-only

#ifndef PTEYE_COLORS_H
#define PTEYE_COLORS_H

    #define COLOR_LOGO "\033[38;2;185;28;60m"
    #define COLOR_BRANCH "\033[38;2;145;48;71m"
    #define COLOR_PGD "\033[38;2;244;63;94m"
    #define COLOR_P4D "\033[38;2;224;72;105m"
    #define COLOR_PUD "\033[38;2;201;101;128m"
    #define COLOR_PMD "\033[38;2;212;212;216m"
    #define COLOR_PTE "\033[38;2;250;250;250m"
    #define COLOR_ADDRESS "\033[38;2;209;213;219m"
    #define COLOR_MUTED "\033[38;2;113;113;122m"
    #define COLOR_ACTIVE "\033[38;2;251;113;133m"
    #define COLOR_INACTIVE "\033[38;2;82;82;91m"
    #define COLOR_ERROR "\033[38;2;255;65;85m"
    #define COLOR_WHITE "\033[38;2;255;255;255m"
    
    #define COLOR_RESET "\033[0m"
    #define STYLE_BOLD "\033[1m"
    #define STYLE_DIM  "\033[2m"

    #define COLOR(enabled, value) ((enabled) ? (value) : "")

#endif