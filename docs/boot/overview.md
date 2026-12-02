# Overview

This section aims to document the booting process, architecture and internal
design decisions for the booting of the operating system, including the full 
transition from the bootloader to the kernel. The main focus of the boot
documentation is to describe the mechanism(s) and procedure to load the 
`kernel64` image on different types of configurations and with what protocols.

## Current support and future plans

Currently, GRUB is used as the bootloader with the `multiboot2` protocol,
though it is possible to load it with any `multiboot2` compliant bootloader
that supports ELF loading into 32 bit protected mode.
 `multiboot` isn't used as the project aims to be modern hardware compatible
and so that UEFI integration is easier. 

The OS is currently x86_64 only, and the current booting process works
through chainloading via GRUB as a 32 bit ELF file (`boot32.elf`) that 
enters 32 bit protected mode and then transitions into long mode for the 
64 bit kernel (`kernel64.elf`). 

This pathway only works for 64 bit machines that operate with legacy BIOS 
or 32 bit UEFI and hand over control in protected mode to GRUB or another 
compliant bootloader. And this is currently the only supported boot path.

Necessary hardware information is obtained through the `multiboot2`
header and then passed over to the kernel, explicitly after converting
it to a kernel recognized standard `bootinfo` struct. This is so that
we aren't limited to `multiboot2` protocol in terms of what we can pass,
and also as there will be other ways to load in the future as noted below.

In the future, direct 64 bit UEFI loading via (.EFI) would be the next step.
This would replace the `boot32.elf` 2nd stage bootloading with a different
intermediate that would end up loading the same `kernel64.elf` which would
require a well defined state to be documented.

## Index
#### `boot32.elf` - x86_64/64-bit BIOS 
- [Building and Linking](/docs/boot/boot32/toolchain.md)
	- [Linkage specifics](/docs/boot/boot32/linkage.md)
- [`Multiboot2` Header]
- [`boot32` Setup]
- [`boot32` Protocols and State]

