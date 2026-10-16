#ifndef ADAPTIVEOS_KERNEL_H
#define ADAPTIVEOS_KERNEL_H

typedef unsigned char u8;
typedef unsigned short u16;
typedef unsigned int u32;
typedef signed int i32;

#define PACKED __attribute__((packed))

void console_clear(void);
void console_write(const char *text);
void serial_write(const char *text);
void serial_write_hex(u32 value);
void serial_write_dec(u32 value);
void interrupts_init(void);
void timer_init(void);
void timer_interrupt(void);
void exception_dispatch(u32 vector, u32 error);
void memory_init(u32 multiboot_magic, u32 multiboot_info);
void *kmalloc(u32 bytes);

#endif
