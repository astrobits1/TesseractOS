#![no_std]
#![no_main]

/* TODO We only use core now, but extending it to alloc once VMM is complete will give this driver
 * and all other drivers a general heap to work with and allow allocations */

use kernel64::logging::*;
use ckernel64::cpu::io;

const PORT_DATA: u16 = 0x60;
const PORT_STATUS: u16 = 0x64;
const PORT_COMMAND: u16 = 0x64;

/* Read byte from the data port after ensuring availability */
fn read_data() -> u8 {
    unsafe {
        while io::in_u8(PORT_STATUS)&1 == 0 {}
        io:: in_u8(PORT_DATA)
    }
}

/* Write byte to the data port after ensuring empty buffer */
fn write_data(byte: u8) {
    unsafe {
        while io::in_u8(PORT_STATUS)>>1&1 == 1 {}
        io::out_u8(PORT_DATA, byte);
    }
}

/* Even for command byte writes, input buffer should be empty 
 * (Source: http://wiki.osdev.org/I8042_PS/2_Controller) */
fn send_command(byte: u8) {
    unsafe {
        while io::in_u8(PORT_STATUS)>>1&1 == 1 {}
        io::out_u8(PORT_COMMAND, byte);
    }
}

/* Initialize the PS/2 controller, detect attached PS/2 devices */
#[unsafe(no_mangle)]
pub extern "C" fn ps2_controller_initialize() -> core::ffi::c_int {
    kprintln!("Initializing PS/2 controller");

    /* TODO Determine existence of PS/2 controller: Should be done using ACPI AML but for
     * now we assume it exists as there is no reliable alternative */

    /* Disable first & second port so we dont get disrupted during init */
    send_command(0xAD);     /* Disable first port */
    send_command(0xA7);     /* Disable second port if exists else ignored */

    /* Flush output buffer if data is stalled */
    unsafe {
        if io::in_u8(PORT_STATUS)&1 == 1 {
            read_data();
        }
    }

    /* Configure controller through configuration byte */
    send_command(0x20);
    let mut config = read_data();
    let config_old = config;

    /* Disable IRQs for port 1 and 2 */
    config &= !0b11;
    /* Enable port clocks for port 1 and 2 */
    config |= 0b11<<4;
    /* Disable port 1 translation */
    config &= !(1<<6);

    send_command(0x60);
    write_data(config);

    /* Perform self-test for controller */
    send_command(0xAA);
    let test_result = read_data();

    if test_result != 0x55 {
        kprintln!("PS/2 controller self-test failed");
        return 1;
    }

    /* TODO: Test for 2nd port properly and complete initialization */

    return 0;
}
