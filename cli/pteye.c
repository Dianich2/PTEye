// SPDX-License-Identifier: GPL-2.0-only

#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <errno.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/ioctl.h>
#include "../include/pteye_ioctl.h"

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

    char buf[256];
    ssize_t resB;
    while(1) {
        resB = read(fd, buf, sizeof(buf));

        if(resB > 0) {
            size_t res = fwrite(buf, 1, resB, stdout);
            if (res != (size_t)resB) {
                fprintf(stderr, "fwrite buf\n");
                close(fd);
                return EXIT_FAILURE;
            }
        } else if (resB == 0) {
            break;
        } else {
            if (errno == EINTR) {
                continue;
            }
            perror("read");
            close(fd);
            return EXIT_FAILURE;
        }
    }

    close(fd);
    return EXIT_SUCCESS;
}