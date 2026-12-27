#include <stdint.h>
#include <stdarg.h>
#include <kernel64/logging.h>
#include <libfs/strfmt.h>
#include <drivers/video/vga.h>

/* Colours are only used if a channel exists that can utilize them, or they are
 * completely ignored. If no channel is initialized, printing does nothing (for now)
 * We can have an internal log in memory irrespective of the presence of a channel
 * that can display the logs
 *
 * Channels in mind to support: VGA, VBE, COM */

struct log_pvt {
    /* Initialized/Enabled flags for drivers/channels the system logs to,
     * can be switched on/off */
    bool initialized_vga;
    bool enabled_vga;
    
    uint8_t current_indent;
    enum LOG_C fg;
    enum LOG_C bg;
};

struct log_pvt log_state;

/* Indentation */

void klog_indent_enter(const char* head, const char* text) {
    if (head != NULL) {
        enum LOG_C c;
        if (log_state.current_indent == 0)
            c = LOG_C_LGREEN;
        else 
            c = LOG_C_LBLUE;

        kprintf("["); kprintfc(c, "%s", head); kprintf("]");
    }

    if (text != NULL)
        kprintfc(LOG_C_YELLOW, " %s\n", text);

    log_state.current_indent++;
}

void klog_indent_leave() {
    log_state.current_indent--;
}

void klog_indent_reset() {
    log_state.current_indent = 0;
}

void klog_indent() {
    if (log_state.current_indent > 0)
        kprintf("%*s", log_state.current_indent*2, " ");
}

/* Setting colors */ 

static enum VGA_COLOR color_to_vga_color(enum LOG_C color) {
    switch (color) {
        case LOG_C_BLACK: return VGA_COLOR_BLACK;
        case LOG_C_WHITE: return VGA_COLOR_WHITE;
        case LOG_C_LRED:  return VGA_COLOR_LIGHT_RED;
        case LOG_C_LCYAN:  return VGA_COLOR_LIGHT_CYAN;
        case LOG_C_LGREY: return VGA_COLOR_LIGHT_GREY;
        case LOG_C_YELLOW: return VGA_COLOR_LIGHT_BROWN;
        case LOG_C_LBLUE: return VGA_COLOR_LIGHT_BLUE;
        case LOG_C_LGREEN: return VGA_COLOR_LIGHT_GREEN;
        case LOG_C_LMAGENTA: return VGA_COLOR_LIGHT_MAGENTA;
        case LOG_C_RED: return VGA_COLOR_RED;
        default: return VGA_COLOR_WHITE;
    }
}

void klog_color_set_fg(enum LOG_C color) {
    log_state.fg = color;
    if (log_state.enabled_vga) {
        vga_setfgcolor(color_to_vga_color(color));
    }
}

void klog_color_set_bg(enum LOG_C color) {
    log_state.bg = color;

    if (log_state.enabled_vga) {
        vga_setbgcolor(color_to_vga_color(color));
    }
}

enum LOG_C klog_color_get_bg() {
    return log_state.bg;
}

enum LOG_C klog_color_get_fg() {
    return log_state.fg;
}

int klog_initialize(enum LOG_C fg, enum LOG_C bg) {
    log_state.bg = bg;
    log_state.fg = fg;
    log_state.current_indent = 0;

    log_state.enabled_vga = false;
    log_state.initialized_vga = false;

    return 0;
}

/* Every channel has to be initialized manually at a state where its driver working is guaranteed 
 * Channels can be enabled and disabled later on after initialization */

int klog_initialize_vga() {
    /* TODO check if VGA is supported and report to caller if its not present */
    vga_initialize();
    log_state.initialized_vga = true;

    return 0;
}

int klog_enable_vga() {
    if (log_state.initialized_vga) {
        log_state.enabled_vga = true;
        klog_color_set_fg(log_state.fg);
        klog_color_set_bg(log_state.bg);

        return 0;
    }

    return 1;
}

int klog_disable_vga() {
    if (log_state.initialized_vga) {
        log_state.enabled_vga = false;

        return 0;
    }

    return 1;
}

/* Generalized kernel printf used by kernel subsystems and drivers to log information
 * Prints happen after indentation */

int vkprintf(const char* format, va_list args) {
    const uint32_t buffer_size = 512;
    char buffer[buffer_size];               /* 512 byte buffer allocation per singular message */

    int r = vsnprintf(buffer, buffer_size, format, args);

    if (r < 0)
        return r;

    /* Check each channel for availability, and if its present then log */
    if (log_state.enabled_vga)
        vga_print(buffer);

    /* Return no. of bytes written excluding null */
    return r;
}

int kprintf(const char* format, ...) {
    va_list args;
    va_start(args, format);
    int r = vkprintf(format, args);
    va_end(args);

    return r;
}


int kprintfc(enum LOG_C color, const char* format, ...) {
    enum LOG_C prev = log_state.fg;
    klog_color_set_fg(color);

    va_list args;
    va_start(args, format);
    int r = vkprintf(format, args);
    va_end(args);

    klog_color_set_fg(prev);

    return r;
}

int kerror(const char* format, ...) {
    enum LOG_C prev = log_state.fg;
    klog_color_set_fg(LOG_C_LRED);

    va_list args;
    va_start(args, format);

    int r = vkprintf(format, args);
    va_end(args);

    klog_color_set_fg(prev);

    return r;
}
