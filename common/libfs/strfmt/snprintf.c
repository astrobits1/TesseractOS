#include <stdarg.h>
#include <stdbool.h>
#include <stdint.h>
#include <libfs/string.h>

/*
 * A mostly complete C string format parser 
 * Supports:
 *  - Signed int32 and int64 (decimal): %i, %d, %li, %ld
 *  - Unsigned uint32 and uint64 (decimal): %u, %lu
 *  - Hex (base 16): %x
 *  - Octal (base 8): %o
 *  - Binary (base 2): %b
 *  - Char: %c
 *  - String: %s
 *  - Pointer: %p
 *
 *  - Space/Zero/Variable padding to the right or left for all the above using flags
 *
 *  TODO: Add 32 and 64 bit float (%f, %g) support with precision flags
 *
 *  snprintf does truncation to fit given buffer size (including null character)
 *  and gives a safe null terminated output on successful completion (return = 0)
 *  Negative value is returned when error occurs
 *
 *  Implementation is single pass and doesn't use dynamic allocation */

static bool is_whitespace(char c) {
    return c == ' ' || c == '\n' || c == '\r' || c == '\t';
}

static uint64_t pow(uint8_t base, uint8_t n) {
    uint64_t a = 1;
    for (uint8_t i=0; i<n; i++) {
        uint64_t prev = a;
        a*=base;

        if (prev > a) {
            /* Overflow */
            return 0;
        }
    }
    return a;
}

static int parse_padding(const char *restrict format, size_t* _i) {
    /* Parse integer (INT32_MAX) count for padding and return it
     * or -1 if format is bad */
    int padding = 0;
    size_t i = *_i;
    for (;;) {
        char c = format[i++];
        if (c == '\0' || is_whitespace(c))
            return -1;

        if (c >= '0' && c <= '9') {
            uint8_t d = c-'0';
            padding *= 10;
            padding += d;
        } else break;
    }

    *_i = i-1;
    return padding;
}

static size_t write_string_to_buf(char *restrict buf, size_t size, size_t i, char* str, \
        uint32_t start_si, uint32_t end_si, uint32_t padding, bool left_padding, bool zero_padding) {
    char pc = zero_padding ? '0' : ' ';
    size_t padding_res = 0;
    if (padding > (end_si-start_si)+1)
        padding_res = padding - ((end_si-start_si)+1);

    if (left_padding) {
        if (i+(end_si-start_si)+padding_res >= size-1) {
            /* To truncate? Yes*/
            size_t to_trunc = (i+(end_si-start_si)+padding_res)-(size-1)+1; 
            if (to_trunc >= (end_si-start_si)+1) {
                /* All of number get truncated, only padding remains */
                padding_res -= to_trunc-((end_si-start_si)+1);
    
                for (uint32_t p=0; p<padding_res; p++)
                    buf[i+p] = pc;

                return padding_res;
            } else {
                /* If all of no. doesnt get truncated, truncate the right end of no. */
                end_si -= to_trunc;
            }
        } 
        /* Else no truncation required, write it all
         * Or no. end has been partially truncated */

        for (uint32_t p=0; p<padding_res; p++)
            buf[i+p] = pc;

        memcpy(&buf[i+padding_res], &str[start_si], (end_si-start_si)+1);
    } else {
        /* Right padding */
        if (i+(end_si-start_si)+padding_res >= size-1) {
            /* To truncate? Yes */
            size_t to_trunc = (i+(end_si-start_si)+padding_res)-(size-1)+1;
            
            if (to_trunc > padding_res) {
                /* No. gets truncated */
                end_si -= to_trunc-padding_res;
                padding_res = 0;
            } else {
                /* Padding gets truncated partially/completely */
                padding_res -= to_trunc;
            }
        }
        /* Else no truncation required,
         * Or padding/number have been partially/fully truncated */

        memcpy(&buf[i], &str[start_si], (end_si-start_si)+1);

        size_t next_i = i+(end_si-start_si)+1;
        for (uint32_t p=0; p<padding_res; p++)
            buf[next_i+p] = pc;
    }

    return padding_res+(end_si-start_si)+1;
}

/* Keep separate functions for 32 and 64 bit as this can be compiled for both 32
 * and 64 bit archs, and 64 bit operations on 32 bit processors are particularly
 * unoptimized and slow, so using u64 everywhere causes unecessary perf drain */

