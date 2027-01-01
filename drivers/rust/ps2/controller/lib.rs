#![no_std]
#![no_main]

/* TODO We only use core now, but extending it to alloc once VMM is complete will give this driver
 * and all other drivers a general heap to work with and allow allocations */

use kernel64::globals::Global;
use kernel64::logging::*;
use ckernel64::cpu::io;

mod port;
use port::{Port, DeviceIdentity};

const PORT_DATA: u16 = 0x60;
const PORT_STATUS: u16 = 0x64;
const PORT_COMMAND: u16 = 0x64;

/* Read byte from the data port after ensuring availability */
pub fn read_data() -> u8 {
    unsafe {
        while io::in_u8(PORT_STATUS)&1 == 0 {}
        io::in_u8(PORT_DATA)
    }
}

/* Write byte to the data port after ensuring empty buffer */
pub fn write_data(byte: u8) {
    unsafe {
        while io::in_u8(PORT_STATUS)>>1&1 == 1 {}
        io::out_u8(PORT_DATA, byte);
    }
}

/* Even for command byte writes, input buffer should be empty 
 * (Source: http://wiki.osdev.org/I8042_PS/2_Controller) */
pub fn send_command(byte: u8) {
    unsafe {
        while io::in_u8(PORT_STATUS)>>1&1 == 1 {}
        io::out_u8(PORT_COMMAND, byte);
    }
}

pub struct ControllerState {
    port1: Port,
    port2: Port
}

impl ControllerState {
    const fn create() -> Self {
        Self {
            port1: Port::create(1),
            port2: Port::create(2)
        }
    } 
}

static STATE: Global<ControllerState> = Global::create(ControllerState::create());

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

    /* Disable IRQs for port 1 */
    config &= !1;
    /* Enable port clocks for port 1 */
    config &= !(1<<4);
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

    /* Test for 2nd port */
    /* Enable port 2*/
    send_command(0xA8);

    send_command(0x20);
    let mut config = read_data();
    let dual_channel: bool;
    
    if (config >> 5 & 1) == 0 {
        /* Second port clock is enabled, hence it is supported */
        /* Disable it again */
        send_command(0xA7);
        
        /* Disable IRQs of port 2, clock already enabled */
        config &= !0b10;

        send_command(0x60);
        write_data(config);
        dual_channel = true;
    } else {
        /* Second port not supported */
        dual_channel = false;
    }

    let port1_working;
    let mut port2_working = false;

    /* Test port 1 */
    send_command(0xAB);
    port1_working = read_data() == 0;

    /* Test port 2 */
    if dual_channel {
        send_command(0xA9);
        port2_working = read_data() == 0;
    }

    if !(port1_working || port2_working) {
        kprintln!("No functioning ports found, terminating controller");
        return 2;
    } else {
        kprintln!("Functional port(s) found: {}", (if port1_working {1} else {0}) + (if port2_working {1} else {0}));
    }

    /* All ports are disabled, enable those which are working with their IRQs */
    send_command(0x20);
    let mut config = read_data();

    if port1_working {
        config |= 1;
    }
    if port2_working {
        config |= 0b10;
    }
    send_command(0x60);
    write_data(config);

    let mut state = STATE.borrow_mut();

    if port1_working {
        /* Enable */
        send_command(0xAE);
        state.port1.enabled = true;
        state.port1.device_connected = true;

        /* TODO ID and reset the device */
    }
    if port2_working {
        send_command(0xA8);
        state.port2.enabled = true;
        state.port2.device_connected = true;
    }

    return 0;
}
