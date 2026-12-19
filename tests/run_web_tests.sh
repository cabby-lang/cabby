#!/usr/bin/env bash
# The web library (`use web`: pages in gtk windows, drawn by WebKitGTK):
# each program in tests/web runs in a virtual display, its pages served by
# a small web server on this computer (@SITE@ in it is that server's
# address), and must print what its //> lines say.
#
# Usage: run_web_tests.sh ./cabby [run|compile]
source "$(dirname "${BASH_SOURCE[0]}")/common.sh"
CLI=$(from_here "${1:-}" cabby)
MODE=${2:-run}
needs "$CLI"
LIBDIR=${CABBY_LIB:-$(dirname "$CLI")/lib}
if [[ ! -f "$LIBDIR/libcabbyweb.so" ]] || ! command -v xvfb-run > /dev/null || ! command -v python3 > /dev/null; then
	echo "web ($MODE): skipped (no WebKitGTK 6.0)"
	exit 0
fi
TMP=$(mktemp -d)
PORT=$((20000 + RANDOM % 20000))
python3 -m http.server "$PORT" --bind 127.0.0.1 -d "$ROOT/tests/web/site" > /dev/null 2>&1 &
SERVER=$!
trap 'kill $SERVER 2>/dev/null; rm -rf "$TMP"' EXIT
for i in $(seq 50); do
	python3 -c "import socket; socket.create_connection(('127.0.0.1', $PORT))" 2> /dev/null && break
	sleep 0.1
done
mkdir -p "$TMP/home"
# (WebKit's sandbox for each page, bubblewrap, can't be made inside a
# container, as CI's are: the tests' pages are their own, so it's off)
web_env=(xvfb-run -a env HOME="$TMP/home" XDG_CONFIG_HOME="$TMP/home/.config" XDG_DATA_HOME="$TMP/home/.local/share"
	XDG_CACHE_HOME="$TMP/home/.cache" GSK_RENDERER=cairo GDK_DISABLE=gl GDK_DEBUG=gl-disable GTK_A11Y=none NO_AT_BRIDGE=1
	WEBKIT_DISABLE_SANDBOX_THIS_IS_DANGEROUS=1
	CABBY_GUI_SCRIPT="wait 20000; close")
pass=0; fail=0
for f in "$ROOT"/tests/web/*.cby; do
	name=$(basename "$f" .cby)
	sed "s|@SITE@|http://localhost:$PORT|g" "$f" > "$TMP/$name.cby"
	sed -n 's/^\/\/> \{0,1\}//p' "$f" > "$TMP/want"
	rm -rf "$TMP/home/Downloads"
	if [[ "$MODE" == compile ]]; then
		if ! "$CLI" -c "$TMP/$name.cby" -o "$TMP/$name" > "$TMP/err" 2>&1; then
			fail=$((fail+1)); echo "FAIL $name (compile)"; head -10 "$TMP/err" | sed 's/^/  | /'; continue
		fi
		timeout 60 "${web_env[@]}" "$TMP/$name" > "$TMP/got" 2> "$TMP/err.raw"
	else
		timeout 60 "${web_env[@]}" "$CLI" "$TMP/$name.cby" > "$TMP/got" 2> "$TMP/err.raw"
	fi
	# (notes GTK, WebKit and the virtual display print, not the program's:
	# xvfb-run puts them with what it prints)
	noise='libEGL|DRI3|session bus|a11y bus|dbus|Unrecognized value.*gl-disable|GDK_DEBUG=help|^\*\* \(|WARNING \*\*|^$'
	grep -vE "$noise" "$TMP/err.raw" > "$TMP/err"
	grep -vE "$noise" "$TMP/got" > "$TMP/got.clean"; mv "$TMP/got.clean" "$TMP/got"
	if cmp -s "$TMP/want" "$TMP/got" && [[ ! -s "$TMP/err" ]]; then
		pass=$((pass+1))
	else
		fail=$((fail+1)); echo "FAIL $name"
		diff "$TMP/want" "$TMP/got" | head -20 | sed 's/^/  /'
		head -5 "$TMP/err" | sed 's/^/  | /'
	fi
done
echo "web ($MODE): $pass passed, $fail failed"
[[ $fail -eq 0 ]]
