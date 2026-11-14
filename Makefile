CC := gcc
AS := gcc
LD := ld
GRUB_FILE := grub-file
GRUB_MKRESCUE := grub-mkrescue
QEMU := qemu-system-i386

BUILD := build
ISO_ROOT := $(BUILD)/iso
CFLAGS := -m32 -std=gnu11 -O2 -Wall -Wextra -Werror -ffreestanding \
	-fno-builtin -fno-pie -fno-pic -fno-stack-protector -fno-unwind-tables -fno-asynchronous-unwind-tables \
	-mno-sse -mno-mmx -msoft-float -Ikernel
ASFLAGS := -m32 -ffreestanding -fno-pie -fno-pic
LDFLAGS := -m elf_i386 -nostdlib -T linker.ld

C_SOURCES := kernel/kernel.c kernel/console.c kernel/interrupts.c kernel/memory.c kernel/resource_lab.c kernel/shell.c kernel/task.c
ASM_SOURCES := boot/entry.S boot/interrupts.S
OBJECTS := $(patsubst %.c,$(BUILD)/%.o,$(C_SOURCES)) \
	$(patsubst %.S,$(BUILD)/%.o,$(ASM_SOURCES))

.PHONY: all kernel iso check run run-kernel clean
all: iso

kernel: $(BUILD)/kernel.elf

$(BUILD)/kernel.elf: $(OBJECTS) linker.ld
	$(LD) $(LDFLAGS) -o $@ $(OBJECTS)

$(BUILD)/%.o: %.c kernel/kernel.h
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/%.o: %.S
	@mkdir -p $(dir $@)
	$(AS) $(ASFLAGS) -c $< -o $@

check: $(BUILD)/kernel.elf
	$(GRUB_FILE) --is-x86-multiboot $<

iso: check
	@mkdir -p $(ISO_ROOT)/boot/grub
	cp $(BUILD)/kernel.elf $(ISO_ROOT)/boot/kernel.elf
	cp grub/grub.cfg $(ISO_ROOT)/boot/grub/grub.cfg
	$(GRUB_MKRESCUE) -o $(BUILD)/adaptiveos.iso $(ISO_ROOT)

run: iso
	$(QEMU) -m 128M -cdrom $(BUILD)/adaptiveos.iso -boot d -serial stdio -display none -no-reboot -no-shutdown

run-kernel: kernel
	$(QEMU) -m 128M -kernel $(BUILD)/kernel.elf -serial stdio -display none -no-reboot -no-shutdown

clean:
	rm -rf $(BUILD)
