

<p align="center"><img src="assets/hypercube_white_transparent.png" width="25%"/></p>
<p align="center"><img src="assets/tesseract_text_white_transparent.png" width="45%"/></p>

## About the project

<p>
  <b>TesseractOS</b> is a 64-bit hobby kernel project that I intend to develop on the long term in my free time. I'd like to
  explore operating system design and architecture, try to be original when possible, and enjoy this slow sailing ride.

  The current goals and progress is mainly around working on intricate subsystem implementations rather than trying to
  patch together things quickly so that they 'just work'. I want to work with modern architecture and interfaces. So to try 
  to understand the modern stack in it's completeness I have emphasized very less on legacy support.

  Currently, it targets <i>x86_64</i>. Most near boot and primitive subsystem infrastructure is written primarily in C with assembly
  glued together for very low level interactions. Drivers are being written in Rust with the intention of memory safety and
  a more hosted setup, once the primitives are available. I am experimenting with this 3 language setup with well defined
  subsystem boundaries to gain benefit of each language in it's own domain of advantage.

  As handmade implies, no kernel or driver source code has used any AI generation or assistance. Though the Makefile build system
  among some other small IDE utility python scripts in this project are LLM generated for convenience. I soon plan on replacing 
  the build system with something more coherent.
</p>

## Progress and Features
Currently, it is in early stages of development. But here are some of the things I've worked with:<br>
* <h3>Boot</h3>

  - Grub is used as the primary bootloader with multiboot2 spec. Only BIOS is supported currently.
  - <b>boot32</b> is a 32 bit bootstrap bootloader and <b>kernel64</b> is the 64 bit kernel, both being compiled to ELF binaries.
  - Grub loads <b>boot32</b> in 32 bit protected mode which then sets up primitives, GDT, IDT and long mode paging.
    It includes an ELF64 parser which loads the kernel64 image (passed as multiboot2 module) in long mode into higher half virtual memory.

| |
:---:
<img src="assets/boot.png" width="50%"/> <br> Boot32.efi logging |

* <h3>Memory Management </h3>

  - A bump allocator is used primitively while bootstrapping the PMM
  - The PMM is designed to be a buddy allocator with native huge page support (upto order 18 or 1GB pages)
  - Page metadata lists are allocated per usable RAM zone and segmented to handle sparse physical memory.
  - Physical usable RAM zones are mirrored to virtual address with base 0xFFFFE... and owned by PMM
  - Pages are allocated implicitly by the paging subsystem and refcounts are tracked using hash table (open addressing linear probing, and multiplicative hash)
  - **TODO** - Virtual Memory Manager subsystem

| | |
:---:|:---:
<img src="assets/mem4.png" width="90%"/> Parsing memory map | <img src="assets/mem3.png" width="100%"/> Top level best-fit buddy allocation
<img src="assets/mem2.png" width="90%"/> Allocation logging and tracking | <img src="assets/mem1.png" width="100%"> Freelist logging

* <h3>APIC and Interrupts</h3>

  - The kernel initializes all x86_64 ISRs and exceptions which are stubbed to display any errors on panic.
  - Local and IO APICs are identified and initialized (with SMP in mind in the future).
  - OS can bind and configure GSI IRQ lines to Local APIC interrupt vectors.
  - **TODO** - Local APIC timer setup
  
* <h3>Drivers</h3>

  - Currently supports a VGA driver for logging
  - A PS/2 Controller and keyboard driver is in the works.
  - **TODO** - COM driver

* <h3>Other things</h3>

  - ACPI static table parsing and virtual memory mapping.
  - Rust wrappers for C kernel library. Runtime diagnostics and panic handling.

## Contributing
General bug fixes are appreciated and improvements to the build system are particularly welcome.<br>
As this is a personal learning project, I would like to work on features and subsystem code myself.<br>
All suggestions and feedback are always welcome.<br>

## Building
The build uses several custom built gcc cross compilers and involves rust and C binding
generation for interoperability. If you want to build it yourself: (Tested on linux)

* The project requires two GCC (cross) compilers, 
    - `i686-elf-gcc` - For 32 bit bootstrapping code
    - `x86_64-elf-gcc` - For the 64 bit main kernel
    - For more details: [OSDev wiki](https://wiki.osdev.org/GCC_Cross-Compiler)
* The assembler counterparts for the corresponding toolchains,
    - `i686-elf-as`
    - `x86_64-elf-as`
* The rust compiler `rustc` and binding generation tools,
    - `bindgen` - To generate rust bindings from C headers
    - `cbindgen` - To generate C bindings from rust crates
    - Both of which can be installed as rust crates via `cargo`
    
* They should all be available in path before build.

* Other dependencies:
    - `grub-mkrescue` is used to build the ISO.
    - `xorriso` must be installed aswell
  
* Run `./build.sh` which should invoke a `Makefile` and generate the ISO in the main directory.<br>
  Use `./run.sh` to test it out on `qemu`.
<hr> 
