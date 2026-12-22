#!/usr/bin/env bash
# The pdfs library: tests/pdfs/pdfs.cby reads sample.pdf (made by
# make_sample.py: two pages, two links, contents) and checks what's in it,
# a page drawn included. Skipped without Poppler.
#
# Usage: run_pdfs_tests.sh ./cabby [run|compile]
source "$(dirname "${BASH_SOURCE[0]}")/common.sh"
CLI=$(from_here "${1:-}" cabby)
MODE=${2:-run}
needs "$CLI"
DIR=$ROOT/tests/pdfs
TMP=$(mktemp -d)
trap 'rm -rf "$TMP"' EXIT
printf 'use pdfs\nint main {\n\tprintln pdfs.can_open("sample.pdf"), pdfs.problem()\n\treturn 0\n}\n' > "$TMP/probe.cby"
probe=$(cd "$DIR" && "$CLI" "$TMP/probe.cby" 2>&1)
if [[ $probe == *Poppler* ]]; then
	echo "pdfs ($MODE): skipped (no Poppler)"
	exit 0
fi
cd "$DIR"
if [[ "$MODE" == compile ]]; then
	"$CLI" -c pdfs.cby -o "$TMP/pdfs" || { echo "FAIL pdfs (compile)"; exit 1; }
	out=$("$TMP/pdfs" 2>&1)
else
	out=$("$CLI" pdfs.cby 2>&1)
fi
if [[ $out == *"pdfs: all passed"* ]]; then
	echo "pdfs ($MODE): $(grep -c '^ok' <<< "$out") passed, 0 failed"
else
	echo "$out" | grep -v '^ok'
	echo "pdfs ($MODE): failed"
	exit 1
fi
