# AdaptiveOS

AdaptiveOS is a small educational operating system for 32-bit x86. It supports Round Robin, an adaptive-quantum policy, and Priority Round Robin, with kernel counters that make their behavior observable in QEMU.

The implementation is original. No source files, boot code, build scripts, or other implementation from the miniOS reference project are reused. The boot protocol is based on the published [GNU Multiboot specification](https://www.gnu.org/software/grub/manual/multiboot/multiboot.html).

## Project metadata

| Item | Details |
|---|---|
| Project type | Educational, freestanding operating-system kernel |
| Primary languages | C (GNU C11) and x86 assembly (GNU assembler syntax) |
| Supporting formats | Makefile, linker script, GRUB configuration, and Bash test script |
| Target architecture | 32-bit x86 (i386), protected mode, single CPU |
| Boot interface | Multiboot 1; GRUB 2 for the ISO target |
| Build tools | GCC, GNU Binutils (`ld`/assembler), GNU Make; GRUB tools and xorriso for ISO creation |
| Run/test environment | Ubuntu or WSL with QEMU system emulation |
| Repository license | MIT; see [`LICENSE`](LICENSE) |
| Current milestone | Three scheduler policies implemented and compared; extended fairness and stability testing remains |

The kernel itself is freestanding C and assembly. Bash is used only by the host-side QEMU comparison script; it is not part of the kernel.

## Project status

Phases 1–6 are implemented and verified. The kernel now includes Priority Round Robin alongside Round Robin and Adaptive. A repeatable QEMU script compares all three policies; broader fairness and stability testing remains incomplete.

| Phase | Status | What is available |
|---|---|---|
| 1. Bootable kernel | Complete | Multiboot i386 kernel booted in QEMU; serial/VGA output, CPU tables, exceptions, PIT timer, memory map, and bump allocator foundation. |
| 2. Kernel console | Complete | Interactive serial shell with command parsing and useful responses. |
| 3. Multitasking | Complete | Kernel tasks, task lifecycle, timer-driven context switches, and baseline Round Robin scheduling. |
| 3.5. Command history | Complete | Up/down arrow history navigation for up to eight commands. |
| 4. Adaptive scheduling | Complete | Measured per-task quantum adjustment with Round Robin kept as a comparison mode. |
| 5. Performance monitoring | Complete | Timer, scheduler, and per-task counters plus atomic `statsreset`; reset preserves task states and scheduler configuration. |
| 6. Timed task blocking/wakeup | Complete | `task_sleep_ticks` blocks a task and the PIT wakes it when its countdown expires; `spawn sleep` demonstrates repeated sleep/wake cycles. |
| 7. RR/Adaptive testing | Complete | `tests/phase7_scheduler_compare.sh` compares both policies with matched mixed workloads; extended fairness and stability checks remain. |
| 8. Priority Round Robin | Implemented; user verified | `schedmode priority` selects highest effective priority, cycles among ties, and ages waiting tasks; `taskprio` sets static priorities. |
| 9. Three-policy comparison | Complete | `tests/phase8_scheduler_compare.sh` runs matched RR, Adaptive, and Priority RR windows in QEMU; the user ran it and reported counters. |
| 10. Repeated scheduler trials | Test added; results pending | `tests/phase9_scheduler_trials.sh` runs five independent trials by default, with a fresh QEMU boot for each policy. Repeated measurements have not yet been collected. |
| 11. Resource safety lab | Implemented; WSL verification pending | `rescheck graph` performs a single-instance claim/allocation graph safety check; `rescheck banker` uses the multi-instance Banker safety algorithm and prints a safe sequence when one exists. These analyze entered scenarios rather than live task locks. |

## What runs today

- The kernel boots in 32-bit protected mode through Multiboot 1.
- The kernel initializes its own GDT and IDT, configures the 8259 PIC and 8253/8254 PIT, and receives a 100 Hz timer interrupt.
- Output goes to VGA text memory and COM1 serial. The interactive command line uses serial input, which is convenient with QEMU's `-serial stdio`.
- The Multiboot memory map seeds a bounded bump allocator. `meminfo` reports the arena and its current use.
- Tasks execute as ring-0 kernel code in one shared address space. The timer interrupt saves the current register state and stack; the scheduler selects a saved task context to resume.
- Tasks can block for a requested number of PIT ticks. The timer wakes them at the end of the countdown; `spawn sleep` exercises this path repeatedly.
- Round Robin is the default policy. Adaptive mode changes per-task time quanta based on recent measured CPU bursts, voluntary yields, and runnable wait age.
- Priority Round Robin selects the highest effective-priority runnable task and uses cyclic order to break ties. A waiting task gains one effective-priority level for every 50 runnable wait ticks, up to level 3.
- The shell reports task and scheduler counters. The console sleeps between serial polls so idle waiting does not count as CPU time.
- The shell includes a bounded resource-safety lab. You can enter process/resource totals, allocations, and maximum claims, then inspect a single-instance resource-allocation graph or run the Banker safety check for multiple instances.

## Architecture and trade-offs

AdaptiveOS uses i386 protected mode, the Multiboot 1 handoff, and GRUB 2. GRUB handles the BIOS boot path and transfers control to the kernel. This keeps the boot code small and makes the kernel easy to run under QEMU. The trade-offs are a 32-bit address space and a dependency on GRUB tools when building a bootable ISO. QEMU software emulation does not require hardware virtualization.

The code is organized by responsibility:

```text
boot/       Multiboot entry and interrupt assembly stubs
grub/       GRUB configuration for the bootable ISO
kernel/     Initialization, console, interrupts, memory, tasks, scheduler
Makefile    Kernel, ISO, and QEMU targets
linker.ld   Kernel memory layout
README.md   Build guide, design, commands, results, and roadmap
```

## Relationship to the miniOS reference

[LiuMicheal/miniOS](https://github.com/LiuMicheal/miniOS) is an educational 32-bit x86 kernel project. Its README describes a C and x86-assembly codebase and a BIOS floppy boot flow that loads a boot sector, loader, and kernel. AdaptiveOS takes inspiration from the educational goal of making kernel mechanisms small enough to study; it does not reuse miniOS implementation code.

| Area | miniOS reference | AdaptiveOS |
|---|---|---|
| Educational focus | Demonstrating basic OS kernel subsystems and development concepts. | A compact kernel project centered on comparing Round Robin with a measurement-driven adaptive quantum policy. |
| Boot path | The reference README describes a floppy image and its own boot program/loader sequence. | Multiboot 1 handoff; GRUB is used for the ISO target, and QEMU can boot the ELF kernel directly for development. |
| Scheduler contribution | Used as a general OS learning reference; this project makes no claim that the reference lacks scheduling features. | Keeps Round Robin as a baseline and adapts each task's time quantum from measured CPU bursts, voluntary yields, and runnable wait age. |
| Observable behavior | The reference's documented modules and boot process provide OS-learning context. | Kernel shell commands expose task states, timing counters, scheduling decisions, context switches, and adaptive changes. |

In a presentation, describe AdaptiveOS as an independent educational kernel that shares the same broad learning domain and 32-bit x86 target as miniOS, while concentrating its own contribution on an observable RR-versus-adaptive scheduling experiment. The comparison is about project focus and implementation choices, not a claim that AdaptiveOS is a replacement or a production-ready operating system.

## Build and run in Ubuntu under WSL

Install the compiler, GRUB ISO tools, and QEMU:

```sh
sudo apt update
sudo apt install build-essential grub-pc-bin xorriso qemu-system-x86
```

Build the kernel and run it directly in QEMU:

```sh
make clean
make kernel
make run-kernel
```

`make run-kernel` uses QEMU's Multiboot loader and connects the serial console to the terminal. This is the path used for the milestone checks.

To build and boot a GRUB ISO instead:

```sh
make
make run
```

The ISO target uses `grub-file`, `grub-mkrescue`, and `xorriso`. The direct kernel/QEMU path has been verified. The ISO path still needs verification in an environment where all GRUB and xorriso tools are installed. In QEMU, type at the `adaptiveos>` prompt; use `Ctrl+A`, then `X` to exit.

## Shell commands

| Command | Behavior |
|---|---|
| `help` | List commands and workload types. |
| `clear` | Clear the console display. |
| `about` | Print the OS name, version, and architecture. |
| `ticks` | Show the PIT tick count and timer rate. |
| `meminfo` | Show allocator arena, allocated, and remaining bytes. |
| `tasks` | Show task IDs, states, names, CPU/wait ticks, yields, selections, assigned quantum, static/effective priority, and smoothed workload signals. |
| `spawn cpu` | Create a CPU-bound kernel task. |
| `spawn yield` | Create a task that frequently yields. |
| `spawn once` | Create a finite task that exits when it finishes. |
| `spawn sleep` | Create a task that blocks for ten PIT ticks, wakes, and repeats. |
| `stop <id>` | Mark a non-console task as terminated. |
| `yield` | Voluntarily yield the console task's CPU. |
| `schedinfo` | Show policy, base/current quantum, decisions, actual context switches, and adaptive adjustments. |
| `schedmode` | Show the current scheduler policy. |
| `schedmode rr` | Select baseline Round Robin. |
| `schedmode adaptive` | Select adaptive scheduling. |
| `schedmode priority` | Select Priority Round Robin. |
| `taskprio <id> <1..3>` | Set a non-console task's static priority; higher numbers have higher priority. |
| `schedquantum` | Show the base quantum in ticks. |
| `schedquantum <1..100>` | Set the base quantum in PIT ticks. |
| `statsreset` | Atomically reset timer, scheduler, and per-task counters without terminating tasks or changing the selected policy. |
| `resinit <processes> <types>` | Create an analysis scenario for 1–5 processes and 1–5 resource types; each type begins with one instance. |
| `restotal <resource-id> <instances>` | Set a resource type's total instance count (1–16). |
| `resmax <process-id> <resource-id> <maximum>` | Record a process's declared maximum claim for that resource type. |
| `resalloc <process-id> <resource-id> <units>` | Record the scenario's current allocation; it may not exceed the declared maximum or total. |
| `resinfo` | Show total/available resources, allocations, and maximum claims. |
| `rescheck graph` | For single-instance resource types, report SAFE if the claim/allocation graph has no cycle; report UNSAFE if it has one. |
| `rescheck banker` | Run the multi-instance safety algorithm; report SAFE and a safe sequence, or UNSAFE and processes that could not finish. |

### Resource safety lab

The resource commands analyze a small, explicitly entered scenario stored in kernel memory. Processes in this model are labels `P0`–`P4`; they are not scheduler task IDs, and the values do not represent locks held by the live kernel tasks. `resinit` sets each resource total and each process maximum claim to one by default. Set larger totals with `restotal` before entering larger maximum claims, then enter current allocations with `resalloc`. This keeps the classic algorithms small and observable while the kernel still lacks a general resource manager and mutex implementation.

For one instance of each resource type, `rescheck graph` builds a graph from assignment edges (resource to process) and remaining claim edges (process to resource). A cycle means the proposed allocation state is unsafe under those maximum-claim assumptions; it does not mean that the running kernel is currently deadlocked. For multiple instances, `rescheck banker` computes Available from total instances minus allocations, derives Need = Maximum − Allocation, and searches for a completion sequence. A safe sequence means each modeled process can finish in that order and release its allocation. Banker’s algorithm is an avoidance/safety check, not a deadlock detector or an automatic allocator.

Use `resinit` to reset the scenario, then set totals, maximum claims, and allocations. The test script [`tests/phase11_resource_safety.sh`](tests/phase11_resource_safety.sh) checks a safe graph, a cyclic/unsafe single-instance graph, and the standard five-process, three-resource Banker example.

The serial command line supports Enter and backspace and remembers up to eight recent nonempty commands. The up/down arrow keys navigate history; down from the newest history entry restores the partially typed command.

## Compare the scheduler policies

From the repository root in Ubuntu/WSL, run:

```sh
bash tests/phase8_scheduler_compare.sh
```

The script runs the same three CPU-bound tasks, yielding task, and timed sleeper under Round Robin, Adaptive, and Priority Round Robin. It resets counters before each equal-length observation window and prints `tasks` and `schedinfo` output. Priority RR assigns the CPU workers priorities 3, 2, and 1; the other workers use priority 1. Increase each window with `TEST_SECONDS=5 bash tests/phase8_scheduler_compare.sh`. The script closes QEMU with a timeout after the snapshots. Compare the observed counters and task states; values vary with QEMU/host timing and do not by themselves establish a performance winner.

For repeated, independent observations suitable for a fuller evaluation, run:

```sh
bash tests/phase9_scheduler_trials.sh
```

By default this runs five trials, restarting QEMU for each of the three policies in each trial, and saves raw serial captures under `/tmp/adaptiveos-phase9-*`. Set `TRIALS=10` or `TEST_SECONDS=5` to increase the run count or window. See [`tests/README.md`](tests/README.md) for what to record and how to interpret the results. The script is available, but repeated trial results are pending and are not claimed in this report.

## Timed task blocking and wakeup

`task_sleep_ticks(n)` marks the calling task `BLOCKED`, saves its interrupt context through the reschedule interrupt, and switches to another runnable task. On each PIT tick the kernel reduces the blocked task's sleep countdown. When the count reaches zero, the task becomes `READY` and can be selected again. The `tasks` table's `SLEEP` column shows remaining ticks for sleeping tasks; it is zero for tasks that are not sleeping. `spawn sleep` repeats a ten-tick sleep to make the transition observable while the shell remains available.

This is timer-based task sleep, not blocking I/O or a general event wait queue. Sleep duration resolution is 10 ms, and a woken task still waits for the cyclic scheduler to select it.

## Scheduler design

### Round Robin

Round Robin is the default and reference policy. Runnable tasks are selected cyclically by task ID. The default base quantum is five PIT ticks (50 ms), adjustable from 1 to 100 ticks. Voluntary yield can trigger a scheduling decision before the quantum expires.

### Adaptive policy

Adaptive mode keeps the same cyclic task selection order and changes the selected task's quantum. It uses bounded integer arithmetic and updates smoothed measurements after completed dispatches:

```text
new_average = (3 * previous_average + sample + 2) / 4
```

The CPU sample is timer-accounted CPU ticks used during the dispatch. The yield sample is 100 when the dispatch ends with a voluntary yield and 0 otherwise.

The policy applies these rules:

1. If the smoothed yield percentage is at least 60%, give the task half the base quantum, with a minimum of one tick.
2. If the smoothed CPU burst is at least 75% of the base quantum and the yield percentage is at most 25%, give it up to twice the base quantum, capped at 100 ticks.
3. If the task's runnable wait age reaches four base quanta, use the base quantum.

The wait-age rule limits longer CPU-bound quanta for tasks that have already waited. Since selection remains cyclic Round Robin, a ready task is eventually selected; the adaptive policy changes dispatch length rather than priority or selection order.

These are educational heuristics, not a claim of universally optimal scheduling. Samples use 10 ms PIT ticks, and EWMA smoothing means the policy reacts gradually. Sub-tick bursts are not measured precisely.

### Priority Round Robin

Priority Round Robin chooses the READY task with the highest effective priority. Static priority is an integer from 1 (lowest) to 3 (highest), set with `taskprio <id> <1..3>`; the console keeps its fixed priority. Tasks with equal effective priority are chosen cyclically in task-ID order. To reduce starvation, a task's effective priority increases by one for every 50 runnable wait ticks since its previous dispatch, capped at 3. This policy keeps the configured fixed quantum; it changes task selection order rather than adapting quantum length. `tasks` displays both `PRI` (static priority) and `EFF` (effective priority).

## Performance measurements

`ticks` reports total PIT ticks. `schedinfo` separates scheduling decisions from actual context switches: selecting the currently running task can be a decision without a context switch. It also reports the active policy, base quantum, current task quantum, and number of adaptive quantum changes.

`tasks` reports per-task CPU ticks, runnable waiting ticks, yields, selections, current quantum, static and effective priority, smoothed CPU burst, and smoothed yield percentage. CPU and wait values have 10 ms resolution. They are tick counters, not CPU-utilization percentages. The `YIELD%` column is the smoothed rate of voluntary-yield dispatches. `statsreset` disables interrupts while it resets total timer ticks, scheduler counters, per-task counters, and adaptive EWMA history. It leaves task states, task IDs, base quantum, priorities, and active scheduler policy unchanged; active tasks continue from the reset point.

## Observed milestone results

The kernel was built and run with 128 MiB in QEMU under WSL. The boot check displayed the startup banner and timer ticks. The console check exercised help, about, timer, memory, unavailable-subsystem, and invalid-command responses. Round Robin tests exercised CPU-bound and yielding workers, task termination, and separate scheduling-decision/context-switch counters. Command-history testing checked up/down navigation and restoration of a partially typed line.

A Phase 4 mixed-workload QEMU run observed the baseline assigning five ticks to the CPU-bound and yielding tasks. Under adaptive mode, the CPU-bound task received ten ticks with a smoothed CPU burst of nine ticks; the yielding task received two ticks with a smoothed yield rate of 99%. The user verified the phase and subsequently checked the task-table alignment with active and terminated tasks. The baseline and adaptive snapshots were taken at different times, so they demonstrate the policy reacting to workload measurements but do not establish a speedup or fairness guarantee under the full workload matrix.

The Phase 5 reset path was rebuilt from clean sources and exercised in WSL/QEMU while adaptive mode had CPU-bound and yielding tasks running. Before reset, the tasks had accumulated CPU, wait, yield, and selection counters. Immediately after `statsreset`, `ticks` returned 0, the task counters and scheduler counters were 0, both worker tasks remained present, and `schedinfo` still reported Adaptive with a five-tick base quantum. The user verified the command in WSL.

Phase 6 was clean-built and run in WSL/QEMU. Repeated `tasks` snapshots showed the sleeper `BLOCKED` with a decreasing remaining count (for example 6, then 10 after its next sleep, then 5); its selection count advanced across wake cycles. The shell remained responsive throughout. A mixed run with a CPU-bound task also showed normal CPU scheduling alongside the sleeper. The user verified this phase before continuing.

The Phase 7 comparison script was run in QEMU with a two-second observation window per policy, three CPU-bound workers, one yielding worker, one timed sleeper, and a five-tick base quantum. The captured Round Robin snapshot reported 78 scheduling decisions, 78 context switches, and zero adaptive adjustments. The Adaptive snapshot reported 54 decisions, 54 context switches, and two quantum adjustments; captured CPU-worker quanta were five or ten ticks, and the yielding task's smoothed yield rate was 93%. These are observations from one short run; host timing and snapshot alignment can vary, so they do not demonstrate an overall performance improvement.

The Priority Round Robin feature was clean-built and booted in QEMU. A smoke run confirmed the new policy command, priority-setting command, and `PRI`/`EFF` task columns; tasks configured at priorities 3, 2, and 1 showed different selection counts. The three-policy script was smoke-tested with one-second windows and emitted `tasks` and `schedinfo` snapshots for all policies. In the user's comparison run, Round Robin reported 108 scheduling decisions and 108 context switches; Adaptive reported 78 and 78; Priority Round Robin reported 71 decisions and 24 context switches. These are run-specific measurements. The difference between decisions and switches shows why both counters should be reported; the counts alone do not establish which scheduler is best, and task CPU/wait/selection data should be considered with them.

## Limitations

- This is a single-CPU kernel with no user mode, process isolation, or separate address spaces.
- Serial input is polled at 100 Hz; there is no keyboard driver or UART receive interrupt path.
- The memory allocator is a bump allocator with no free operation. Task stacks remain reserved after termination, and task slots are not reused; the task table supports 16 lifetime task IDs including the console.
- Timed sleep is implemented, but there are no general event wait queues, blocking I/O primitives, mutexes, semaphores, or SMP support. The console's timer wait only avoids busy-waiting between serial polls.
- Scheduler measurements use timer ticks and do not resolve activity shorter than a tick.
- The complete workload/fairness/stability matrix has not yet been run; scripts cover mixed workloads and the remaining manual scenarios are listed in `tests/README.md`.
- The direct QEMU kernel target is verified; the GRUB ISO target still needs a successful build and boot check.

## Remaining work

1. Expand repeatable tests to cover single CPU-bound tasks, long-term fairness/starvation, counter correctness, and repeated command use.
2. Verify the GRUB ISO build and boot path when the needed tools are available.

## License and dependencies

AdaptiveOS is distributed under the MIT License (see [`LICENSE`](LICENSE)). GCC, GNU Binutils, GNU Make, GRUB, xorriso, and QEMU are external tools installed from Ubuntu packages; their license terms remain those of their respective projects. No external implementation source is vendored in the repository.
