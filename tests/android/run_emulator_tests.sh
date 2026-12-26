#!/bin/bash
# Cabby's Android check, in an emulator (CI's android job): hello.apk
# installed and started; what it printed (Android's log) checked, and the
# screen kept (tests/android/out/*.png). Then pages.apk: web pages in a gui
# window (Android's WebView), and the camera; then alarm.apk: an alarm
# set, rung with the app put away.
set -u
cd "$(dirname "$0")"
mkdir -p out
adb wait-for-device
adb shell 'while [ "$(getprop sys.boot_completed)" != 1 ]; do sleep 1; done'
adb install -r hello.apk || exit 1
# (the system finishes with a new app's install for some seconds after,
# and an app started meanwhile can be ended with no word)
sleep 15
# (notifications allowed, as a person would when Android asks)
adb shell pm grant org.cabby.hello android.permission.POST_NOTIFICATIONS 2>/dev/null || true
# (started, and shown within a minute; started again once if it wasn't:
# a freshly booted emulator sometimes ends an activity as it starts)
for try in 1 2; do
	adb logcat -c
	adb shell am start -W -n org.cabby.hello/org.cabby.app.CabbyActivity
	for i in $(seq 60); do
		adb logcat -d -s cabby | grep -q "android: shown" && break 2
		sleep 1
	done
	echo "(not shown: started again)"
	adb logcat -d | grep -E "org.cabby.hello|SDL" | tail -20
	adb shell am force-stop org.cabby.hello
	sleep 2
done
sleep 2
adb exec-out screencap -p > out/hello.png
# a tap on the button, then the screen again
adb shell input keyevent KEYCODE_WAKEUP
# (a system dialog over it, "... isn't responding", as a busy emulator
# shows, closed: it would take the taps)
adb shell am broadcast -a android.intent.action.CLOSE_SYSTEM_DIALOGS >/dev/null 2>&1
adb shell dumpsys window 2>/dev/null | grep -E "mCurrentFocus|mFocusedApp" | head -2
echo "--- as it opens"
python3 look.py out/hello.png || true
# typed into the text box (a tap on it first, where look.py's picture
# shows it), then the button tapped: what it printed, checked below
if [ -n "${TAP_BOX:-}" ]; then
	adb shell input tap $TAP_BOX; sleep 7
	echo "--- the text box touched: the keyboard"
	adb exec-out screencap -p > out/typing.png
	python3 look.py out/typing.png || true
	adb shell input text Ada; sleep 1
	adb shell input tap $TAP_BUTTON; sleep 3
fi
# (the download, half a minute at most)
for i in $(seq 30); do
	adb logcat -d -s cabby | grep -q "android: downloaded" && break
	sleep 1
done
if [ -n "${TAP_BOX:-}" ]; then
	echo "--- the button touched"
	adb exec-out screencap -p > out/hello-2.png
	python3 look.py out/hello-2.png || true
fi
adb logcat -d > out/logcat.txt
grep -E "cabby|SDL|AndroidRuntime|DEBUG" out/logcat.txt | grep -v glBind | tail -80
# (the notification, as Android has it)
adb shell dumpsys notification --noredact 2>/dev/null | grep -E "Hello from Cabby|android.title" | head -5 > out/notification.txt
cat out/notification.txt
fail=0
WANT=("android: files kept in the app's folder" "android: database kept in a database" "android: process said from a process on Linux and ended with 0" "android: shown" "android: downloaded true" "android: kept sesame" "android: notified true")
[ -n "${TAP_BOX:-}" ] && WANT+=("android: clicked 1 Ada")
grep -q "Hello from Cabby" out/notification.txt && echo "ok: Android shows the notification" || { echo "MISSING: the notification, in Android's list"; fail=1; }
for want in "${WANT[@]}"; do
	if grep -q "$want" out/logcat.txt; then
		echo "ok: $want"
	else
		echo "MISSING: $want"; fail=1
	fi
done

# ---- hello opened with a file (as "Open with" does: --app-opens): the
# file's path its first argument
adb shell am force-stop org.cabby.hello
sleep 2
adb logcat -c
adb shell am start -W -a android.intent.action.VIEW -t application/pdf -d file:///sdcard/Download/given.pdf \
	-n org.cabby.hello/org.cabby.app.CabbyActivity
for i in $(seq 20); do
	adb logcat -d -s cabby | grep -q "android: given" && break
	sleep 1
done
if adb logcat -d -s cabby | grep -q "android: given /sdcard/Download/given.pdf"; then
	echo "ok: opened with a file, its path the first argument"
else
	echo "MISSING: android: given /sdcard/Download/given.pdf"; fail=1
fi

# ---- hello shared a file, and two (Android's Share: --app-shared): each
# an argument
adb shell am force-stop org.cabby.hello
sleep 2
adb logcat -c
adb shell am start -W -a android.intent.action.SEND -t application/pdf --eu android.intent.extra.STREAM file:///sdcard/Download/given.pdf \
	-n org.cabby.hello/org.cabby.app.CabbyActivity
for i in $(seq 20); do
	adb logcat -d -s cabby | grep -q "android: given" && break
	sleep 1
done
if adb logcat -d -s cabby | grep -q "android: given /sdcard/Download/given.pdf"; then
	echo "ok: shared a file, its path the first argument"
else
	echo "MISSING: android: given /sdcard/Download/given.pdf (shared)"; fail=1
