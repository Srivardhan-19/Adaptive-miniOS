#include "kernel.h"

struct multiboot_info {
	u32 flags;
	u32 mem_lower;
	u32 mem_upper;
	u32 boot_device;
	u32 cmdline;
	u32 mods_count;
	u32 mods_addr;
	u32 syms[4];
	u32 mmap_length;
	u32 mmap_addr;
} PACKED;

struct multiboot_mmap_entry {
	u32 size;
	u32 address_low;
	u32 address_high;
	u32 length_low;
	u32 length_high;
	u32 type;
} PACKED;

extern u8 kernel_end;
static u32 heap_next;
static u32 heap_limit;
static u32 heap_start;

static u32 align_up(u32 value, u32 alignment)
{
	return (value + alignment - 1) & ~(alignment - 1);
}

void memory_init(u32 magic, u32 info_address)
{
	struct multiboot_info *info = (struct multiboot_info *)info_address;
	u32 kernel_address = (u32)&kernel_end;
	u32 offset = 0;
	heap_next = align_up(kernel_address, 16);
	heap_start = heap_next;
	heap_limit = heap_next;
	if (magic != 0x2BADB002 || !(info->flags & (1u << 6))) {
		serial_write("[memory] Multiboot memory map unavailable; allocator disabled\n");
		return;
	}
	while (offset + sizeof(u32) <= info->mmap_length) {
		struct multiboot_mmap_entry *entry =
			(struct multiboot_mmap_entry *)(info->mmap_addr + offset);
		u32 entry_bytes = entry->size + sizeof(entry->size);
		if (entry->size < 20 || entry_bytes > info->mmap_length - offset)
			break;
		if (entry->type == 1 && entry->address_high == 0 &&
		    entry->address_low <= kernel_address && entry->length_high == 0) {
			u32 end = entry->address_low + entry->length_low;
			if (end < entry->address_low)
				end = 0xFFFFF000;
			if (end > heap_limit)
				heap_limit = end;
		}
		offset += entry_bytes;
	}
	if (heap_limit < heap_next)
		heap_limit = heap_next;
	serial_write("[memory] kernel end=");
	serial_write_hex(kernel_address);
	serial_write(" heap bytes=");
	serial_write_dec(heap_limit - heap_next);
	serial_write("\n");
}

void memory_get_stats(u32 *managed_bytes, u32 *used_bytes, u32 *free_bytes)
{
	*managed_bytes = heap_limit - heap_start;
	*used_bytes = heap_next - heap_start;
	*free_bytes = heap_limit - heap_next;
}

void *kmalloc(u32 bytes)
{
	u32 start = align_up(heap_next, 16);
	u32 size = align_up(bytes, 16);
	if (size < bytes || start > heap_limit || size > heap_limit - start)
		return (void *)0;
	heap_next = start + size;
	return (void *)start;
}
