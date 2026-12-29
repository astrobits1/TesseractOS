#![no_std]
#![no_main]

/* TODO We only use core now, but extending it to alloc once VMM is complete will give this driver
 * and all other drivers a general heap to work with and allow allocations */

use kernel64::logging::*;
use ckernel64::cpu::apic;

const IRQ_NUM: u8 = 1;

#[unsafe(no_mangle)]
pub extern "C" fn ps2_keyboard_initialize() -> core::ffi::c_int {
    kprintln!("PS/2 keyboard driver initializing");

    /* Get GSI number for keyboard driver from known IRQ number */
    let gsi;
    unsafe {
        type Entry = apic::ISA_IRQ_GSI_map_entry;
        let mut entry: Entry = Entry{ 
            GSI:0, 
            polarity:apic::APIC_IO_REDIR_POLARITY::APIC_IO_REDIR_POLARITY_HIGH, 
            trigger:apic::APIC_IO_REDIR_TRIGGER::APIC_IO_REDIR_TRIGGER_EDGE
        };

        if apic::apic_get_ISA_IRQ_GSI(IRQ_NUM, &mut entry as *mut Entry) != 0 {
            kprintln!("Couldn't get IRQ GSI for IRQ line {}", IRQ_NUM);
            return 1;
        }

        gsi = entry.GSI;
    }

    /* Map GSI to interrupt and unmask */
    unsafe {
        type Entry = apic::apic_io_redir_entry;

        let mut entry: Entry = Entry{
            vector: 0x60_u8,
            del_mode: apic::APIC_IO_REDIR_DELIVERY::APIC_IO_REDIR_DELIVERY_NORMAL,
            dest_mode: apic::APIC_IO_REDIR_DESTINATION::APIC_IO_REDIR_DESTINATION_PHYSICAL,
            dest_field: 0u8,
            polarity: apic::APIC_IO_REDIR_POLARITY::APIC_IO_REDIR_POLARITY_HIGH,
            trigger_mode: apic::APIC_IO_REDIR_TRIGGER::APIC_IO_REDIR_TRIGGER_EDGE,
            mask: true,

            /* Ignored as read only */
            del_status: 0u8,
            remote_irr: 0u8
        };

        if apic::apic_write_gsi_redir(gsi, &mut entry as *mut Entry) != 0 {
            kprintln!("Couldn't write redirection entry to IO APIC");
            return 2;
        }

        if apic::apic_set_mask_gsi_redir(gsi, false) != 0 {
            kprintln!("Couldn't unmask redirection entry in IO APIC");
            return 3;
        }

        kprintln!("Set IO redirection entry successfully at 0x{:X}", 0x60);
    }

    return 0;
}