static size_t sprint_uint32(char *restrict str, size_t size, size_t i, uint32_t arg, uint8_t base, uint32_t padding, bool left_padding, bool zero_padding) {
    /* Try to write integer in str starting from i keeping in mind max size 'size' 
     * Return no. of bytes written */

    /* UINT32_MAX is 32 characters for base 2 (worst case) */
#define U32_MAX_CHAR 32

    if (base < 2 || base > 16)
        return 0;

    char s[U32_MAX_CHAR];
    int si = U32_MAX_CHAR-1;
    uint32_t p_prev = 1;

    while (si>=0) {
        uint64_t p = pow(base, U32_MAX_CHAR-si);
        uint32_t r = arg % p;
        uint8_t digit = r/p_prev;         /* r/pow(base, U32_MAX_CHAR-si-1) */
        char c_digit;

        if (digit < 10)
            /* Base 2-Base 10 digit asciis */
            c_digit = digit+'0';
        else if (digit >= 10)
            /* Base 11-Base 16 digit asciis, as a-f */
            c_digit = digit-10+'a';

        s[si] = c_digit;
        p_prev = p;
        si--;

        if (arg == r)
            break;
    }

    uint8_t start_si = si+1;
    uint8_t end_si = U32_MAX_CHAR-1;

    size_t written = write_string_to_buf(str, size, i, s, start_si, end_si, padding, left_padding, zero_padding);
    return written;
#undef U32_MAX_CHAR
}

static size_t sprint_uint64(char *restrict str, size_t size, size_t i, uint64_t arg, uint8_t base, uint32_t padding, bool left_padding, bool zero_padding) {
    /* Try to write integer in str starting from i keeping in mind max size 'size' 
     * Return no. of bytes written */

    /* UINT64_MAX is 64 characters for base 2 (worst case) */
#define U64_MAX_CHAR 64

    if (base < 2 || base > 16)
        return 0;

    char s[U64_MAX_CHAR];
    int si = U64_MAX_CHAR-1;
    uint64_t p_prev = 1;

    while (si>=0) {
        uint64_t p = pow(base, U64_MAX_CHAR-si);
        uint64_t r = p == 0 ? arg : arg % p;                /* Handle case for 64 bit overflow */
        uint8_t digit = r/p_prev;                         /* r/pow(base, U64_MAX_CHAR-si-1) */ 
        char c_digit;

        if (digit < 10)
            /* Base 2-Base 10 digit asciis */
            c_digit = digit+48;
        else if (digit >= 10)
            /* Base 11-Base 16 digit asciis, as a-f */
            c_digit = digit+87;

        s[si] = c_digit;
        p_prev = p;
        si--;

        if (arg == r)
            break;
    }

    uint8_t start_si = si+1;
    uint8_t end_si = U64_MAX_CHAR-1;

    size_t written = write_string_to_buf(str, size, i, s, start_si, end_si, padding, left_padding, zero_padding);
    return written;
#undef U64_MAX_CHAR
}

static size_t sprint_int32(char *restrict str, size_t size, size_t i, int32_t arg, uint8_t base, uint32_t padding, bool left_padding, bool zero_padding) {
    if (i+1 < size-1) {
        if (arg < 0) {
            str[i++] = '-';
            return sprint_uint32(str, size, i, (uint32_t)(-arg), base, padding, left_padding, zero_padding)+1;
        } else 
            return sprint_uint32(str, size, i, (uint32_t)arg, base, padding, left_padding, zero_padding);
    } else {
        /* Not enough space */
        return 0;
    }
}

static size_t sprint_int64(char *restrict str, size_t size, size_t i, int64_t arg, uint8_t base, uint32_t padding, bool left_padding, bool zero_padding) {
    if (i+1 < size-1) {
        if (arg < 0) {
            str[i++] = '-';
            return sprint_uint64(str, size, i, (uint64_t)(-arg), base, padding, left_padding, zero_padding)+1;
        } else 
            return sprint_uint64(str, size, i, (uint64_t)arg, base, padding, left_padding, zero_padding);
    } else {
        /* Not enough space */
        return 0;
    }
}

