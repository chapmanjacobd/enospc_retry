#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static void print_usage(const char *program_name) {
    fprintf(stderr,
            "Usage: %s [--help] <path>\n"
            "\n"
            "Exercise stdin, stdout, and stderr around a write(2) that may return ENOSPC.\n",
            program_name);
}

static int read_line_or_fail(char *buffer, size_t size, const char *context) {
    if (fgets(buffer, size, stdin) == NULL) {
        fprintf(stderr, "%s\n", context);
        return 0;
    }
    return 1;
}

int main(int argc, char **argv) {
    const char *path;
    int fd;
    char line[128];
    char buf[4096];
    ssize_t written;

    if (argc == 2 && strcmp(argv[1], "--help") == 0) {
        print_usage(argv[0]);
        return 0;
    }
    if (argc != 2) {
        print_usage(argv[0]);
        return 1;
    }

    path = argv[1];
    memset(buf, 'B', sizeof(buf));

    fprintf(stdout, "stdout-before\n");
    fflush(stdout);
    fprintf(stderr, "stderr-before\n");
    fflush(stderr);

    if (!read_line_or_fail(line, sizeof(line), "stdin failed before retry")) {
        return 1;
    }
    fprintf(stdout, "stdout-stdin1:%s", line);
    fflush(stdout);
    fprintf(stderr, "stderr-stdin1:%s", line);
    fflush(stderr);

    fd = open(path, O_CREAT | O_TRUNC | O_WRONLY | O_SYNC, 0644);
    if (fd == -1) {
        perror("open");
        return 1;
    }

    written = write(fd, buf, sizeof(buf));
    if (written != (ssize_t) sizeof(buf)) {
        if (written == -1) {
            perror("write");
        } else {
            fprintf(stderr, "short write: %zd\n", written);
        }
        close(fd);
        return 1;
    }

    if (close(fd) == -1) {
        perror("close");
        return 1;
    }

    fprintf(stdout, "stdout-after-retry\n");
    fflush(stdout);
    fprintf(stderr, "stderr-after-retry\n");
    fflush(stderr);

    if (!read_line_or_fail(line, sizeof(line), "stdin failed after retry")) {
        return 1;
    }
    fprintf(stdout, "stdout-stdin2:%s", line);
    fflush(stdout);
    fprintf(stderr, "stderr-stdin2:%s", line);
    fflush(stderr);

    return 0;
}
