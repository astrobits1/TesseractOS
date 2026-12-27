#![no_std]
#![no_main]

/* TODO We only use core now, but extending it to alloc once VMM is complete will give this driver
 * and all other drivers a general heap to work with and allow allocations */

use librs::logging;

#[unsafe(no_mangle)]
pub extern "C" fn hello() -> i32 {
    librs::kprint!("{} {}\n", "Testing something", 197);
}
