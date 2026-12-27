#![allow(dead_code)]

use kernel64::logging::{kprintf};
pub use kernel64::logging::{LOG_C};

use core::fmt::{Error, Write, Display, self};
use core::ffi::{CStr};
use core::str;

#[derive(Debug)]
pub struct StaticCstrBuffer {
    /* C String buffer, null terminated characters */
    pub buf: [u8; 512],
    pub size: usize
}

impl Write for StaticCstrBuffer {
    fn write_str(&mut self, s: &str) -> Result<(), Error> {
        if s.is_ascii() {
            let mut len = s.len();

            /* Buffer full */
            if self.size == 511 {
                return Err(Error);
            }

            /* Truncate if too long */
            if self.size+len >= 512 {
                len = 511-self.size;
            }

            let b = s.as_bytes();
            self.buf[self.size..self.size+len].copy_from_slice(&b[..len]);
            self.buf[self.size+len] = '\0' as u8;
            self.size += len;

            Ok(()) 
        } else {
            Err(Error)
        }
    }
}

impl Display for StaticCstrBuffer {
    fn fmt(&self, f: &mut fmt::Formatter) -> fmt::Result {
        if let Ok(ref s) = str::from_utf8(&self.buf) {
            write!(f, "{}", s)
        } else {
            Err(Error)
        }
    }
}

pub fn kputstrb(sb: &[u8]) -> i32 {
    let cstr = CStr::from_bytes_with_nul(sb).unwrap();
    let ret: i32;

    unsafe {
        ret = kprintf(cstr.as_ptr());
    }

    ret
}

/* Accessible across all crates regardless of module scoping */
#[macro_export]
macro_rules! kprint {
    ($string:expr) => {{
        let mut buffer = $crate::logging::StaticCstrBuffer{ buf:[0; 512], size:0 };
        
        if let Ok(()) = core::fmt::Write::write_fmt(
            &mut buffer, 
            core::format_args!($string)) {

            let output = $crate::logging::kputstrb(&buffer.buf[..buffer.size+1]);
            if output < 0 {
                /* Error */
                panic!("Error writing string, got error {}", output);
            }
        } else {
            panic!("Format '{}' is invalid!", $string);
        }
    }};

    ($format:expr, $($tail:expr),+) => {{
        let mut buffer = $crate::logging::StaticCstrBuffer{ buf:[0; 512], size:0 };

        if let Ok(()) = core::fmt::Write::write_fmt(
            &mut buffer, 
            core::format_args!($format, $($tail),+)) {

            let output = $crate::logging::kputstrb(&buffer.buf[..buffer.size+1]);
            if output < 0 {
                /* Error */
                panic!("Error writing string, got error {}", output);
            }
        } else {
            panic!("Format '{}' is invalid!", $format);
        }
    }};
}

#[macro_export]
macro_rules! kprintln {
    ($text:expr) => {{
        $crate::kprint!("{}\n", $text);
    }};
    ($format:expr, $($tail:expr),+) => {{
        $crate::kprint!($format, $($tail),+);
        $crate::kprint!("\n");
    }};
}

#[macro_export]
macro_rules! kprintc {
    ($color:expr, $text:expr) => {{
        let prev;
        unsafe {
            prev = kernel64::logging::klog_color_get_fg();
            kernel64::logging::klog_color_set_fg($color);
        }
        $crate::kprint!($text);
        unsafe {
            kernel64::logging::klog_color_set_fg(prev);
        }
    }};

    ($color:expr, $format:expr, $($tail:expr),+) => {{
        let prev;
        unsafe {
            prev = kernel64::logging::klog_color_get_fg();
            kernel64::logging::klog_color_set_fg($color);
        }
        $crate::kprint!($format, $($tail),+);
        unsafe {
            kernel64::logging::klog_color_set_fg(prev);
        }
    }};
}

#[macro_export]
macro_rules! kprintlnc {
    ($color:expr, $text:expr) => {{
        $crate::kprintc!($color, "{}\n", $text);
    }};
    ($color:expr, $format:expr, $($tail:expr),+) => {{
        $crate::kprintc!($color, $format, $($tail),+);
        $crate::kprint!("\n");
    }};
}
