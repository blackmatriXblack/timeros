.code16
.global _start
_start:
    mov $0x42, %al
    mov $0x3f8, %dx
    out %al, (%dx)
    hlt
.org 0x1FE
.word 0xAA55
