#include "kernel.h"

#define INPUT_CAPACITY 128

static char input[INPUT_CAPACITY];

static int strings_equal(const char *left, const char *right)
{
	while (*left && *right && *left == *right) {
		left++;
		right++;
	}
	return *left == '\0' && *right == '\0';
}

static void print_unavailable(const char *feature)
{
	console_write(feature);
	console_write(" is unavailable: this subsystem has not been implemented yet.\n");
}

static void command_help(void)
{
	console_write("Commands: help, clear, about, ticks, meminfo, tasks, schedinfo, schedmode\n");
	console_write("tasks and scheduler commands will be enabled in later phases.\n");
}

static void command_meminfo(void)
{
	u32 managed;
	u32 used;
	u32 free_bytes;
	memory_get_stats(&managed, &used, &free_bytes);
	console_write("Kernel allocator arena (from Multiboot usable memory map):\n");
	console_write("  managed bytes: ");
	console_write_dec(managed);
	console_write("\n  allocated bytes: ");
	console_write_dec(used);
	console_write("\n  free bytes: ");
	console_write_dec(free_bytes);
	console_write("\n");
}

static void run_command(char *command)
{
	char *end;
	while (*command == ' ' || *command == '\t')
		command++;
	end = command;
	while (*end)
		end++;
	while (end > command && (end[-1] == ' ' || end[-1] == '\t'))
		*--end = '\0';
	if (*command == '\0')
		return;
	if (strings_equal(command, "help")) {
		command_help();
	} else if (strings_equal(command, "clear")) {
		console_clear();
	} else if (strings_equal(command, "about")) {
		console_write("AdaptiveOS 0.1 — educational kernel for x86 (32-bit)\n");
	} else if (strings_equal(command, "ticks")) {
		console_write("Timer ticks at 100 Hz: ");
		console_write_dec(timer_ticks());
		console_write("\n");
	} else if (strings_equal(command, "meminfo")) {
		command_meminfo();
	} else if (strings_equal(command, "tasks")) {
		print_unavailable("tasks");
	} else if (strings_equal(command, "schedinfo")) {
		print_unavailable("schedinfo");
	} else if (strings_equal(command, "schedmode")) {
		print_unavailable("schedmode");
	} else {
		console_write("Unknown command: ");
		console_write(command);
		console_write(". Type 'help' for available commands.\n");
	}
}

static void submit_line(u32 length, int overflowed)
{
	console_write("\n");
	if (overflowed) {
		console_write("Input too long (maximum 127 characters).\n");
	} else {
		input[length] = '\0';
		run_command(input);
	}
	console_write("adaptiveos> ");
}

void shell_run(void)
{
	u32 length = 0;
	int overflowed = 0;
	int previous_was_cr = 0;
	char ch;
	console_write("Type 'help' to list commands.\nadaptiveos> ");
	for (;;) {
		if (!serial_read_nonblocking(&ch)) {
			__asm__ volatile ("hlt");
			continue;
		}
		if (ch == '\n' && previous_was_cr) {
			previous_was_cr = 0;
			continue;
		}
		previous_was_cr = ch == '\r';
		if (ch == '\r' || ch == '\n') {
			submit_line(length, overflowed);
			length = 0;
			overflowed = 0;
		} else if (ch == '\b' || (u8)ch == 0x7F) {
			if (length > 0 && !overflowed) {
				length--;
				console_write("\b \b");
			}
		} else if ((u8)ch >= 0x20 && (u8)ch < 0x7F) {
			if (length + 1 < INPUT_CAPACITY && !overflowed) {
				input[length++] = ch;
				console_putc(ch);
			} else {
				overflowed = 1;
			}
		}
	}
}
