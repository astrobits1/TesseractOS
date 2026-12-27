/* Panic handler for any Ring 0 rust kernel/driver code */

use kernel64::state::{kernel_panic};
use core::panic::PanicInfo;

/* TODO: Elaborate on the PanicInfo */
#[panic_handler]
fn panic(_info: &PanicInfo) -> ! {
    unsafe {
        kernel_panic();
    }
}
