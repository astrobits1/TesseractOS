qemu-system-x86_64 \
    -machine pc,acpi=on \
    -bios /usr/share/qemu/bios-256k.bin \
    -m 512M \
    -cpu max \
    -cdrom MegaOS.iso
