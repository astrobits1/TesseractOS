#ifndef KERNEL64_LOGGING_H
#define KERNEL64_LOGGING_H

#include <stdarg.h>

/* We define a standardized set of colours that when used will be translated to the colours
 * in the respected channels */
enum LOG_C {
    LOG_C_LRED,
    LOG_C_BLACK,
    LOG_C_WHITE,
    LOG_C_LGREY,
    LOG_C_YELLOW,
    LOG_C_LCYAN,
    LOG_C_LGREEN,
    LOG_C_LBLUE,
    LOG_C_LMAGENTA,

    LOG_C_RED
};

/* Indentation */
void klog_indent_enter(const char* head, const char* text); 
void klog_indent_leave(); 
void klog_indent_reset();
void klog_indent();

/* Getting/Setting colours manually */
void klog_color_set_bg(enum LOG_C color);
void klog_color_set_fg(enum LOG_C color);
enum LOG_C klog_color_get_bg();
enum LOG_C klog_color_get_fg();

/* Initializing logging, and channels */
int klog_initialize(enum LOG_C fg, enum LOG_C bg); 

/* VGA */
int klog_initialize_vga();
int klog_enable_vga();
int klog_disable_vga();

/* kprintf family */
int vkprintf(const char* format, va_list args);
int kprintf(const char* format, ...);
int kprintfc(enum LOG_C color, const char* format, ...); 
int kerror(const char* format, ...); 

#endif
