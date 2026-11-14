# Scheduler Tests

These checks run the actual kernel under QEMU. They inspect real PIT and scheduler counters; they do not emulate the scheduler in a host application.

## Repeatable Round Robin vs Adaptive run

From Ubuntu under WSL, in the repository root:

```sh
bash tests/phase7_scheduler_compare.sh
```

The script builds `build/kernel.elf`, boots it in QEMU, creates three CPU-bound workers, one frequent-yield worker, and one timed sleeper, then runs equal wall-clock windows under Round Robin and Adaptive. It resets counters before each window and prints `tasks` and `schedinfo` snapshots. Set a longer window with `TEST_SECONDS=5 bash tests/phase7_scheduler_compare.sh`. The script uses a timeout to close QEMU after collecting both snapshots.

Record the output when comparing runs. The two windows use the same task set, base quantum, QEMU memory size, and duration. Host load and QEMU timing can still vary, and these observations alone do not establish a performance improvement. The workload also has a sleeper that is blocked part of the time; compare its state and selection counts separately from continuously runnable tasks.

## Compare all three scheduler policies

```sh
bash tests/phase8_scheduler_compare.sh
```

This runs the same workload for equal windows under Round Robin, Adaptive, and Priority Round Robin. It gives the three CPU-bound tasks priorities 3, 2, and 1; the yielding and sleeping tasks use priority 1. The script resets counters and prints `tasks` and `schedinfo` after each window. Set `TEST_SECONDS=5` for five-second windows. Treat output as observed scheduler behavior, not a benchmark result.

## Repeated independent trials for the report

```sh
bash tests/phase9_scheduler_trials.sh
```

This defaults to five trials, with a fresh kernel/QEMU boot for every policy in every trial. Each boot uses the same mixed workload, 128 MiB QEMU memory, a five-tick base quantum, and a three-second observation window. The script writes one raw serial capture per trial/policy under a timestamped `/tmp/adaptiveos-phase9-*` directory and prints each capture. Adjust the experiment with:

```sh
TRIALS=10 TEST_SECONDS=5 bash tests/phase9_scheduler_trials.sh
RESULTS_DIR="$HOME/adaptiveos-results" bash tests/phase9_scheduler_trials.sh
```

Five trials means 15 QEMU boots. Preserve the raw files and record each policy's scheduling decisions and context switches from `schedinfo`, plus CPU, READY wait, yield, selection, and sleep-state data from `tasks`. Summarize trial-to-trial spread (for example, median and min/max) before making a performance claim. The test does not claim throughput or CPU utilization, and it is not a long-term starvation proof. It has been added as a reproducible test but its repeated runs must be performed in the target WSL environment before those results can be reported.

## Resource safety algorithms

```sh
bash tests/phase11_resource_safety.sh
```

This boots the kernel and checks three algorithm cases: a safe single-instance graph, an unsafe graph with a claim/allocation cycle, and the standard five-process, three-resource Banker example. Expected output includes `RAG safety check: SAFE state`, `RAG safety check: UNSAFE state`, and the Banker safe sequence `P1 -> P3 -> P4 -> P0 -> P2`. The script saves its serial transcript under `/tmp` and fails if an expected result is missing.

The shell resource lab takes scenario data through `resinit`, `restotal`, `resmax`, and `resalloc`; run `resinfo` to inspect it. `rescheck graph` only accepts single-instance resource types. `rescheck banker` reports a safe sequence for multi-instance safety analysis. These are kernel-resident algorithm demonstrations over entered process labels, not runtime locks owned by scheduler tasks. Banker’s algorithm checks safety to avoid unsafe allocations; it does not detect a current deadlock.

## Manual workload checklist

Each scenario can be run in a fresh `make run-kernel` session. Use `statsreset` before observing counters. Wait a few seconds before taking `tasks` and `schedinfo` snapshots.

| Check | Prompt commands | What to inspect |
|---|---|---|
| Single CPU-bound task | `schedmode rr`, `spawn cpu` | Task CPU ticks and selections increase. |
| Multiple CPU-bound tasks | `spawn cpu` three times | Every continuously ready task receives selections and accumulates CPU ticks. |
| Frequent yielding | `spawn yield` | Yield counter increases; task remains schedulable. |
| Timed block/wakeup | `spawn sleep` then repeat `tasks` | State is periodically `BLOCKED`, `SLEEP` counts down to zero, and selections increase after wakeup. |
| Mixed load | `spawn cpu`, `spawn yield`, `spawn sleep` | CPU, yield, and sleep behavior appears in the same snapshot. |
| RR vs Adaptive | Run the Phase 7 comparison script | Compare per-task assigned quanta, CPU/wait/yield counters, decisions, and context switches for equal windows. |
| RR, Adaptive, and Priority RR | Run the Phase 8 comparison script | Compare task CPU/wait/selection counts, quantum, static/effective priority, decisions, and context switches for equal windows. |
| Counter reset | `statsreset`, then `ticks`, `tasks`, `schedinfo` | Counters restart at the reset point; task IDs/states, mode, and base quantum remain. They accrue again immediately as the kernel runs. |
| Decision vs switch accounting | `schedinfo` while workers run | Scheduling decisions and actual context switches are separate counters. |
| Shell stability | Repeat `help`, `about`, `ticks`, `tasks`, `schedinfo`, `schedmode rr`, `schedmode adaptive`, and `statsreset` | Commands continue to return valid output without a kernel exception or hang. |

Priority RR supports static priorities 1–3 and wait-time aging. The current fairness check is limited to short observations; a complete long-duration starvation/fairness study remains future work.
