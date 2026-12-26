#!/usr/bin/env bash
# The secrets library: tests/secrets/secrets.cby checks what it's built on
# against standard examples (PBKDF2's RFC 7914, AES-GCM's NIST cases,
# HMAC's RFC 4231), then each of its functions; it must print its //>
# lines, then panic as its // panic: line says. keys.cby is public keys
# (RFC 8032's examples), argon2.cby Argon2id passwords, keylock.cby
# locking with a key, and keyring.cby the desktop's keyring (a Mac's own
# Keychain: its login keychain, the test's secret removed after).
#
# Usage: run_secrets_tests.sh ./cabby [run|compile]
source "$(dirname "${BASH_SOURCE[0]}")/common.sh"
CLI=$(from_here "${1:-}" cabby)
MODE=${2:-run}
needs "$CLI"
DIR=$ROOT/tests/secrets
TMP=$(mktemp -d)
trap 'rm -rf "$TMP"' EXIT
pass=0; fail=0
# (Argon2 is OpenSSL 3.2's and later: CABBY_LIBCRYPTO can name a newer one)
printf 'use secrets\nint main {\n\tprintln secrets.can_use_argon2\n\treturn 0\n}\n' > "$TMP/probe.cby"
argon2=$("$CLI" "$TMP/probe.cby" 2>/dev/null)
for f in "$DIR"/*.cby; do
	name=$(basename "$f" .cby)
	if [[ $name == argon2 && $argon2 != true ]]; then
		echo "(secrets/argon2 skipped: this OpenSSL is older than 3.2)"
		continue
	fi
	if [[ $name == keyring && $(uname) != Darwin ]] && ! { command -v gnome-keyring-daemon && command -v dbus-run-session; } > /dev/null; then
		echo "(secrets/keyring skipped: no gnome-keyring-daemon to test with)"
		continue
	fi
	prog=("$CLI" "$f")
	if [[ "$MODE" == compile ]]; then
		if ! "$CLI" -c "$f" -o "$TMP/$name" > "$TMP/err" 2>&1; then
			fail=$((fail+1)); echo "FAIL secrets/$name (compile)"; head -10 "$TMP/err" | sed 's/^/  | /'; continue
		fi
		prog=("$TMP/$name")
	fi
	sed -n 's/^\/\/> \{0,1\}//p' "$f" > "$TMP/want"
	want_panic=$(sed -n 's/^\/\/ panic: //p' "$f" | head -1)
	if [[ $name == keyring && $(uname) != Darwin ]]; then
		# (a keyring of its own, unlocked, in a D-Bus session of its own)
		(cd "$TMP" && HOME="$TMP" timeout 120 dbus-run-session -- sh -c \
			'echo -n test | gnome-keyring-daemon --unlock --components=secrets > /dev/null; exec "$@"' sh "${prog[@]}") \
			> "$TMP/got" 2> "$TMP/err.raw"
		rc=$?
		grep -v 'dbus-daemon' "$TMP/err.raw" > "$TMP/err"
		# (a keyring daemon the bus started itself, when the program asked
		# before the first was ready, says where it is on the output it
		# inherited: not the program's)
		grep -v '^GNOME_KEYRING_CONTROL=\|^SSH_AUTH_SOCK=' "$TMP/got" > "$TMP/got.own" || true
		mv "$TMP/got.own" "$TMP/got"
	else
		(cd "$TMP" && timeout 120 "${prog[@]}") > "$TMP/got" 2> "$TMP/err"
		rc=$?
	fi
	ok=1
	cmp -s "$TMP/want" "$TMP/got" || ok=0
	if [[ -n "$want_panic" ]]; then
		[[ $rc -eq 101 ]] && grep -qF -- "$want_panic" "$TMP/err" || ok=0
	elif [[ $rc -ne 0 ]]; then
		ok=0
	fi
	if [[ $ok -eq 1 ]]; then
		pass=$((pass+1))
	else
		fail=$((fail+1)); echo "FAIL secrets/$name ($MODE, exit $rc)"
		diff "$TMP/want" "$TMP/got" | head -20 | sed 's/^/  | /'
		head -5 "$TMP/err" | sed 's/^/  ! /'
	fi
done
# (a Mac with HOME somewhere with no keychain, as a program's tests have
# it: no keyring, said at once, not a dialog waited on)
if [[ $(uname) == Darwin ]]; then
	printf 'use secrets\nint main {\n\tprintln secrets.can_use_keyring, secrets.from_keyring("cabby-test", "x") == ""\n\treturn 0\n}\n' > "$TMP/nokeychain.cby"
	mkdir -p "$TMP/empty-home"
	got=$(HOME="$TMP/empty-home" timeout 30 "$CLI" "$TMP/nokeychain.cby" 2>&1)
	if [[ "$got" == "false true" ]]; then
		pass=$((pass+1))
	else
		fail=$((fail+1)); echo "FAIL secrets/no keychain (HOME with none: no keyring, at once): $got"
	fi
fi
echo "secrets ($MODE): $pass passed, $fail failed"
[[ $fail -eq 0 ]]
