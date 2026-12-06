#!/usr/bin/env bash
# The gui library's panels (bars, launchers: set_panel and the rest).
#
# tests/panels/*.cby print what their //> lines say. Most run offscreen,
# as gui's tests do, following their //script line (CABBY_GUI_SCRIPT);
# there a panel is a window without a frame. wayland_*.cby run on a real
# Wayland compositor, where a panel is a layer surface: Sway, started
# headless here (no screen needed), and skipped without it. A panel is
# drawn with OpenGL, Mesa's software one here (LIBGL_ALWAYS_SOFTWARE),
# which hands Sway its pictures in shared memory.
#
# Usage: run_panel_tests.sh ./cabby [run|compile]
source "$(dirname "${BASH_SOURCE[0]}")/common.sh"
CLI=$(from_here "${1:-}" cabby)
MODE=${2:-run}
needs "$CLI"
if [[ ! -f "$ROOT/lib/libcabbygui.so" && ! -f "$ROOT/lib/libcabbygui.dylib" ]]; then
	echo "panels ($MODE): skipped (no gui library)"
	exit 0
fi
DIR=$ROOT/tests/panels
cd "$ROOT"   # (the tests name their pictures from here: tests/panels/picture.png)
TMP=$(mktemp -d)
sway_pid=""
cleanup() {
	[[ -n "$sway_pid" ]] && kill "$sway_pid" 2> /dev/null
	rm -rf "$TMP"
}
trap cleanup EXIT

# Sway with no screen: one pretend screen 1280 by 720, drawn with pixman
start_sway() {
	command -v sway > /dev/null && command -v swaymsg > /dev/null || return 1
	mkdir -p "$TMP/run" && chmod 700 "$TMP/run"
	printf 'output HEADLESS-1 resolution 1280x720\n' > "$TMP/sway.conf"
	XDG_RUNTIME_DIR=$TMP/run WLR_BACKENDS=headless WLR_RENDERER=pixman WLR_LIBINPUT_NO_DEVICES=1 \
		sway -c "$TMP/sway.conf" > "$TMP/sway.log" 2>&1 &
	sway_pid=$!
	for _ in $(seq 100); do
		ls "$TMP/run"/wayland-* > /dev/null 2>&1 && ls "$TMP/run"/sway-ipc.* > /dev/null 2>&1 && break
		sleep 0.1
	done
	ls "$TMP/run"/sway-ipc.* > /dev/null 2>&1 || return 1
	WAYLAND=$(basename "$(ls "$TMP/run"/wayland-* | grep -v lock | head -1)")
	SWAYSOCK=$(ls "$TMP/run"/sway-ipc.* | head -1)
}

have_sway=""
if ls "$DIR"/wayland_*.cby > /dev/null 2>&1 && start_sway; then
	have_sway=1
fi

pass=0; fail=0; skipped=0
for f in "$DIR"/*.cby; do
	name=$(basename "$f" .cby)
	sed -n 's/^\/\/> \{0,1\}//p' "$f" > "$TMP/want"
	run=("$CLI" "$f")
	if [[ "$MODE" == compile ]]; then
		if ! "$CLI" -c "$f" -o "$TMP/$name" > "$TMP/err" 2>&1; then
			fail=$((fail+1)); echo "FAIL panels/$name (compile)"; head -10 "$TMP/err" | sed 's/^/  | /'; continue
		fi
		run=("$TMP/$name")
	fi
	if [[ "$name" == wayland_* ]]; then
		if [[ -z "$have_sway" ]]; then
			skipped=$((skipped+1))
			continue
		fi
		env -u DISPLAY -u CABBY_GUI_SCRIPT XDG_RUNTIME_DIR="$TMP/run" WAYLAND_DISPLAY="$WAYLAND" SWAYSOCK="$SWAYSOCK" \
			SDL_VIDEO_DRIVER=wayland LIBGL_ALWAYS_SOFTWARE=1 timeout 30 "${run[@]}" > "$TMP/got" 2> "$TMP/err"
	else
		script=$(sed -n 's/^\/\/script //p' "$f")
		CABBY_GUI_SCRIPT="$script" timeout 30 "${run[@]}" > "$TMP/got" 2> "$TMP/err"
	fi
	if diff -q "$TMP/want" "$TMP/got" > /dev/null; then
		pass=$((pass+1))
	else
		fail=$((fail+1))
		echo "FAIL panels/$name ($MODE)"
		diff "$TMP/want" "$TMP/got" | head -10 | sed 's/^/  | /'
		head -5 "$TMP/err" | sed 's/^/  ! /'
		[[ "$name" == wayland_* ]] && tail -5 "$TMP/sway.log" | sed 's/^/  sway: /'
	fi
done
note=""
[[ $skipped -gt 0 ]] && note=" ($skipped skipped: no sway to run them on)"
echo "panels ($MODE): $pass passed, $fail failed$note"
[[ $fail -eq 0 ]]
