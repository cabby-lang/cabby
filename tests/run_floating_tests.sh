#!/usr/bin/env bash
# A canvas floating over a gui window (add_floating_canvas, float_at): it's
# drawn over the canvas under it (its color there), a click there is its,
# and once it's hidden a click there goes to what's under it; and a bar
# made shorter (canvas.set_size), what's under it moving up. Skipped
# without the gui library.
#
# Usage: run_floating_tests.sh ./cabby [run|compile]
source "$(dirname "${BASH_SOURCE[0]}")/common.sh"
CLI=$(from_here "${1:-}" cabby)
MODE=${2:-run}
needs "$CLI"
LIBDIR=${CABBY_LIB:-$(dirname "$CLI")/lib}
if [[ ! -f "$LIBDIR/libcabbygui.so" && ! -f "$LIBDIR/libcabbygui.dylib" ]]; then
	echo "floating ($MODE): skipped (no gui library)"
	exit 0
fi
TMP=$(mktemp -d)
trap 'rm -rf "$TMP"' EXIT
prog=("$CLI" "$ROOT/tests/floating/floating.cby")
if [[ "$MODE" == compile ]]; then
	if ! "$CLI" -c "$ROOT/tests/floating/floating.cby" -o "$TMP/floating" > "$TMP/err" 2>&1; then
		echo "FAIL floating (compile)"; head -10 "$TMP/err" | sed 's/^/  | /'
		echo "floating ($MODE): 0 passed, 1 failed"
		exit 1
	fi
	prog=("$TMP/floating")
fi
(export CABBY_GUI_SCRIPT="wait 50; pixel 250 70; mouse 250 70; wait 20; pixel 250 70; mouse 250 70; close"; timeout 60 "${prog[@]}") > "$TMP/out" 2> "$TMP/err"
pass=0; fail=0
check() {
	if grep -qF -- "$1" "$TMP/out"; then
		pass=$((pass+1))
	else
		fail=$((fail+1)); echo "FAIL floating ($MODE): $2"; sed 's/^/  | /' "$TMP/out" | head -8; head -3 "$TMP/err" | sed 's/^/  ! /'
	fi
}
check "pixel 250 70: #ee8833" "drawn over the canvas under it"
check "float clicked at 50 30" "a click on it is its (where on it)"
check "pixel 250 70: #3366cc" "hidden, the canvas under it shows"
check "main clicked" "hidden, a click there goes to what's under it"
# a bar made shorter (canvas.set_size): what's under it moves up
bprog=("$CLI" "$ROOT/tests/floating/bar.cby")
if [[ "$MODE" == compile ]]; then
	"$CLI" -c "$ROOT/tests/floating/bar.cby" -o "$TMP/bar" > "$TMP/err" 2>&1 && bprog=("$TMP/bar")
fi
(export CABBY_GUI_SCRIPT="wait 50; pixel 200 70; mouse 200 20; wait 50; pixel 200 70; close"; timeout 60 "${bprog[@]}") > "$TMP/out" 2> "$TMP/err"
check "pixel 200 70: #cc3333" "a bar 100 high: its colour at 70"
check "bar shorter" "a click: set_size 0, 40"
if grep -q "pixel 200 70: #3366cc" "$TMP/out"; then pass=$((pass+1)); else fail=$((fail+1)); echo "FAIL floating ($MODE): the bar made shorter: what's under it at 70 now"; sed 's/^/  | /' "$TMP/out"; fi
echo "floating ($MODE): $pass passed, $fail failed"
[[ $fail -eq 0 ]]
