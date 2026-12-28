#![no_std]
#![no_main]

/* TODO We only use core now, but extending it to alloc once VMM is complete will give this driver
 * and all other drivers a general heap to work with and allow allocations */

#[unsafe(no_mangle)]
pub extern "C" fn hello() {
    kernel64::logging::kprintlnc!(kernel64::logging::LOG_C::LOG_C_YELLOW, "Hello {} {} {}", "how are you", 123, true);
}
