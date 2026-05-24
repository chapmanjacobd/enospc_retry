#include <errno.h>
#include <fcntl.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static void print_usage(const char *program_name) {
    fprintf(stderr,
            "Usage: %s [--help] <path>\n"
            "\n"
            "Write 4096-byte blocks to <path> until write(2) fails.\n",
            program_name);
}

int main(int argc, char **argv) {
    const char *path;
    int fd;
    char buf[4096];
    size_t writes = 0;

    if (argc == 2 && strcmp(argv[1], "--help") == 0) {
        print_usage(argv[0]);
        return 0;
    }
    if (argc != 2) {
        print_usage(argv[0]);
        return 1;
    }

    path = argv[1];
    memset(buf, 'A', sizeof(buf));

    fd = open(path, O_CREAT | O_TRUNC | O_WRONLY, 0644);
    if (fd == -1) {
        perror("open");
        return 1;
    }

    for (;;) {
        ssize_t written = write(fd, buf, sizeof(buf));
        if (written == -1) {
            int saved_errno = errno;
            perror("write");
            fprintf(stderr, "writes completed: %zu\n", writes);
            close(fd);
            return saved_errno == ENOSPC ? 2 : 1;
        }
        if ((size_t) written != sizeof(buf)) {
            fprintf(stderr, "short write: %zd\n", written);
            close(fd);
            return 1;
        }
        writes++;
    }
}
