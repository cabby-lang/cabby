#!/bin/bash
# Orca itself reading a canvas's parts: a window (panel.cby) whose focus
# moves from part to part every 1.5 s, read by the real Orca, on an
# Xvfb screen and a session bus of the test's own, without sound (what
# Orca would say is taken from its debug file). Each part must be said,
# and soon after it has the focus (it was a second and a half: 1.88.6).
#
# Not run by `make test` (it needs Orca, Xvfb and AT-SPI's bus launcher,
# and takes half a minute): run it by hand.
#
#   tests/orca/run.sh [cabby]
set -u
CABBY=${1:-cabby}
HERE=$(cd "$(dirname "$0")" && pwd)
for p in orca Xvfb dbus-run-session; do
	command -v $p >/dev/null || { echo "orca: skipped (no $p)"; exit 0; }
done
LAUNCHER=$(ls /usr/libexec/at-spi-bus-launcher /usr/lib/at-spi2-core/at-spi-bus-launcher /usr/lib/at-spi-bus-launcher 2>/dev/null | head -1)
[ -n "$LAUNCHER" ] || { echo "orca: skipped (no at-spi-bus-launcher)"; exit 0; }
WORK=$(mktemp -d)
trap 'rm -rf "$WORK"' EXIT
# Orca's settings: no sound, no braille (it waits for them, with neither here)
mkdir -p "$WORK/home/.local/share/orca"
cat > "$WORK/home/.local/share/orca/orca-customizations.py" <<'PY'
import orca.settings
orca.settings.enableBraille = False
orca.settings.enableBrailleMonitor = False
import orca.speechdispatcherfactory as f
for name in ("_speak", "speakCharacter", "speakKeyEvent", "stop", "reset"):
    setattr(f.SpeechServer, name, lambda *a, **k: None)
PY
# (ORCA_PYTHON: the Python Orca runs with, if not the one it names)
PY=${ORCA_PYTHON:-$(head -1 "$(command -v orca)" | sed 's/^#!//')}
cat > "$WORK/inside.sh" <<IN
#!/bin/bash
export HOME=$WORK/home
Xvfb :79 -screen 0 1024x768x24 >/dev/null 2>&1 &
X=\$!
export DISPLAY=:79
sleep 1
$LAUNCHER --launch-immediately >/dev/null 2>&1 &
sleep 1
for p in IsEnabled ScreenReaderEnabled; do
	dbus-send --session --type=method_call --dest=org.a11y.Bus /org/a11y/bus org.freedesktop.DBus.Properties.Set string:org.a11y.Status string:\$p variant:boolean:true
done
$PY \$(command -v orca) --debug-file=$WORK/orca.debug >/dev/null 2>&1 &
O=\$!
sleep 8
CABBY_ACCESSIBILITY=1 SDL_VIDEO_DRIVER=x11 timeout 30 $CABBY $HERE/panel.cby >$WORK/app.out 2>&1
sleep 1
kill -9 \$O \$X 2>/dev/null
pkill -9 -f "speech-dispatcher --spawn" 2>/dev/null
IN
chmod +x "$WORK/inside.sh"
timeout 90 dbus-run-session -- "$WORK/inside.sh" >/dev/null 2>&1
FAILED=0
for Part in "Wi-Fi toggle button" "Bluetooth toggle button" "Volume slider"; do
	if grep -q "SPEECH OUTPUT: '$Part" "$WORK/orca.debug" 2>/dev/null; then
		echo "ok   Orca said: $Part"
	else
		echo "FAIL Orca never said: $Part"
		FAILED=1
	fi
done
# how long after a part had the focus it was said
python3 - "$WORK/orca.debug" <<'PY' || FAILED=1
import re, sys
def t(l):
    m = re.match(r'(\d\d):(\d\d):(\d\d\.\d+) - ', l)
    return int(m[1]) * 3600 + int(m[2]) * 60 + float(m[3]) if m else None
At = None; Worst = 0.0
for l in open(sys.argv[1], errors="replace"):
    if "OBJECT EVENT: object:state-changed:focused" in l and "(1, 0, 0)" in l:
        At = t(l)
    elif "SPEECH OUTPUT" in l and At is not None:
        Worst = max(Worst, t(l) - At); At = None
print(f"ok   said at most {Worst:.2f} s after it had the focus" if Worst < 0.5 else f"FAIL said {Worst:.2f} s after it had the focus")
sys.exit(0 if Worst < 0.5 else 1)
PY
[ $FAILED = 0 ] && echo "all passed"
exit $FAILED
