/* i386 exception and timer interrupt entry stubs. */
.section .text
.code32

.extern exception_dispatch
.extern timer_interrupt
.extern scheduler_reschedule

.macro EXCEPTION_NOERR number
.global isr\number
isr\number:
	pushl $0
	pushl $\number
	jmp exception_common
.endm

.macro EXCEPTION_ERR number
.global isr\number
isr\number:
	pushl $\number
	jmp exception_common
.endm

.global unexpected_isr
unexpected_isr:
	pushl $0
	pushl $255
	jmp exception_common

EXCEPTION_NOERR 0
EXCEPTION_NOERR 1
EXCEPTION_NOERR 2
EXCEPTION_NOERR 3
EXCEPTION_NOERR 4
EXCEPTION_NOERR 5
EXCEPTION_NOERR 6
EXCEPTION_NOERR 7
EXCEPTION_ERR   8
EXCEPTION_NOERR 9
EXCEPTION_ERR   10
EXCEPTION_ERR   11
EXCEPTION_ERR   12
EXCEPTION_ERR   13
EXCEPTION_ERR   14
EXCEPTION_NOERR 15
EXCEPTION_NOERR 16
EXCEPTION_ERR   17
EXCEPTION_NOERR 18
EXCEPTION_NOERR 19
EXCEPTION_NOERR 20
EXCEPTION_ERR   21
EXCEPTION_NOERR 22
EXCEPTION_NOERR 23
EXCEPTION_NOERR 24
EXCEPTION_NOERR 25
EXCEPTION_NOERR 26
EXCEPTION_NOERR 27
EXCEPTION_NOERR 28
EXCEPTION_ERR   29
EXCEPTION_ERR   30
EXCEPTION_NOERR 31

.global irq0_isr
irq0_isr:
	pushal
	cld
	pushl %ds
	pushl %es
	pushl %fs
	pushl %gs
	movw $0x10, %ax
	movw %ax, %ds
	movw %ax, %es
	movl %esp, %eax
	pushl %eax
	call timer_interrupt
	addl $4, %esp
	movl %eax, %esp
	popl %gs
	popl %fs
	popl %es
	popl %ds
	popal
	iret

.global reschedule_isr
reschedule_isr:
	pushal
	cld
	pushl %ds
	pushl %es
	pushl %fs
	pushl %gs
	movw $0x10, %ax
	movw %ax, %ds
	movw %ax, %es
	movl %esp, %eax
	pushl %eax
	call scheduler_reschedule
	addl $4, %esp
	movl %eax, %esp
	popl %gs
	popl %fs
	popl %es
	popl %ds
	popal
	iret

exception_common:
	pushal
	cld
	pushl %ds
	pushl %es
	pushl %fs
	pushl %gs
	movw $0x10, %ax
	movw %ax, %ds
	movw %ax, %es
	/* At this point vector and error are at offsets 48 and 52. */
	pushl 52(%esp)
	pushl 52(%esp)
	call exception_dispatch
	addl $8, %esp
	popl %gs
	popl %fs
	popl %es
	popl %ds
	popal
	addl $8, %esp
	iret

.section .note.GNU-stack,"",@progbits
