#![no_std]
#![no_main]

/* TODO We only use core now, but extending it to alloc once VMM is complete will give this driver
 * and all other drivers a general heap to work with and allow allocations */

use kernel64::logging;
use core::ffi::{CStr};

#[unsafe(no_mangle)]
pub extern "C" fn hello() {
    let msg: &CStr = c"Hello from rust";
    unsafe {
        logging::kprintfc(logging::LOG_C::LOG_C_LCYAN, msg.as_ptr());
    }
}
