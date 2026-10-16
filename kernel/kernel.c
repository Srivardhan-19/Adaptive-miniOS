#include "kernel.h"

void console_init(void);

void kernel_main(u32 multiboot_magic, u32 multiboot_info)
{
	__asm__ volatile ("cli; cld");
	console_init();
	console_write("AdaptiveOS kernel starting...\n");
	console_write("Architecture: x86 (32-bit protected mode)\n");
	if (multiboot_magic != 0x2BADB002) {
		console_write("Boot error: invalid Multiboot handoff.\n");
		for (;;)
			__asm__ volatile ("hlt");
	}
	interrupts_init();
	memory_init(multiboot_magic, multiboot_info);
	timer_init();
	console_write("CPU tables, exception gates, memory map, and PIT initialized.\n");
	console_write("Phase 1 boot milestone reached. Timer runs at 100 Hz.\n");
	__asm__ volatile ("sti");
	for (;;)
		__asm__ volatile ("hlt");
}
