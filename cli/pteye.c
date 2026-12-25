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
#include "options.h"
#include "render.h"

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

static size_t pteye_filter_pages(struct pteye_page* pages, size_t count, const struct pteye_options* options) {
    size_t read_idx = 0;
    size_t write_idx = 0;

    while(read_idx < count && (options->limit == 0 || write_idx < options->limit)) {
        if ((pages[read_idx].flags & options->flags_mask) == options->flags_mask) {
            if(read_idx != write_idx) {
                pages[write_idx] = pages[read_idx];
            }

            write_idx++;
        }

        read_idx++;
    }

    return write_idx;
}

int main(int argc, char* argv[]) {
    struct pteye_options options;
    int err = pteye_parse_options(argc, argv, &options);
    if (err == 1) {
        return EXIT_SUCCESS;
    }
    if (err == -1) {
        return EXIT_FAILURE;
    }

    int fd = open("/dev/pteye", O_RDONLY);
    if (fd < 0) {
        perror("open /dev/pteye");
        return EXIT_FAILURE;
    }

    err = ioctl(fd, PTEYE_SET_PID, &options.pid);
    if (err != 0) {
        perror("error ioctl");
        close(fd);
        return EXIT_FAILURE;
    }

    struct pteye_header header = {0};
    struct pteye_page* pages = NULL;
    size_t displayed_count = 0;

    int status = EXIT_FAILURE;

    err = read_exact(fd, &header, sizeof(header));

    if (err < 0) {
        perror("read header");
        goto cleanup;
    }

    if (header.magic != PTEYE_MAGIC ||
        header.version != PTEYE_ABI_VERSION ||
        header.pid != options.pid ||
        (header.levels < 3 || header.levels > PTEYE_MAX_LEVELS) ||
        header.page_size != 4096 ||
        header.page_count > PTEYE_MAX_PAGES ||
        header.page_count > SIZE_MAX / sizeof(*pages) ||
        header.truncated > 1
    ) {
        fprintf(stderr, "Invalid PTEye snapshot header\n");
        goto cleanup;
    }

    if (!options.summary && header.page_count > 0) {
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

        displayed_count = pteye_filter_pages(
            pages,
            header.page_count,
            &options
        );
    }

    pteye_render(&header, pages, displayed_count, &options);

    status = EXIT_SUCCESS;

    cleanup:
        free(pages);
        close(fd);
        return status;
}
