# AdaptiveOS

AdaptiveOS is an original educational operating system project for 32-bit x86. It is being built in testable milestones, beginning with a bootable kernel and then adding an interactive kernel console, real multitasking, adaptive scheduling, and scheduler monitoring.

This repository is being implemented independently. No source code, boot code, build scripts, or other implementation files are copied from the miniOS reference. General boot protocol details follow the published [GNU Multiboot Specification](https://www.gnu.org/software/grub/manual/multiboot/multiboot.html).

## Architecture choice

Phase 1 uses i386 protected mode, the Multiboot 1 handoff, and GRUB 2. GRUB handles BIOS boot and entering the kernel, leaving the project to focus on kernel initialization. This keeps the first build small and debuggable. The trade-off is a dependency on GRUB image tools and a 32-bit address space. QEMU's software emulation can run the kernel without hardware virtualization.

The kernel defines its own GDT and IDT after entry, uses VGA text memory and a COM1 serial console, configures the 8259 PIC and PIT, and reads the Multiboot memory map to seed a small aligned bump allocator. The allocator has no free operation yet. The command line accepts input through the emulated serial terminal, which works with QEMU's `-serial stdio` even when graphical display is disabled.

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

The kernel prints startup information and opens an interactive `adaptiveos>` prompt in the terminal. Type a command and press Enter. Press `Ctrl+A`, then `X` to quit QEMU.

## Phase status

### Phase 1 — Bootable kernel (complete)

Implemented: Multiboot entry, private GDT, IDT exception gates, serial and VGA startup output, PIC/PIT initialization, a periodic timer interrupt, Multiboot memory-map inspection, and a bounded bump allocator foundation.

### Phase 2 — Functional kernel console (complete)

Implemented commands: `help`, `clear`, `about`, `ticks`, and `meminfo`. `meminfo` reports the actual allocator arena size, allocated bytes, and remaining bytes derived from the Multiboot usable-memory entry. `tasks`, `schedinfo`, and `schedmode` respond that their subsystems are unavailable. Unknown commands receive an explicit error. Input supports Enter, backspace, and a bounded 127-character line over the COM1 serial terminal.


### Phase 3 — Kernel tasks and preemptive Round Robin (complete)

The kernel now schedules ring-0 kernel tasks that share one address space. The PIT runs at 100 Hz; after five timer ticks (50 ms), the timer ISR saves general and segment registers, calls the scheduler with the interrupted stack pointer, and restores the selected task's saved stack through `iret`. Each task starts with a prepared interrupt-compatible stack frame. The shell remains task 0 and provides a permanent runnable fallback.

Round Robin selects the next runnable task in ID order. Its quantum defaults to five ticks (50 ms) and `schedquantum [ticks]` safely reads or sets it from 1 to 100 ticks. `spawn [cpu|yield|once]` creates CPU-bound, frequently yielding, or finite test workloads. `yield` voluntarily gives up the current task's CPU. `stop <id>` terminates another task. A returning task is marked terminated and is not selected again. `tasks` lists IDs, states, CPU ticks, runnable wait ticks, yields, and selections. `schedinfo` reports scheduler decisions separately from actual context switches; `schedmode` reports that Round Robin is the only available policy.

This is kernel-level multitasking only: there is no user mode, process address-space isolation, blocking I/O, or task wakeup queue yet. CPU and runnable waiting time use 10 ms timer-tick resolution, so short bursts below one tick are not fully represented. Worker stacks are 4 KiB, and the current bump allocator cannot reclaim them; the task table allows 16 lifetime task IDs including the shell.

### Phase 3.5 — Serial command history (ready for user verification)

The serial shell recognizes the usual ANSI up/down escape sequences. Up recalls up to eight recent nonempty commands; down moves toward newer entries and restores the partially typed draft when leaving history navigation. Recalled lines can be edited at the end with backspace and executed normally. Left/right cursor editing and persistent history across reboots are not implemented.

### Testing

Phase 1 was built in WSL using GCC 13.3 and GNU ld 2.42. A direct QEMU Multiboot boot with 128 MiB RAM printed the startup banner and reported an available bump-allocator range of 133,005,312 bytes. The user also confirmed a boot with timer ticks advancing through 400.

Phase 2 was built in WSL and booted in QEMU with 128 MiB RAM. A serial-input smoke test exercised `help`, `about`, `ticks`, `meminfo`, the unavailable subsystem responses, and an unknown command. `ticks` reported the running timer at 100 Hz. QEMU input should be sent after the prompt appears; characters sent before UART initialization may be lost.

Phase 3 was built and exercised in WSL/QEMU with 128 MiB RAM. The smoke sequence launched CPU-bound and yielding tasks, listed them, queried scheduler counters, stopped a task, then launched a finite task and confirmed it reached `TERMINATED`. At the default five-tick quantum, one snapshot reported 44 scheduling decisions and 40 actual context switches. A second run set the quantum to one tick, rejected an invalid value of 101, and reported 140 decisions and 127 actual switches while the workloads were active. These are functional smoke-test observations, not comparative performance results. The user confirmed Phase 3 in WSL.

Phase 3.5 was built and booted in QEMU. A serial-input sequence verified up recall, down navigation, restoring a partially typed command, and executing recalled history. History is currently in-memory only and holds at most eight commands.

The ISO build is not yet verified: this WSL installation does not currently have `grub-file`, `grub-mkrescue`, or `xorriso`. Install the listed packages and run `make` / `make run` to verify the GRUB ISO path. The direct QEMU kernel target used for the phase checks is `make run-kernel`.

## Dependencies and licenses

- AdaptiveOS source: MIT License (see `LICENSE`).
- GCC, GNU Binutils, GNU Make, and GRUB: GNU GPL family licenses; installed from Ubuntu packages and not vendored here.
- xorriso: GPL-2.0-or-later; installed from Ubuntu packages and not vendored here.
- QEMU: GNU GPL; installed from Ubuntu packages and not vendored here.
- The Multiboot specification is documentation, not copied implementation code.

## Planned milestones

1. Bootable kernel and startup output (complete).
2. Functional kernel command line over serial (complete).
3. Task lifecycle and timer-driven context switching with round-robin scheduling (complete; awaiting user verification).
3.5. Bounded serial command history (current checkpoint; awaiting user verification).
4. Adaptive scheduling and measured statistics (next, after Phase 3.5 verification).
5. One additional feature selected to fit the verified kernel architecture.
