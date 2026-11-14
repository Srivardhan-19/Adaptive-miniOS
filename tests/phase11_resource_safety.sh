#!/usr/bin/env bash
set -euo pipefail

repo_root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
qemu_bin="${QEMU:-qemu-system-i386}"
log_file="${OUTPUT:-/tmp/adaptiveos-resource-safety-$(date +%Y%m%d-%H%M%S).log}"

if ! command -v "$qemu_bin" >/dev/null 2>&1; then
	echo "QEMU executable not found: $qemu_bin" >&2
	exit 2
fi

cd "$repo_root"
make kernel
echo "Running resource safety checks in QEMU; serial log: $log_file"

set +e
{
	sleep 1
	printf 'resinit 2 2\r'
	printf 'rescheck graph\r'
	printf 'resinit 2 2\r'
	printf 'resmax 0 0 1\r'
	printf 'resmax 0 1 1\r'
	printf 'resmax 1 0 1\r'
	printf 'resmax 1 1 1\r'
	printf 'resalloc 0 0 1\r'
	printf 'resalloc 1 1 1\r'
	printf 'rescheck graph\r'
	printf 'resinit 5 3\r'
	printf 'restotal 0 10\r'
	printf 'restotal 1 5\r'
	printf 'restotal 2 7\r'
	printf 'resmax 0 0 7\r'; printf 'resmax 0 1 5\r'; printf 'resmax 0 2 3\r'
	printf 'resmax 1 0 3\r'; printf 'resmax 1 1 2\r'; printf 'resmax 1 2 2\r'
	printf 'resmax 2 0 9\r'; printf 'resmax 2 1 0\r'; printf 'resmax 2 2 2\r'
	printf 'resmax 3 0 2\r'; printf 'resmax 3 1 2\r'; printf 'resmax 3 2 2\r'
	printf 'resmax 4 0 4\r'; printf 'resmax 4 1 3\r'; printf 'resmax 4 2 3\r'
	printf 'resalloc 0 1 1\r'
	printf 'resalloc 1 0 2\r'
	printf 'resalloc 2 0 3\r'; printf 'resalloc 2 2 2\r'
	printf 'resalloc 3 0 2\r'; printf 'resalloc 3 1 1\r'; printf 'resalloc 3 2 1\r'
	printf 'resalloc 4 2 2\r'
	printf 'resinfo\r'
	printf 'rescheck banker\r'
	sleep 1
} | timeout --signal=TERM 15s "$qemu_bin" -m 128M -kernel build/kernel.elf \
	-serial stdio -display none -no-reboot -no-shutdown > "$log_file" 2>&1
qemu_status=$?
set -e

if [[ "$qemu_status" -ne 124 && "$qemu_status" -ne 143 ]]; then
	cat "$log_file"
	echo "QEMU ended unexpectedly with status $qemu_status." >&2
	exit "$qemu_status"
fi

cat "$log_file"
grep -Fq 'RAG safety check: SAFE state' "$log_file" || { echo "Missing safe RAG result." >&2; exit 1; }
grep -Fq 'RAG safety check: UNSAFE state' "$log_file" || { echo "Missing unsafe RAG result." >&2; exit 1; }
grep -Fq 'Banker safety check: SAFE state; safe sequence: P1 -> P3 -> P4 -> P0 -> P2' "$log_file" || {
	echo "Missing expected Banker safe sequence." >&2
	exit 1
}
echo "Resource safety smoke checks passed."
