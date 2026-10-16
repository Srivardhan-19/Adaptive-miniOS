#ifndef ADAPTIVEOS_KERNEL_H
#define ADAPTIVEOS_KERNEL_H

typedef unsigned char u8;
typedef unsigned short u16;
typedef unsigned int u32;
typedef signed int i32;

#define PACKED __attribute__((packed))

void console_clear(void);
void console_write(const char *text);
void console_write_dec(u32 value);
void console_putc(char ch);
void serial_write(const char *text);
void serial_write_hex(u32 value);
void serial_write_dec(u32 value);
int serial_read_nonblocking(char *value);
void interrupts_init(void);
void timer_init(void);
void timer_interrupt(void);
u32 timer_ticks(void);
void exception_dispatch(u32 vector, u32 error);
void memory_init(u32 multiboot_magic, u32 multiboot_info);
void memory_get_stats(u32 *managed_bytes, u32 *used_bytes, u32 *free_bytes);
void *kmalloc(u32 bytes);
void shell_run(void);

#endif
