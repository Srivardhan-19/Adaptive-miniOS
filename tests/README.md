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
