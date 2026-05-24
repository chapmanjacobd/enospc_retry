#ifndef UTIL_H
#define UTIL_H

#include <stdarg.h>

void warn_errno(const char *context);
void fatal_errno(const char *context);
void fatal_message(const char *format, ...);

#endif
