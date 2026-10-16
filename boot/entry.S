/* AdaptiveOS entry point for the Multiboot 1 i386 handoff. */
.set MB_MAGIC,    0x1BADB002
.set MB_FLAGS,    0x00000003
.set MB_CHECKSUM, -(MB_MAGIC + MB_FLAGS)

.section .multiboot, "a"
.align 4
.long MB_MAGIC
.long MB_FLAGS
.long MB_CHECKSUM

.section .text
.code32
.global _start
.type _start, @function
.extern kernel_main

_start:
	cli
	cld
	movl $kernel_stack_top, %esp
	movl %eax, %esi
	movl %ebx, %edi
	lgdt gdt_descriptor
	ljmp $0x08, $1f
1:
	movw $0x10, %ax
	movw %ax, %ds
	movw %ax, %es
	movw %ax, %fs
	movw %ax, %gs
	movw %ax, %ss
	pushl %edi                 /* Multiboot information pointer */
	pushl %esi                 /* Multiboot boot magic */
	call kernel_main
2:
	cli
	hlt
	jmp 2b
.size _start, .-_start

.section .rodata
.align 8
gdt:
	.quad 0x0000000000000000
	.quad 0x00cf9a000000ffff  /* flat 4 GiB code */
	.quad 0x00cf92000000ffff  /* flat 4 GiB data */
gdt_end:
gdt_descriptor:
	.word gdt_end - gdt - 1
	.long gdt

.section .bss
.align 16
kernel_stack_bottom:
	.skip 16384
kernel_stack_top:

.section .note.GNU-stack,"",@progbits