fi
adb shell am force-stop org.cabby.hello
sleep 2
adb logcat -c
adb shell am start -W -a android.intent.action.SEND_MULTIPLE -t application/pdf \
	--eual android.intent.extra.STREAM file:///sdcard/Download/given.pdf,file:///sdcard/Download/given.pdf \
	-n org.cabby.hello/org.cabby.app.CabbyActivity
for i in $(seq 20); do
	adb logcat -d -s cabby | grep -q "android: given 2 files" && break
	sleep 1
done
if adb logcat -d -s cabby | grep -q "android: given 2 files"; then
	echo "ok: shared two files, each an argument"
else
	echo "MISSING: android: given 2 files (shared together)"; fail=1
fi

# ---- pages.apk: a page of its own, a site, then the camera
if [ -f pages.apk ]; then
	adb install -r pages.apk || exit 1
	sleep 10
	adb shell pm grant org.cabby.pages android.permission.CAMERA 2>/dev/null || true
	adb logcat -c
	adb shell am start -W -n org.cabby.pages/org.cabby.app.CabbyActivity
	for i in $(seq 90); do
		adb logcat -d -s cabby | grep -qE "android: (camera picture|camera opened|cameras 0)" && break
		[ $i = 20 ] && { adb exec-out screencap -p > out/pages.png; echo "--- the site"; python3 look.py out/pages.png || true; }
		sleep 1
	done
	# a web address opened with it while it runs: heard (desktop.next_opened)
	adb shell am start -a android.intent.action.VIEW -d "https://example.org/opened" -n org.cabby.pages/org.cabby.app.CabbyActivity
	sleep 4
	adb exec-out screencap -p > out/pages-2.png
	echo "--- at the end"
	python3 look.py out/pages-2.png || true
	# (the words on the screen, as Android's accessibility sees them: the
	# page's, and any dialog's)
	adb shell uiautomator dump /sdcard/ui.xml >/dev/null 2>&1 && adb shell cat /sdcard/ui.xml 2>/dev/null \
		| grep -oE '(text|content-desc|package)="[^"]+"' | sort | uniq -c | sort -rn | head -30
	adb logcat -d > out/pages-logcat.txt
	grep -E "cabby|chromium|AndroidRuntime|DEBUG|Camera" out/pages-logcat.txt | grep -v glBind | tail -60
	for want in "android: page said hello from the page" "android: page loaded 2 https://example.com/" \
		    "android: page title Example Domain" "android: page can go back true" "android: page secure true" \
		    "android: page said script ran: Example Domain" "android: camera picture [1-9][0-9]* x [1-9]" \
		    "android: pdf pages 1 size 200.0 x 100.0" "android: pdf drawn 400 x 200" "android: pinned true" \
		    "android: opened https://example.org/opened"; do
		if grep -qE "$want" out/pages-logcat.txt; then
			echo "ok: $want"
		else
			echo "MISSING: $want"; fail=1
		fi
	done
fi
# ---- alarm.apk: an alarm set (Android's alarm clock), the app put away;
# it rings (a notification, the alarm tone), and the app hears which
if [ -f alarm.apk ]; then
	adb install -r alarm.apk || exit 1
	sleep 10
	# (it rings as a notification: allowed, as a person would when Android asks)
	adb shell pm grant org.cabby.alarm android.permission.POST_NOTIFICATIONS 2>/dev/null || true
	adb logcat -c
	adb shell am start -W -n org.cabby.alarm/org.cabby.app.CabbyActivity
	for i in $(seq 30); do
		adb logcat -d -s cabby | grep -q "android: alarm set" && break
		sleep 1
	done
	adb shell input keyevent KEYCODE_HOME
	echo "--- the next alarm, as Android has it"
	adb shell dumpsys alarm 2>/dev/null | grep -iE "org.cabby.alarm|next alarm clock" | head -6
	# (at its time: rung as a notification, the alarm tone again and again;
	# its full-screen intent opens the app at once only on a locked phone,
	# so here the card's tapped, as a person would)
	for i in $(seq 60); do
		adb logcat -d -s cabby | grep -q "alarm going off: check-1" && break
		sleep 1
	done
	sleep 2
	adb shell dumpsys notification --noredact 2>/dev/null | grep -E "Cabby's alarm check|cabby-alarms" | head -4 > out/alarm-notification.txt
	cat out/alarm-notification.txt
	adb exec-out screencap -p > out/alarm-ringing.png
	echo "--- ringing"
	python3 look.py out/alarm-ringing.png || true
	adb shell am start -W -n org.cabby.alarm/org.cabby.app.CabbyActivity
	for i in $(seq 20); do
		adb logcat -d -s cabby | grep -q "android: alarm rang" && break
		sleep 1
	done
	sleep 2
	adb exec-out screencap -p > out/alarm.png
	echo "--- rung"
	python3 look.py out/alarm.png || true
	adb logcat -d > out/alarm-logcat.txt
	grep -E " cabby |org\.cabby\.alarm|AndroidRuntime" out/alarm-logcat.txt | grep -v glBind | tail -30
	grep -q "Cabby's alarm check" out/alarm-notification.txt && echo "ok: the alarm rung, as a notification" || { echo "MISSING: the alarm's notification"; fail=1; }
	for want in "android: alarm set true" "android: alarms check-1" "android: alarms ring true" "alarm going off: check-1" "android: alarm rang check-1" "android: alarms after 0"; do
		if grep -q "$want" out/alarm-logcat.txt; then
			echo "ok: $want"
		else
			echo "MISSING: $want"; fail=1
		fi
	done
fi
exit $fail