int vsnprintf(char *restrict str, size_t size, const char *restrict format, va_list args) {
    size_t i = 0;
    size_t w = 0;

    while (w < size-1) {
        char c = format[i++];

        if (c == '\0') {
            /* End of format, stop writing */
            break;
        } else if (c == '%') {
            /* Format string */
            /* Incomplete format specifier */
            if (format[i] == '\0' || is_whitespace(format[i]))
                return -1;

            int padding = 0;
            bool zero_padding = false;
            bool left_padding = true;

            /* Check for padding flags */
            /* Right/Left align */
            if (format[i] == '-') {
                left_padding = false;
                i++;

                if (format[i] == '\0' || is_whitespace(format[i]))
                    return -1;
            }

            /* Zero padding */
            if (format[i] == '0') {
                zero_padding = true;
                i++;

                if (format[i] == '\0' || is_whitespace(format[i]))
                    return -1;
            }
            
            /* Padding count */
            if (format[i] >= '1' && format[i] <= '9') {
                /* Implicitly increments i */
                padding = parse_padding(format, &i);

                if (padding < 0)
                    return -1;
                if (format[i] == '\0' || is_whitespace(format[i]))
                    return -1;
            } else if (format[i] == '*') {
                padding = va_arg(args, int32_t);
                i++;

                if (padding < 0)
                    return -1;
                if (format[i] == '\0' || is_whitespace(format[i]))
                    return -1;
            }

            switch (format[i++]) {
                case 'i':
                case 'd': {
                    int32_t arg = va_arg(args, int32_t);
                    size_t b = sprint_int32(str, size, w, arg, 10, padding, left_padding, zero_padding); 
                    if (b == 0) 
                        return -2; 
                    
                    w += b;
                    break;
                }
                case 'u': {
                    uint32_t arg = va_arg(args, uint32_t);
                    size_t b = sprint_uint32(str, size, w, arg, 10, padding, left_padding, zero_padding); 
                    if (b == 0) 
                        return -2; 
                    
                    w += b;
                    break;
                }
                case 'b': {
                    uint32_t arg = va_arg(args, uint32_t);
                    size_t b = sprint_uint32(str, size, w, arg, 2, padding, left_padding, zero_padding); 
                    if (b == 0) 
                        return -2; 
                    
                    w += b;
                    break;
                }
                case 'o': {
                    uint32_t arg = va_arg(args, uint32_t);
                    size_t b = sprint_uint32(str, size, w, arg, 8, padding, left_padding, zero_padding); 
                    if (b == 0) 
                        return -2; 
                    
                    w += b;
                    break;
                }
                case 'x': {
                    uint32_t arg = va_arg(args, uint32_t);
                    size_t b = sprint_uint32(str, size, w, arg, 16, padding, left_padding, zero_padding);
                    if (b == 0)
                        return -2;

                    w += b;
                    break;
                }
                case 'p': {
                    uintptr_t arg = va_arg(args, uintptr_t);
                    size_t b = sprint_uint64(str, size, w, arg, 16, padding, left_padding, zero_padding); 
                    if (b == 0) 
                        return -2; 
                    
                    w += b;
                    break;
                }
                case 'c': {
                    char arg = va_arg(args, int);
                    str[w] = arg;
                    w += 1;
                    break;
                }
                case 's': {
                    const char* arg = va_arg(args, char*);
                    if (arg == NULL)
                        return -3;

                    size_t len = strlen(arg);
                    uint32_t start_si = 0;
                    uint32_t end_si = len-1;

                    size_t written = write_string_to_buf(str, size, w, (char*)arg, start_si, end_si, padding, left_padding, zero_padding);

                    w += written;
                    break;
                }
                case 'l': {
                    /* Incomplete format */
                    if (format[i] == '\0' || is_whitespace(format[i]))
                        return -1;
                    switch (format[i++]) {
                        case 'i':
                        case 'd': {
                            int64_t arg = va_arg(args, int64_t);
                            size_t b = sprint_int64(str, size, w, arg, 10, padding, left_padding, zero_padding); 
                            if (b == 0) 
                                return -2; 
                        
                            w += b;
                            break;
                        }
                        case 'u': {
                            uint64_t arg = va_arg(args, uint64_t);
                            size_t b = sprint_uint64(str, size, w, arg, 10, padding, left_padding, zero_padding); 
                            if (b == 0)
                                return -2; 
                        
                            w += b;
                            break;
                        }
                        case 'x': {
                            uint64_t arg = va_arg(args, uint64_t);
                            size_t b = sprint_uint64(str, size, w, arg, 16, padding, left_padding, zero_padding);
                            if (b == 0)
                                return -2;

                            w += b;
                            break;
                        }
                        /* Unknown format string */
                        default: return -3;
                    }

                    break;
                }
                case '%': {
                    /* Escape character for % */
                    str[w] = '%';
                    w++;
                    break;
                }
                /* Unknown format string */
                default: return -3;
            }
        } else {
            /* Copy character */
            str[w] = c;
            w++;
        }
    }

    str[w] = '\0';
    return w;
}

int snprintf(char *restrict str, size_t size, const char *restrict format, ...) {
    va_list args;
    va_start(args, format);

    int r = vsnprintf(str, size, format, args);
    va_end(args);

    return r;
}
