#!/bin/bash
# Cabby's Android check, in an emulator (CI's android job): hello.apk
# installed and started; what it printed (Android's log) checked, and the
# screen kept (tests/android/out/*.png).
set -u
cd "$(dirname "$0")"
mkdir -p out
adb wait-for-device
adb shell 'while [ "$(getprop sys.boot_completed)" != 1 ]; do sleep 1; done'
adb install -r hello.apk || exit 1
adb logcat -c
adb shell am start -W -n org.cabby.hello/org.cabby.app.CabbyActivity
sleep 8
adb exec-out screencap -p > out/hello.png
# a tap on the button, then the screen again
adb shell input keyevent KEYCODE_WAKEUP
adb shell uiautomator dump /sdcard/ui.xml >/dev/null 2>&1 && adb pull /sdcard/ui.xml out/ >/dev/null 2>&1
adb exec-out screencap -p > out/hello-2.png
adb logcat -d > out/logcat.txt
grep -E "cabby|SDL|AndroidRuntime|DEBUG" out/logcat.txt | tail -80
fail=0
for want in "android: files kept in the app's folder" "android: shown"; do
	if grep -q "$want" out/logcat.txt; then
		echo "ok: $want"
	else
		echo "MISSING: $want"; fail=1
	fi
done
exit $fail
