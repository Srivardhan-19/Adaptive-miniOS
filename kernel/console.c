#include "kernel.h"

#define VGA_TEXT ((volatile u16 *)0xB8000)
#define VGA_COLS 80
#define VGA_ROWS 25
#define VGA_ATTR 0x07
#define COM1 0x3F8

static u32 cursor;

static inline void outb(u16 port, u8 value)
{
	__asm__ volatile ("outb %0, %1" : : "a"(value), "Nd"(port));
}

static inline u8 inb(u16 port)
{
	u8 value;
	__asm__ volatile ("inb %1, %0" : "=a"(value) : "Nd"(port));
	return value;
}

static void serial_init(void)
{
	outb(COM1 + 1, 0x00);
	outb(COM1 + 3, 0x80);
	outb(COM1 + 0, 0x01); /* divisor 1: 115200 baud */
	outb(COM1 + 1, 0x00);
	outb(COM1 + 3, 0x03); /* 8 data bits, no parity, one stop bit */
	outb(COM1 + 2, 0xC7);
	outb(COM1 + 4, 0x0B);
}

static void serial_putc(char ch)
{
	while ((inb(COM1 + 5) & 0x20) == 0) {}
	outb(COM1, (u8)ch);
}

int serial_read_nonblocking(char *value)
{
	if ((inb(COM1 + 5) & 0x01) == 0)
		return 0;
	*value = (char)inb(COM1);
	return 1;
}

void serial_write(const char *text)
{
	while (*text) {
		if (*text == '\n')
			serial_putc('\r');
		serial_putc(*text++);
	}
}

void serial_write_hex(u32 value)
{
	static const char digits[] = "0123456789ABCDEF";
	int shift;
	serial_write("0x");
	for (shift = 28; shift >= 0; shift -= 4)
		serial_putc(digits[(value >> shift) & 0xF]);
}

void serial_write_dec(u32 value)
{
	char digits[11];
	u32 count = 0;
	if (value == 0) {
		serial_putc('0');
		return;
	}
	while (value && count < sizeof(digits)) {
		digits[count++] = (char)('0' + value % 10);
		value /= 10;
	}
	while (count)
		serial_putc(digits[--count]);
}

void console_clear(void)
{
	u32 i;
	serial_write("\033[2J\033[H");
	for (i = 0; i < VGA_COLS * VGA_ROWS; i++)
		VGA_TEXT[i] = ((u16)VGA_ATTR << 8) | ' ';
	cursor = 0;
}

void console_putc(char ch)
{
	u32 i;
	if (ch == '\n')
		serial_putc('\r');
	serial_putc(ch);
	if (ch == '\r')
		return;
	if (ch == '\n') {
		cursor = ((cursor / VGA_COLS) + 1) * VGA_COLS;
	} else if (ch == '\b' || (u8)ch == 0x7F) {
		if (cursor > 0) {
			cursor--;
			VGA_TEXT[cursor] = ((u16)VGA_ATTR << 8) | ' ';
		}
	} else if (cursor < VGA_COLS * VGA_ROWS) {
		VGA_TEXT[cursor++] = ((u16)VGA_ATTR << 8) | (u8)ch;
	}
	if (cursor >= VGA_COLS * VGA_ROWS) {
		for (i = 0; i < VGA_COLS * (VGA_ROWS - 1); i++)
			VGA_TEXT[i] = VGA_TEXT[i + VGA_COLS];
		for (; i < VGA_COLS * VGA_ROWS; i++)
			VGA_TEXT[i] = ((u16)VGA_ATTR << 8) | ' ';
		cursor = VGA_COLS * (VGA_ROWS - 1);
	}
}

void console_write(const char *text)
{
	while (*text)
		console_putc(*text++);
}

void console_write_dec(u32 value)
{
	char digits[10];
	u32 count = 0;
	if (value == 0) {
		console_putc('0');
		return;
	}
	while (value && count < sizeof(digits)) {
		digits[count++] = (char)('0' + value % 10);
		value /= 10;
	}
	while (count)
		console_putc(digits[--count]);
}

/* Called once before kernel_main prints anything. */
void console_init(void)
{
	serial_init();
	console_clear();
}
