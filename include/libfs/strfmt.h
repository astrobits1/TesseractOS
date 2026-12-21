#ifndef LIBFS_STRFMT_H
#define LIBFS_STRFMT_H
#include <stddef.h>
#include <stdarg.h>

/* For snprintf and family */

int vsnprintf(char *restrict str, size_t size, const char *restrict format, va_list args);
int snprintf(char *restrict str, size_t size, const char *restrict format, ...);

#endif
