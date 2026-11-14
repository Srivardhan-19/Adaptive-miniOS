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
	resource_lab_init();
	scheduler_init();
	timer_init();
	console_write("CPU tables, exception gates, memory map, resource lab, scheduler, and PIT initialized.\n");
	console_write("Scheduler ready (Round Robin default). Timer runs at 100 Hz.\n");
	__asm__ volatile ("sti");
	shell_run();
}
