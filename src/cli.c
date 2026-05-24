#include "cli.h"

#include <getopt.h>
#include <string.h>

void print_usage(FILE *stream, const char *program_name) {
    fprintf(stream,
            "Usage: %s [options] <program> [args...]\n"
            "\n"
            "Options:\n"
            "  -h, --help  Show this help text\n"
            "\n"
            "Use -- to force the end of enospc-retry options when desired.\n",
            program_name);
}

int parse_cli_options(int argc, char **argv, struct cli_options *options) {
    static const struct option long_options[] = {
        {"help", no_argument, NULL, 'h'},
        {0, 0, 0, 0},
    };

    int opt;

    memset(options, 0, sizeof(*options));

    while ((opt = getopt_long(argc, argv, "+h", long_options, NULL)) != -1) {
        switch (opt) {
        case 'h':
            print_usage(stdout, argv[0]);
            return 1;
        default:
            print_usage(stderr, argv[0]);
            return -1;
        }
    }

    if (optind >= argc) {
        print_usage(stderr, argv[0]);
        return -1;
    }

    options->child_argv = &argv[optind];
    return 0;
}
