#!/usr/bin/env bash
set -euo pipefail

repo_root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
trials="${TRIALS:-5}"
test_seconds="${TEST_SECONDS:-3}"
qemu_bin="${QEMU:-qemu-system-i386}"
results_dir="${RESULTS_DIR:-/tmp/adaptiveos-phase9-$(date +%Y%m%d-%H%M%S)}"
policies=(rr adaptive priority)

for setting in trials test_seconds; do
	value="${!setting}"
	if ! [[ "$value" =~ ^[1-9][0-9]*$ ]]; then
		echo "$setting must be a positive integer." >&2
		exit 2
	fi
done
timeout_seconds=$((test_seconds + 8))
if ! command -v "$qemu_bin" >/dev/null 2>&1; then
	echo "QEMU executable not found: $qemu_bin" >&2
	exit 2
fi

cd "$repo_root"
make kernel
mkdir -p "$results_dir"

echo "AdaptiveOS repeated three-policy scheduler comparison"
echo "Trials: $trials; observation window: ${test_seconds}s per policy per trial"
echo "Each policy window starts a fresh QEMU/kernel boot with identical workload setup."
echo "Workload: 3 CPU workers (priorities 3/2/1), one yielding worker, one 10-tick sleeper"
echo "Quantum: 5 PIT ticks; QEMU RAM: 128 MiB"
echo "Raw serial captures: $results_dir"
echo "These are kernel-counter observations, not throughput or CPU-utilization measurements."

for ((trial = 1; trial <= trials; trial++)); do
	for policy in "${policies[@]}"; do
		log_file="$results_dir/trial-${trial}-${policy}.log"
		printf 'Trial: %s\nPolicy: %s\nWindow: %s seconds\nQuantum: 5 PIT ticks\nWorkload: 3 cpu, yield, sleep; CPU priorities 3/2/1; yield/sleep priority 1\n\n' \
			"$trial" "$policy" "$test_seconds" > "$log_file"
		echo "Trial $trial/$trials: $policy"
		set +e
		{
			sleep 1
			printf 'schedquantum 5\r'
			printf 'schedmode %s\r' "$policy"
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
			sleep 1
		} | timeout --signal=TERM "${timeout_seconds}s" "$qemu_bin" \
			-m 128M -kernel build/kernel.elf -serial stdio -display none \
			-no-reboot -no-shutdown >> "$log_file" 2>&1
		qemu_status=$?
		set -e
		cat "$log_file"
		if [[ "$qemu_status" -ne 124 && "$qemu_status" -ne 143 ]]; then
			echo "QEMU ended unexpectedly (status $qemu_status); see $log_file." >&2
			exit "$qemu_status"
		fi
	done
done

echo "All requested windows completed. Review raw captures in: $results_dir"
echo "Record decisions, switches, and per-task CPU/WAIT/SELECT/YIELDS from tasks and schedinfo."
echo "Do not infer a winner from switch counts alone; report trial-to-trial spread and task distribution."
