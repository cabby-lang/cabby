#!/usr/bin/env bash
# The shares library on a share of Samba's own, started here (smbd, with a
# configuration of its own, on a port of its own, as a guest): its folders
# listed, files copied down and up (a big one in pieces), made, renamed
# and removed; a server's shares. Skipped without smbd (or not as root,
# as smbd wants), or without libsmb2 (CABBY_LIBSMB2 can name one).
#
# Usage: run_shares_tests.sh ./cabby [run|compile]
source "$(dirname "${BASH_SOURCE[0]}")/common.sh"
CLI=$(from_here "${1:-}" cabby)
MODE=${2:-run}
needs "$CLI"
SMBD=$(command -v smbd || ls /usr/sbin/smbd 2>/dev/null || true)
if [[ -z "$SMBD" || $(id -u) != 0 ]]; then
	echo "shares ($MODE): skipped (no smbd, or not root)"
	exit 0
fi
TMP=$(mktemp -d)
cat > "$TMP/can.cby" <<'CBY'
use shares
int main {
	println shares.can_use
	return 0
}
CBY
if [[ $("$CLI" "$TMP/can.cby" 2>/dev/null) != true ]]; then
	echo "shares ($MODE): skipped (no libsmb2)"
	rm -rf "$TMP"
	exit 0
fi
PORT=$((20000 + RANDOM % 20000))
mkdir -p "$TMP"/{music/Albums,private,lock,state,cache,run,log}
echo "hello from the nas" > "$TMP/music/hello.txt"
head -c 3000000 /dev/urandom > "$TMP/music/Albums/big.bin"
cat > "$TMP/smb.conf" <<CONF
[global]
  smb ports = $PORT
  bind interfaces only = yes
  interfaces = lo
  pid directory = $TMP/run
  lock directory = $TMP/lock
  state directory = $TMP/state
  cache directory = $TMP/cache
  private dir = $TMP/private
  ncalrpc dir = $TMP/run/ncalrpc
  passdb backend = tdbsam:$TMP/private/passdb.tdb
  log file = $TMP/log/smbd.log
  map to guest = Bad User
  server min protocol = SMB2
  disable spoolss = yes
  load printers = no
[Music]
  path = $TMP/music
  read only = no
  guest ok = yes
  force user = root
[Photos]
  path = $TMP/music
  read only = no
  guest ok = yes
  force user = root
CONF
"$SMBD" -D -s "$TMP/smb.conf"
trap 'kill $(cat "$TMP"/run/smbd*.pid 2>/dev/null) 2>/dev/null; rm -rf "$TMP"' EXIT
for i in $(seq 50); do
	python3 -c "import socket; socket.create_connection(('127.0.0.1', $PORT))" 2>/dev/null && break
	sleep 0.1
done
prog=("$CLI" "$ROOT/tests/shares/shares.cby")
if [[ "$MODE" == compile ]]; then
	"$CLI" -c "$ROOT/tests/shares/shares.cby" -o "$TMP/shares" > "$TMP/err" 2>&1 || {
		echo "FAIL shares (compile)"; head -10 "$TMP/err" | sed 's/^/  | /'; echo "shares ($MODE): 0 passed, 1 failed"; exit 1; }
	prog=("$TMP/shares")
fi
mkdir -p "$TMP/here"
# (SHARES_CUT: the newest smbd of this one's ended, the one serving the
# test's connection: as a server, or a phone, ends a connection left idle)
cat > "$TMP/cut" <<CUT
#!/bin/sh
kill \$(pgrep -n -P \$(cat "$TMP"/run/smbd*.pid | head -1)) 2>/dev/null
sleep 0.5
CUT
chmod +x "$TMP/cut"
SHARES_CUT="$TMP/cut" SHARES_PORT=$PORT SHARES_HERE="$TMP/here" timeout 60 "${prog[@]}" > "$TMP/out" 2> "$TMP/err"
pass=0; fail=0
check() {
	if grep -qxF -- "$1" "$TMP/out"; then
		pass=$((pass+1))
	else
		fail=$((fail+1)); echo "FAIL shares ($MODE): $2"; sed 's/^/  | /' "$TMP/out" | head -16; head -3 "$TMP/err" | sed 's/^/  ! /'
	fi
}
check "ok: true " "connected, as a guest"
check "Albums true 0 true" "its top: the folder first"
check "hello.txt false 19 true" "then the file, its size and time"
check "download: true hello from the nas" "a file copied down"
check "pieces: 3000000 3000000" "a big one, a megabyte at a time"
cmp -s "$TMP/here/big.bin" "$TMP/music/Albums/big.bin" && pass=$((pass+1)) || { fail=$((fail+1)); echo "FAIL shares ($MODE): the big one, the same"; }
check "folder: true true" "a folder made"
check "upload: true 19" "a file copied up"
check "rename: true true false" "renamed"
check "remove: true true false" "removed, and the folder"
check "missing: 0 true" "a folder that isn't there: nothing, and why"
check "again: true " "its connection ended by the server: connected again, its folder listed"
check "on server: [Music, Photos]" "the server's shares"
check "bad: false true" "a share that isn't there: not connected, and why"
# a server's name found on the network (NetBIOS: a pretend name server
# answering, if port 137 can be had here)
if python3 -c "import socket; s=socket.socket(socket.AF_INET, socket.SOCK_DGRAM); s.bind(('0.0.0.0', 137))" 2>/dev/null; then
	python3 "$ROOT/tests/shares/netbios.py" &
	NB=$!
	sleep 0.5
	"$CLI" "$ROOT/tests/shares/names.cby" > "$TMP/names" 2>&1
	kill $NB 2>/dev/null
	for want in "found: 127.0.0.9" "known: localhost" "none: []"; do
		grep -qF "$want" "$TMP/names" && pass=$((pass+1)) || { fail=$((fail+1)); echo "FAIL shares ($MODE): $want"; cat "$TMP/names"; }
	done
else
	echo "(names on the network: skipped, port 137 can't be had here)"
fi
echo "shares ($MODE): $pass passed, $fail failed"
[[ $fail -eq 0 ]]
