#ifndef LIBFS_STRFMT_H
#define LIBFS_STRFMT_H
#include <stddef.h>

/* For sprintf, snprintf and family */

int snprintf(char *restrict str, size_t size, const char *restrict format, ...);

#endif
