use ckernel64::logging::{kprintf};
pub use ckernel64::logging::{LOG_C};

use core::fmt::{self, Error, Write, Display};
use core::ffi::{CStr};
use core::str;

#[derive(Debug)]
pub struct StaticCstrBuffer<const CAP: usize> {
    /* C String buffer, null terminated characters */
    pub buf: [u8; CAP],
    pub size: usize
}

impl<const CAP: usize> Write for StaticCstrBuffer<CAP> {
    fn write_str(&mut self, s: &str) -> Result<(), Error> {
        if s.is_ascii() {
            let mut len = s.len();

            /* Buffer full */
            if self.size == CAP-1 {
                return Err(Error);
            }

            /* Truncate if too long */
            if self.size+len >= CAP {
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

impl<const CAP: usize> Display for StaticCstrBuffer<CAP> {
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
    ($format:expr $(, $tail:expr)* $(,)?) => {{
        const CAP: usize = 512;
        let mut buffer = $crate::logging::StaticCstrBuffer::<CAP>{ buf:[0; CAP], size:0 };

        if let Ok(()) = core::fmt::Write::write_fmt(
            &mut buffer, 
            core::format_args!($format $(,$tail)*)) {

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
    ($format:expr $(,$tail:expr)* $(,)?) => {{
        $crate::logging::kprint!($format $(,$tail)*);
        $crate::logging::kprint!("\n");
    }};
}

#[macro_export]
macro_rules! kprintc {
    ($color:expr, $format:expr $(,$tail:expr)* $(,)?) => {{
        let prev;
        unsafe {
            prev = ckernel64::logging::klog_color_get_fg();
            ckernel64::logging::klog_color_set_fg($color);
        }
        $crate::logging::kprint!($format $(,$tail)*);
        unsafe {
            ckernel64::logging::klog_color_set_fg(prev);
        }
    }};
}

#[macro_export]
macro_rules! kprintlnc {
    ($color:expr, $format:expr $(,$tail:expr)* $(,)?) => {{
        $crate::logging::kprintc!($color, $format $(,$tail)*);
        $crate::logging::kprint!("\n");
    }};
}

pub use {kprint, kprintc, kprintln, kprintlnc};
