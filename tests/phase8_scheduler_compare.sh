#!/usr/bin/env bash
set -euo pipefail

repo_root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
test_seconds="${TEST_SECONDS:-3}"
qemu_bin="${QEMU:-qemu-system-i386}"
timeout_seconds=$((test_seconds * 3 + 15))

if ! [[ "$test_seconds" =~ ^[1-9][0-9]*$ ]]; then
	echo "TEST_SECONDS must be a positive integer." >&2
	exit 2
fi
if ! command -v "$qemu_bin" >/dev/null 2>&1; then
	echo "QEMU executable not found: $qemu_bin" >&2
	exit 2
fi

cd "$repo_root"
make kernel

echo "AdaptiveOS Phase 8 scheduler comparison"
echo "Policies: Round Robin, Adaptive, Priority Round Robin"
echo "Workload: 3 CPU-bound tasks, 1 yielding task, 1 timed sleeper"
echo "Priority RR: CPU workers set to 3, 2, 1; yielding and sleeper set to 1"
echo "Window: ${test_seconds}s per policy; counters reset before each window"
echo "These are kernel counter observations, not a throughput benchmark."

set +e
{
	sleep 1
	printf 'schedquantum 5\r'
	printf 'schedmode rr\r'
	printf 'spawn cpu\r'
	printf 'spawn cpu\r'
	printf 'spawn cpu\r'
	printf 'spawn yield\r'
	printf 'spawn sleep\r'
	printf 'taskprio 1 3\r'
	printf 'taskprio 2 2\r'
	printf 'taskprio 3 1\r'
	printf 'taskprio 4 1\r'
	printf 'taskprio 5 1\r'
	printf 'statsreset\r'
	sleep "$test_seconds"
	printf 'tasks\r'
	printf 'schedinfo\r'
	printf 'schedmode adaptive\r'
	printf 'statsreset\r'
	sleep "$test_seconds"
	printf 'tasks\r'
	printf 'schedinfo\r'
	printf 'schedmode priority\r'
	printf 'statsreset\r'
	sleep "$test_seconds"
	printf 'tasks\r'
	printf 'schedinfo\r'
	printf 'stop 1\r'
	printf 'stop 2\r'
	printf 'stop 3\r'
	printf 'stop 4\r'
	printf 'stop 5\r'
	sleep 30
} | timeout --signal=TERM "${timeout_seconds}s" "$qemu_bin" \
	-m 128M -kernel build/kernel.elf -serial stdio -display none \
	-no-reboot -no-shutdown
qemu_status=$?
set -e

if [[ "$qemu_status" -ne 0 && "$qemu_status" -ne 124 && "$qemu_status" -ne 143 ]]; then
	echo "QEMU exited unexpectedly with status $qemu_status." >&2
	exit "$qemu_status"
fi
