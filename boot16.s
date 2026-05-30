.code16
.section .text
.global _start
_start:
    mov $0x07C0, %ax
    mov %ax, %ds
    xor %ax, %ax
    mov %ax, %es
    mov %ax, %ss
    mov $0x7C00, %sp

    in $0x92, %al
    or $0x02, %al
    out %al, $0x92

    lgdt gdt_desc

    mov %cr0, %eax
    or $0x01, %al
    mov %eax, %cr0

    .byte 0x66, 0xEA
    .long 0x7C00 + pm_entry - _start
    .word 0x08

.code32
pm_entry:
    mov $0x10, %ax
    mov %ax, %ds
    mov %ax, %es
    mov %ax, %fs
    mov %ax, %gs
    mov %ax, %ss
    mov $0x7C00, %esp

    mov $'B', %al
    mov $0x3F8, %edx
    out %al, %dx

    mov $0x7E00, %esi
    mov $0x100000, %edi
    mov (0x7C00 + krn_size - _start), %ecx
    cld
    rep movsb

    mov $'C', %al
    mov $0x3F8, %edx
    out %al, %dx

    mov (0x7C00 + bss_start - _start), %edi
    mov (0x7C00 + bss_size - _start), %ecx
    xor %al, %al
    rep stosb

    mov $'D', %al
    mov $0x3F8, %edx
    out %al, %dx

    ljmp $0x08, $0x100000

.align 4
gdt:
    .quad 0x0000000000000000
    .quad 0x00CF9A000000FFFF
    .quad 0x00CF92000000FFFF
gdt_end:

gdt_desc:
    .word gdt_end - gdt - 1
    .long 0x7C00 + gdt - _start

.org 0x1F0
.align 4
krn_size: .long 0
bss_start: .long 0x105000
bss_size: .long 0

.org 0x1FE
.word 0xAA55
