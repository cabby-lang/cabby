#!/usr/bin/env bash
# The web library (`use web`): each program in tests/web runs, its pages
# served by a small web server on this computer (@SITE@ in it is that
# server's address), and must print what its //> lines say.
#
# Each runs twice where it can: in gtk windows (pages drawn by WebKitGTK,
# in a virtual display), and again with `use gui` for `use gtk` (pages
# drawn by WPE WebKit off screen, and shown by gui). A gui_*.cby is for gui
# windows alone, a gtk_*.cby for gtk windows alone. A //script: line is
# the gui script it runs with (to click, type and look); the rest wait for
# the program to close its window.
#
# Usage: run_web_tests.sh ./cabby [run|compile]
source "$(dirname "${BASH_SOURCE[0]}")/common.sh"
CLI=$(from_here "${1:-}" cabby)
MODE=${2:-run}
needs "$CLI"
LIBDIR=${CABBY_LIB:-$(dirname "$CLI")/lib}
flavours=()
if [[ -f "$LIBDIR/libcabbyweb.so" ]] && command -v xvfb-run > /dev/null; then
	flavours+=(gtk)
fi
if [[ -f "$LIBDIR/libcabbyguiweb.so" ]]; then
	flavours+=(gui)
fi
if [[ ${#flavours[@]} -eq 0 ]] || ! command -v python3 > /dev/null; then
	echo "web ($MODE): skipped (no WebKitGTK 6.0, nor WPE WebKit 2.52 or later)"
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
home_env=(HOME="$TMP/home" XDG_CONFIG_HOME="$TMP/home/.config" XDG_DATA_HOME="$TMP/home/.local/share"
	XDG_CACHE_HOME="$TMP/home/.cache" WEBKIT_DISABLE_SANDBOX_THIS_IS_DANGEROUS=1)
gtk_env=(xvfb-run -a env "${home_env[@]}" GSK_RENDERER=cairo GDK_DISABLE=gl GDK_DEBUG=gl-disable GTK_A11Y=none NO_AT_BRIDGE=1)
# (gui windows under a script are drawn off screen already; WPE's pages
# are drawn by the computer's processor, there being no graphics card)
gui_env=(env "${home_env[@]}" LIBGL_ALWAYS_SOFTWARE=1 WEBKIT_SKIA_ENABLE_CPU_RENDERING=1)
pass=0; fail=0
for flavour in "${flavours[@]}"; do
	for f in "$ROOT"/tests/web/*.cby; do
		name=$(basename "$f" .cby)
		[[ "$name" == gui_* && "$flavour" != gui ]] && continue
		[[ "$name" == gtk_* && "$flavour" != gtk ]] && continue
		# (on a Mac, gui's pages are the Mac's own WebKit, laid over the
		# window: what a test of WPE's own ways needs isn't there, as its
		# //not on a Mac: line says)
		if [[ "$flavour" == gui && "$(uname)" == Darwin ]] && grep -q '^//not on a Mac:' "$f"; then
			echo "skip $name on a Mac:$(sed -n 's|^//not on a Mac:||p' "$f")"
			continue
		fi
		if [[ "$flavour" == gui ]]; then
			sed "s|@SITE@|http://localhost:$PORT|g; s/^use gtk\$/use gui/; s/gtk\\./gui./g" "$f" > "$TMP/$name.cby"
			run_env=("${gui_env[@]}")
		else
			sed "s|@SITE@|http://localhost:$PORT|g" "$f" > "$TMP/$name.cby"
			run_env=("${gtk_env[@]}")
		fi
		script=$(sed -n 's/^\/\/script: //p' "$f")
		run_env+=(CABBY_GUI_SCRIPT="${script:-wait 20000; close}")
		sed -n 's/^\/\/> \{0,1\}//p' "$f" > "$TMP/want"
		rm -rf "$TMP/home/Downloads"
		if [[ "$MODE" == compile ]]; then
			if ! "$CLI" -c "$TMP/$name.cby" -o "$TMP/$name" > "$TMP/err" 2>&1; then
				fail=$((fail+1)); echo "FAIL $name, $flavour (compile)"; head -10 "$TMP/err" | sed 's/^/  | /'; continue
			fi
			timeout 60 "${run_env[@]}" "$TMP/$name" > "$TMP/got" 2> "$TMP/err.raw"
		else
			timeout 60 "${run_env[@]}" "$CLI" "$TMP/$name.cby" > "$TMP/got" 2> "$TMP/err.raw"
		fi
		# (notes GTK, WebKit, Mesa and the virtual display print, not the
		# program's: xvfb-run puts them with what it prints)
		noise='libEGL|DRI3|MESA|Mesa|session bus|a11y bus|dbus|Unrecognized value.*gl-disable|GDK_DEBUG=help|^\*\* \(|WARNING \*\*|finalized without ever returning|^$'
		grep -vE "$noise" "$TMP/err.raw" > "$TMP/err"
		grep -vE "$noise" "$TMP/got" > "$TMP/got.clean"; mv "$TMP/got.clean" "$TMP/got"
		if cmp -s "$TMP/want" "$TMP/got" && [[ ! -s "$TMP/err" ]]; then
			pass=$((pass+1))
		else
			fail=$((fail+1)); echo "FAIL $name, $flavour"
			diff "$TMP/want" "$TMP/got" | head -20 | sed 's/^/  /'
			head -5 "$TMP/err" | sed 's/^/  | /'
		fi
	done
done
echo "web ($MODE, ${flavours[*]}): $pass passed, $fail failed"
[[ $fail -eq 0 ]]
