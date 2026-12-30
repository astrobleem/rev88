/* QEMU test fixture only. Boot this read-only floppy ahead of a disposable
   ELKS hard disk. The standard PC disk may ignore mem= in /bootopts.
   Lower the BIOS base-memory report before ELKS asks INT 12h, then load
   the original hard disk boot sector. Never write a disk or increase RAM.
   Assemble with GNU as --32 --defsym limit=608 and link at 0x0600. */
.code16
.globl _start
_start:
    cli
    xor %ax,%ax
    mov %ax,%ss
    mov $0x7c00,%sp
    mov %ax,%ds
    mov %ax,%es
    sti
    cld
    mov $0x7c00,%si
    mov $0x0600,%di
    mov $256,%cx
    rep movsw
    ljmp $0,$relocated
relocated:
    cmpw $limit,0x413
    jb boot
    movw $limit,0x413
boot:
    mov $0x0201,%ax
    mov $0x7c00,%bx
    mov $1,%cx
    mov $0x80,%dx
    int $0x13
    jc failed
    mov $0x80,%dx
    ljmp $0,$0x7c00
failed:
    int $0x18
    .org 510
    .word 0xaa55
    .org 1474560
