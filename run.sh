qemu-system-x86_64 \
    -machine q35,acpi=on, \
    -bios /usr/share/qemu/bios-256k.bin \
    -m 512M \
    -cpu max \
    -cdrom Tesseract.iso
