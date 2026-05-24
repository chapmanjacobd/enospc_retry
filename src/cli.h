#ifndef CLI_H
#define CLI_H

#include <stdio.h>

struct cli_options {
    char **child_argv;
};

int parse_cli_options(int argc, char **argv, struct cli_options *options);
void print_usage(FILE *stream, const char *program_name);

#endif
