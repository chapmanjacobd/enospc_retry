#include "util.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void warn_errno(const char *context) {
    fprintf(stderr, "%s: %s\n", context, strerror(errno));
}

void fatal_errno(const char *context) {
    warn_errno(context);
    exit(EXIT_FAILURE);
}

void fatal_message(const char *format, ...) {
    va_list ap;

    va_start(ap, format);
    vfprintf(stderr, format, ap);
    va_end(ap);
    fputc('\n', stderr);
    exit(EXIT_FAILURE);
}
