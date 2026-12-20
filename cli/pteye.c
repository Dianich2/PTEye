// SPDX-License-Identifier: GPL-2.0-only

#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <errno.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/ioctl.h>
#include <stdbool.h>
#include "../include/pteye_ioctl.h"

#define PTEYE_MAX_LEVELS 5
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

static void pteye_print_tree(
    const struct pteye_page* pages,
    size_t begin,
    size_t end,
    __u32 levels,
    __u32 depth,
    bool* has_next
) {
    size_t i = begin;

    while (i < end) {
        __u32 idx = pteye_get_idx(pages[i].vaddr, levels, depth);
        size_t j = i + 1;

        while (j < end && pteye_get_idx(pages[j].vaddr, levels, depth) == idx) {
            j++;
        }

        bool last = j == end;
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

        printf("%s[%03u]", pteye_level_name(levels, depth), idx);

        if (depth == levels - 1) {
            printf(
                "  VA 0x%016llx  │  PFN 0x%08llx  │  FLAGS 0x%02llx\n",
                pages[i].vaddr,
                pages[i].pfn,
                pages[i].flags
            );
        } else {
            printf(" (%zu %s)\n", j - i, (j - i == 1 ? "page" : "pages"));

            has_next[depth] = !last;
            pteye_print_tree(pages, i, j, levels, depth + 1, has_next);
        }

        i = j;
    }
}

static int read_exact(int fd, void* buffer, size_t size) {
    uint8_t* bytes = (uint8_t*)buffer;
    size_t received = 0;

    while(received < size) {
        ssize_t res = read(fd, bytes+received, size - received);

        if (res < 0) {
            if (errno == EINTR) {
                continue;
            }

            return -1;
        }

        if (res == 0) {
            errno = EIO;
            return -1;
        }

        received += (size_t)res;
    }

    return 0;
}

int main(int argc, char* argv[]) {
    if (argc != 2) {
        fprintf(stderr, "Usage: pteye <pid>\n");
        return EXIT_FAILURE;
    }

    char *end = NULL;
    errno = 0;
    long pid = strtol(argv[1], &end, 10);
    if (end == argv[1] || errno == ERANGE || pid <= 0 || pid > INT32_MAX || *end != '\0') {
        fprintf(stderr, "Invalid pid\n");
        return EXIT_FAILURE;
    }

    __s32 pid_ = (__s32)pid;

    int fd = open("/dev/pteye", O_RDONLY);
    if (fd < 0) {
        perror("open /dev/pteye");
        return EXIT_FAILURE;
    }

    int err = ioctl(fd, PTEYE_SET_PID, &pid_);
    if (err != 0) {
        perror("error ioctl");
        close(fd);
        return EXIT_FAILURE;
    }

    struct pteye_header header = {0};
    struct pteye_page* pages = NULL;

    int status = EXIT_FAILURE;

    err = read_exact(fd, &header, sizeof(header));

    if (err < 0) {
        perror("read header");
        goto cleanup;
    }

    if (header.magic != PTEYE_MAGIC ||
        header.version != PTEYE_ABI_VERSION ||
        header.pid != pid_ ||
        (header.levels < 3 || header.levels > PTEYE_MAX_LEVELS) ||
        header.page_size != 4096 ||
        header.page_count > PTEYE_MAX_PAGES ||
        header.page_count > SIZE_MAX / sizeof(*pages) ||
        header.truncated > 1
    ) {
        fprintf(stderr, "Invalid PTEye snapshot header\n");
        goto cleanup;
    }

    if (header.page_count > 0) {
        pages = calloc(header.page_count, sizeof(*pages));

        if (pages == NULL) {
            perror("calloc pages");
            goto cleanup;
        }

        err = read_exact(
            fd,
            pages,
            header.page_count * sizeof(*pages)
        );

        if (err < 0) {
            perror("read pages");
            goto cleanup;
        }
    }

    printf(
        "PTEye: The eye is watching you\n"
        "Target PID     : %d\n"
        "Paging levels  : %u\n"
        "Page size      : %llu bytes\n"
        "VMA count      : %u\n"
        "Virtual pages  : %llu\n"
        "Virtual memory : %llu KiB\n"
        "Captured pages : %llu\n"
        "Truncated      : %s\n",
        header.pid,
        header.levels,
        header.page_size,
        header.vma_count,
        header.total_pages,
        header.total_pages * (header.page_size / 1024),
        header.page_count,
        header.truncated ? "yes" : "no"
    );

    bool has_next[PTEYE_MAX_LEVELS] = {0};
    if (header.page_count == 0) {
        printf("no pages\n");
    } else {
        pteye_print_tree(pages, 0, header.page_count, header.levels, 0, has_next);
    }

    status = EXIT_SUCCESS;

    cleanup:
        free(pages);
        close(fd);
        return status;
}