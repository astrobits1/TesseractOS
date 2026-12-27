#![allow(dead_code)]

pub use kernel64::logging::*;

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

pub fn kputstringb(sb: &[u8]) -> i32 {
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
    ($format:expr, $($tail:expr),+) => {{
        let mut buffer = $crate::logging::StaticCstrBuffer{ buf:[0; 512], size:0 };

        if let Ok(()) = core::fmt::Write::write_fmt(
            &mut buffer, 
            core::format_args!($format, $($tail),+)) {

            if $crate::logging::kputstringb(&buffer.buf) < 0 {
                /* Error */
                Err(())
            } else {
                Ok(())
            }
        } else {
            Err(())
        }
    }};
}
