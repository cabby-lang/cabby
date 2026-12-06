#!/usr/bin/env bash
# C libraries: callbacks kept as values, structs as C lays them out
# (offsetof, a struct found from a field's address), extern library (zlib;
# libwayland-server, where it's installed), and cabby bind (a header, as
# Cabby declarations: each place and size checked by a C compiler, then
# used against the C beside it).
#   usage: run_c_tests.sh path/to/cabby [run|compile]
set -u
source "$(dirname "${BASH_SOURCE[0]}")/common.sh"
CLI=$(from_here "${1:-}" cabby)
needs "$CLI"
MODE=${2:-run}
DIR=$ROOT/tests/c
TMP=$(mktemp -d)
trap 'rm -rf "$TMP"' EXIT
export CABBY_CACHE="$TMP/cache"
pass=0 fail=0

run() {   # run FILE -> stdout of the program
	if [[ "$MODE" == "compile" ]]; then
		"$CLI" -c "$1" -o "$TMP/prog" >/dev/null 2>&1 && "$TMP/prog"
	else
		"$CLI" "$1"
	fi
}

check_output() {   # NAME FILE EXPECTED
	local got; got=$(run "$2" 2>&1)
	if [[ "$got" == "$3" ]]; then pass=$((pass+1)); else
		fail=$((fail+1)); echo "FAIL $1"; echo "  want: $3"; echo "  got:  $got"; fi
}

check_error() {   # NAME FILE MESSAGE
	local out; out=$("$CLI" --check "$2" 2>&1); local rc=$?
	if [[ $rc -ne 0 && "$out" == *"$3"* ]]; then pass=$((pass+1)); else
		fail=$((fail+1)); echo "FAIL $1"; echo "  want: $3"; echo "$out" | sed 's/^/  | /'; fi
}

check_output callbacks_kept "$DIR/callbacks.cby" $'notified, tag 1 data 7\nnotified, tag 2 data 7\nnotified, tag 3 data 7\nnotified, tag 4 data 7'
check_output c_layout "$DIR/layout.cby" $'C:     8 24 36 40 48 56\nCabby: 8 24 36 40 48 56\ninside: 16\n2.5 7 1.5 200\nthe same struct: true 7'
check_output extern_library "$DIR/zlib.cby" $'zlib true\ncrc32 of hello: 907060870'
# libwayland-server, where it's installed (Linux)
if ls /usr/lib/libwayland-server.so* /usr/lib/*/libwayland-server.so* /lib/*/libwayland-server.so* >/dev/null 2>&1; then
	mkdir -p -m 700 "$TMP/xdg"
	XDG_RUNTIME_DIR="$TMP/xdg" check_output wayland_server "$DIR/wayland.cby" $'socket: wayland-0\ndisplay destroyed; the server had ticked 3 times'
fi
# cabby bind: the header, written as Cabby's; its places and sizes checked
# by clang; then a program of Cabby's using them, with the C beside them
if command -v clang >/dev/null; then
	mkdir -p "$TMP/bind/shapes"
	cp "$DIR/shapes/shapes.h" "$DIR/shapes/shapes.c" "$TMP/bind/shapes/"
	cp "$DIR/shapes_use.cby" "$TMP/bind/"
	if "$CLI" bind "$TMP/bind/shapes/shapes.h" -o "$TMP/bind/shapes/shapes.hby" --check "$TMP/bind/check.c" 2>"$TMP/bind.err" &&
	   clang -c "$TMP/bind/check.c" -o "$TMP/bind/check.o" 2>>"$TMP/bind.err"; then
		pass=$((pass+1))
		check_output bind_used "$TMP/bind/shapes_use.cby" $'ring true 3 -4\n1.5 9.25 true 7 2.5\nhello 48879 13.875\na list of none: true\na cone has 1 sides'
		if grep -q '^// shape_move: left out' "$TMP/bind/shapes/shapes.hby" && grep -q '^extern int shape_log str Fmt, ...' "$TMP/bind/shapes/shapes.hby" &&
		   ! grep -q 'shape_twice' "$TMP/bind/shapes/shapes.hby" &&
		   grep -q '^callback unsigned int loud_count ' "$TMP/bind/shapes/shapes.hby" &&
		   grep -q '^struct loud {' "$TMP/bind/shapes/shapes.hby" && grep -q '^	loud_wlr_private WlrPrivate$' "$TMP/bind/shapes/shapes.hby" &&
		   grep -q '^	int AB$' "$TMP/bind/shapes/shapes.hby" &&
		   grep -q '^extern void scene_configure address scene_configure_struct C$' "$TMP/bind/shapes/shapes.hby"; then pass=$((pass+1)); else
			fail=$((fail+1)); echo "FAIL bind_functions"; sed 's/^/  | /' "$TMP/bind/shapes/shapes.hby"; fi
	else
		fail=$((fail+1)); echo "FAIL bind_checked"; sed 's/^/  | /' "$TMP/bind.err"
	fi
fi
if [[ "$MODE" == "run" ]]; then
	check_error text_of_a_number "$DIR/bad_text.cby" "'addresses.text' takes the address of C's text"
	check_error offsetof_no_field "$DIR/bad_offset.cby" "'point' has no field 'Z'"
	check_error callback_shape "$DIR/bad_shape.cby" "'wrong' isn't the shape of a 'notifier'"
fi

echo "C library tests ($MODE): $pass passed, $fail failed"
[[ $fail -eq 0 ]]
