#include "kernel.h"

struct idt_entry {
	u16 offset_low;
	u16 selector;
	u8 zero;
	u8 attributes;
	u16 offset_high;
} PACKED;

struct idt_pointer {
	u16 limit;
	u32 base;
} PACKED;

static struct idt_entry idt[256];
extern void unexpected_isr(void);
extern void irq0_isr(void);
extern void reschedule_isr(void);
#define DECLARE_ISR(n) extern void isr##n(void)
DECLARE_ISR(0); DECLARE_ISR(1); DECLARE_ISR(2); DECLARE_ISR(3);
DECLARE_ISR(4); DECLARE_ISR(5); DECLARE_ISR(6); DECLARE_ISR(7);
DECLARE_ISR(8); DECLARE_ISR(9); DECLARE_ISR(10); DECLARE_ISR(11);
DECLARE_ISR(12); DECLARE_ISR(13); DECLARE_ISR(14); DECLARE_ISR(15);
DECLARE_ISR(16); DECLARE_ISR(17); DECLARE_ISR(18); DECLARE_ISR(19);
DECLARE_ISR(20); DECLARE_ISR(21); DECLARE_ISR(22); DECLARE_ISR(23);
DECLARE_ISR(24); DECLARE_ISR(25); DECLARE_ISR(26); DECLARE_ISR(27);
DECLARE_ISR(28); DECLARE_ISR(29); DECLARE_ISR(30); DECLARE_ISR(31);

static void idt_set(u32 vector, void (*handler)(void))
{
	u32 address = (u32)handler;
	idt[vector].offset_low = (u16)(address & 0xFFFF);
	idt[vector].selector = 0x08;
	idt[vector].zero = 0;
	idt[vector].attributes = 0x8E;
	idt[vector].offset_high = (u16)(address >> 16);
}

static inline void outb(u16 port, u8 value)
{
	__asm__ volatile ("outb %0, %1" : : "a"(value), "Nd"(port));
}

static void pic_remap(void)
{
	u8 master_mask = 0xFF;
	u8 slave_mask = 0xFF;
	__asm__ volatile ("inb $0x21, %0" : "=a"(master_mask));
	__asm__ volatile ("inb $0xA1, %0" : "=a"(slave_mask));
	outb(0x20, 0x11); outb(0xA0, 0x11);
	outb(0x21, 0x20); outb(0xA1, 0x28);
	outb(0x21, 0x04); outb(0xA1, 0x02);
	outb(0x21, 0x01); outb(0xA1, 0x01);
	(void)master_mask; (void)slave_mask;
	outb(0x21, 0xFE); /* unmask only PIT IRQ0 */
	outb(0xA1, 0xFF);
}

void interrupts_init(void)
{
	static void (*const exception_handlers[32])(void) = {
		isr0, isr1, isr2, isr3, isr4, isr5, isr6, isr7,
		isr8, isr9, isr10, isr11, isr12, isr13, isr14, isr15,
		isr16, isr17, isr18, isr19, isr20, isr21, isr22, isr23,
		isr24, isr25, isr26, isr27, isr28, isr29, isr30, isr31
	};
	struct idt_pointer pointer;
	u32 i;
	for (i = 0; i < 256; i++)
		idt_set(i, unexpected_isr);
	for (i = 0; i < 32; i++)
		idt_set(i, exception_handlers[i]);
	idt_set(32, irq0_isr);
	idt_set(48, reschedule_isr);
	pointer.limit = sizeof(idt) - 1;
	pointer.base = (u32)idt;
	__asm__ volatile ("lidt %0" : : "m"(pointer));
	pic_remap();
}

void timer_init(void)
{
	const u32 hz = 100;
	const u16 divisor = (u16)(1193182 / hz);
	outb(0x43, 0x36);
	outb(0x40, (u8)(divisor & 0xFF));
	outb(0x40, (u8)(divisor >> 8));
}

static volatile u32 ticks;

u32 timer_interrupt(u32 saved_stack)
{
	ticks++;
	outb(0x20, 0x20);
	return scheduler_timer_tick(saved_stack);
}

u32 timer_ticks(void)
{
	return ticks;
}

void performance_stats_reset(void)
{
	u32 flags;
	__asm__ volatile ("pushfl; popl %0; cli" : "=r"(flags) : : "memory");
	ticks = 0;
	scheduler_reset_stats();
	__asm__ volatile ("pushl %0; popfl" : : "r"(flags) : "memory", "cc");
}

void exception_dispatch(u32 vector, u32 error)
{
	__asm__ volatile ("cli");
	serial_write("\n[exception] vector=");
	serial_write_dec(vector);
	serial_write(" error=");
	serial_write_hex(error);
	serial_write("; system halted\n");
	for (;;)
		__asm__ volatile ("hlt");
}
