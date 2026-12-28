use ckernel64::state;
use core::panic::PanicInfo;

use ckernel64::logging::{klog_color_set_fg, klog_color_set_bg, LOG_C};

/* Panic handle for any Ring 0 rust kernel/driver code */
#[panic_handler]
pub fn panic(info: &PanicInfo) -> ! {
    /* Print panic message and location */ 
    unsafe {
        klog_color_set_bg(LOG_C::LOG_C_RED);
        klog_color_set_fg(LOG_C::LOG_C_WHITE);
    }

    crate::logging::kprintln!("Rust: {}", info.message());
        
    if let Some(location) = info.location() {
        crate::logging::kprintln!("Location: {}", location);
    } else {
        crate::logging::kprintln!("Location: Unknown");
    }

    unsafe {
        state::kernel_panic();
    }
}

pub fn lock() -> ! {
    unsafe {
        state::lock();
    }
}
