CC = gcc
OBJCOPY = objcopy
QEMU = "C:\Program Files\qemu\qemu-system-i386.exe"
CFLAGS = -m32 -ffreestanding -nostdlib -Wall -Wextra -O2

all: timeros.iso

timeros.exe: boot.s kernel.c
	$(CC) $(CFLAGS) "-Wl,-Ttext,0x100000" -o timeros.exe boot.s kernel.c

timeros.elf: timeros.exe
	$(OBJCOPY) -O elf32-i386 timeros.exe timeros.elf

boot16.bin: boot16.s
	$(CC) -m32 -nostdlib -Wl,-Ttext,0x7C00 -Wl,--oformat,binary -o boot16.bin boot16.s 2>&1

mkiso.exe: mkiso.c
	$(CC) -o mkiso.exe mkiso.c

timeros.iso: timeros.elf boot16.bin mkiso.exe
	.\mkiso.exe boot16.bin timeros.elf timeros.iso

run: timeros.iso
	$(QEMU) -cdrom timeros.iso -m 64 -serial stdio -display none -boot d

run-gui: timeros.iso
	$(QEMU) -cdrom timeros.iso -m 64 -serial stdio -boot d

run-kernel: timeros.elf
	$(QEMU) -kernel timeros.elf -m 64 -serial stdio -display none

run-kernel-gui: timeros.elf
	$(QEMU) -kernel timeros.elf -m 64 -serial stdio

clean:
	del /F /Q *.exe *.elf *.bin *.iso mkiso.exe 2>nul || rm -f *.exe *.elf *.bin *.iso mkiso.exe 2>/dev/null

.PHONY: all run run-gui run-kernel run-kernel-gui clean
