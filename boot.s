.section .text
.global _start
_start:
    jmp after_header

.align 4
.long 0x1BADB002
.long 0x00000003
.long -(0x1BADB002 + 0x00000003)

after_header:
    mov $stack_top, %esp
    call _kernel_main
    cli
halt_loop:
    hlt
    jmp halt_loop

.section .bss
.align 16
.skip 16384
stack_top:
