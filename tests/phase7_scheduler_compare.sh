#!/usr/bin/env bash
set -euo pipefail

repo_root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
test_seconds="${TEST_SECONDS:-3}"
qemu_bin="${QEMU:-qemu-system-i386}"
timeout_seconds=$((test_seconds * 2 + 10))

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

echo "AdaptiveOS Phase 7 scheduler comparison"
echo "Workload: 3 CPU-bound tasks, 1 yielding task, 1 timed sleeper"
echo "Window: ${test_seconds}s per policy; counters reset before each window"
echo "Read each tasks/schedinfo snapshot as observed data; runs are not a throughput benchmark."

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
	printf 'statsreset\r'
	sleep "$test_seconds"
	printf 'tasks\r'
	printf 'schedinfo\r'
	printf 'schedmode adaptive\r'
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
