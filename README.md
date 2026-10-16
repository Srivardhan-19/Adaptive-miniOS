# AdaptiveOS

AdaptiveOS is an original educational operating system project for 32-bit x86. It is being built in testable milestones, beginning with a bootable kernel and then adding an interactive kernel console, real multitasking, adaptive scheduling, and scheduler monitoring.

This repository is being implemented independently. No source code, boot code, build scripts, or other implementation files are copied from the miniOS reference. General boot protocol details follow the published [GNU Multiboot Specification](https://www.gnu.org/software/grub/manual/multiboot/multiboot.html).

## Architecture choice

Phase 1 uses i386 protected mode, the Multiboot 1 handoff, and GRUB 2. GRUB handles BIOS boot and entering the kernel, leaving the project to focus on kernel initialization. This keeps the first build small and debuggable. The trade-off is a dependency on GRUB image tools and a 32-bit address space. QEMU's software emulation can run the kernel without hardware virtualization.

The kernel defines its own GDT and IDT after entry, uses VGA text memory and COM1 serial output, configures the 8259 PIC and PIT, and reads the Multiboot memory map to seed a small aligned bump allocator. The allocator has no free operation yet and is only a Phase 1 foundation.

## Build in Ubuntu under WSL

Install the required packages:

```sh
sudo apt update
sudo apt install build-essential grub-pc-bin xorriso qemu-system-x86
```

Build and validate the Multiboot image:

```sh
make clean
make
```

For an early boot check without creating an ISO, `make kernel` builds the Multiboot ELF and `make run-kernel` starts it with QEMU's Multiboot loader. The ISO target additionally needs `grub-file`, `grub-mkrescue`, and `xorriso` from the packages above.

Boot it in QEMU with serial output in the terminal:

```sh
make run
```

The kernel prints startup information and a timer tick line every second. Press `Ctrl+A`, then `X` to quit QEMU.

## Phase status

### Phase 1 — Bootable kernel

Implemented: Multiboot entry, private GDT, IDT exception gates, serial and VGA startup output, PIC/PIT initialization, a periodic timer interrupt, Multiboot memory-map inspection, and a bounded bump allocator foundation.

Not yet implemented: interactive keyboard console, task structures, context switching, schedulers, or performance counters. These will begin only after the Phase 1 image builds and boots successfully in WSL/QEMU.

### Testing

Phase 1 was built in WSL using GCC 13.3 and GNU ld 2.42. The kernel and both assembly files compiled and linked. A direct QEMU Multiboot boot with 128 MiB RAM printed the startup banner, reported an available bump-allocator range of 133,005,312 bytes, and emitted timer interrupts at ticks 100 and 200. QEMU was stopped after this smoke check.

The ISO build is not yet verified: this WSL installation does not currently have `grub-file`, `grub-mkrescue`, or `xorriso`. Install the listed packages and run `make` / `make run` to verify the GRUB ISO path. The user should independently repeat the Phase 1 check in WSL before the next milestone.

## Dependencies and licenses

- AdaptiveOS source: MIT License (see `LICENSE`).
- GCC, GNU Binutils, GNU Make, and GRUB: GNU GPL family licenses; installed from Ubuntu packages and not vendored here.
- xorriso: GPL-2.0-or-later; installed from Ubuntu packages and not vendored here.
- QEMU: GNU GPL; installed from Ubuntu packages and not vendored here.
- The Multiboot specification is documentation, not copied implementation code.

## Planned milestones

1. Bootable kernel and startup output (current phase).
2. Functional kernel command line and keyboard input.
3. Task lifecycle and timer-driven context switching with round-robin scheduling.
4. Adaptive scheduling and measured statistics.
5. One additional feature selected to fit the verified kernel architecture.
