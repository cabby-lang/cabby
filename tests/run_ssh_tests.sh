#!/usr/bin/env bash
# The ssh library against an SSH server started here (sshd, with a
# configuration and host key of its own, on a port of its own): a host not
# known isn't logged in to until it's trusted, its fingerprint as ssh-keygen
# gives it; a key's log in; commands; files copied, listed, renamed and
# removed; a host whose key has changed refused. A password's log in too,
# on CI (where a user can be made for it). Its ~/.ssh is a folder of its
# own (CABBY_SSH_DIR), so this computer's known_hosts isn't touched.
# Skipped without sshd (or not as root, as sshd wants), or without libssh.
#
# Usage: run_ssh_tests.sh ./cabby [run|compile]
source "$(dirname "${BASH_SOURCE[0]}")/common.sh"
CLI=$(from_here "${1:-}" cabby)
MODE=${2:-run}
needs "$CLI"
SSHD=$(command -v sshd || ls /usr/sbin/sshd 2>/dev/null || true)
if [[ -z "$SSHD" || $(id -u) != 0 ]] || ! command -v ssh-keygen > /dev/null; then
	echo "ssh ($MODE): skipped (no sshd or ssh-keygen, or not root)"
	exit 0
fi
TMP=$(mktemp -d)
cleanup() {
	[[ -f "$TMP/srv/sshd.pid" ]] && kill "$(cat "$TMP/srv/sshd.pid")" 2>/dev/null
	[[ -n "${PW_USER:-}" ]] && userdel -r "$PW_USER" > /dev/null 2>&1
	rm -rf "$TMP"
}
trap cleanup EXIT
cat > "$TMP/can.cby" <<'CBY'
use ssh
int main {
	println ssh.can_use
	return 0
}
CBY
if [[ $("$CLI" "$TMP/can.cby" 2>/dev/null) != true ]]; then
	echo "ssh ($MODE): skipped (no libssh)"
	exit 0
fi
pass=0 fail=0
ok() { pass=$((pass+1)); }
bad() { fail=$((fail+1)); echo "FAIL ssh ($MODE): $1"; shift; for l in "$@"; do echo "  | $l"; done; }

mkdir -p "$TMP"/{dot,srv,area,work} /run/sshd
chmod 700 "$TMP/dot"
ssh-keygen -q -t ed25519 -N '' -f "$TMP/srv/host_key"
ssh-keygen -q -t ed25519 -N '' -f "$TMP/dot/id_ed25519"
cp "$TMP/dot/id_ed25519.pub" "$TMP/srv/authorized_keys"
chmod 644 "$TMP/srv/authorized_keys"
PORT=$((20000 + RANDOM % 20000))
cat > "$TMP/srv/sshd_config" <<CONF
Port $PORT
ListenAddress 127.0.0.1
HostKey $TMP/srv/host_key
AuthorizedKeysFile $TMP/srv/authorized_keys
PidFile $TMP/srv/sshd.pid
PermitRootLogin yes
StrictModes no
PasswordAuthentication yes
KbdInteractiveAuthentication no
UsePAM no
Subsystem sftp internal-sftp
CONF
start() {
	"$SSHD" -f "$TMP/srv/sshd_config" -E "$TMP/srv/log"
	for _ in $(seq 1 50); do
		[[ -f "$TMP/srv/sshd.pid" ]] && break
		sleep 0.1
	done
}
start
if [[ ! -f "$TMP/srv/sshd.pid" ]]; then
	echo "ssh ($MODE): skipped (sshd didn't start: $(tail -2 "$TMP/srv/log" 2>/dev/null))"
	exit 0
fi

# run NAME: tests/ssh/NAME.cby, interpreted or compiled, in the work folder
run() {
	local src="$ROOT/tests/ssh/$1.cby"
	if [[ "$MODE" == compile ]]; then
		"$CLI" -c "$src" -o "$TMP/$1" > /dev/null 2>&1 || { echo "(it didn't compile)"; return; }
		(cd "$TMP/work" && env -u SSH_AUTH_SOCK CABBY_SSH_DIR="$TMP/dot" SSH_PORT="$PORT" SSH_USER=root SSH_AREA="$TMP/area" \
			SSH_PW_USER="${PW_USER:-}" SSH_PW="${PW:-}" "$TMP/$1" 2>&1)
	else
		(cd "$TMP/work" && env -u SSH_AUTH_SOCK CABBY_SSH_DIR="$TMP/dot" SSH_PORT="$PORT" SSH_USER=root SSH_AREA="$TMP/area" \
			SSH_PW_USER="${PW_USER:-}" SSH_PW="${PW:-}" "$CLI" "$src" 2>&1)
	fi
}

echo "some words" > "$TMP/work/here.txt"
echo "old" > "$TMP/work/old.txt"
touch -d "2001-02-03 04:05:06 UTC" "$TMP/work/old.txt"
OLD=$(date -d "2001-02-03 04:05:06 UTC" +%s)
FP=$(ssh-keygen -lf "$TMP/srv/host_key.pub" | awk '{print $2}')
got=$(run ssh)
want="new: true false
key: $FP ssh-ed25519
before trusting: false
trusted: true true
logged in: true true
run: out err 3
given: 5
folder: true true
up: true 11
kept: true $OLD
entry: old.txt false 4
entry: there.txt false 11
down: true some words
pieces: 4 7 some words
missing: false couldn't copy '$TMP/area/up/nothing.txt': there's no such file or folder
renamed: true true false
removed: true true true false
known now: false true true"
if [[ "$got" == "$want" ]]; then ok; else bad "a host trusted, logged in to, its commands and files" "want: $want" "got:  $got"; fi
grep -q "127.0.0.1\]:$PORT ssh-ed25519" "$TMP/dot/known_hosts" 2>/dev/null && ok || bad "its key kept in its known_hosts" "$(cat "$TMP/dot/known_hosts" 2>/dev/null)"

# a password, where a user can be made for it (CI's)
if [[ -n "${GITHUB_ACTIONS:-}" ]] && command -v useradd > /dev/null && command -v chpasswd > /dev/null; then
	PW_USER=cabbysshtest PW='Pass#word1'
	useradd -m "$PW_USER" > /dev/null 2>&1 && echo "$PW_USER:$PW" | chpasswd
	got=$(run password)
	want=$'wrong: false that name or password wasn\'t taken\nright: true cabbysshtest'
	if [[ "$got" == "$want" ]]; then ok; else bad "a password's log in" "want: $want" "got:  $got"; fi
fi

# scp (tutorials/160-scp.cby), compiled: a file up; a folder up, its
# times kept, and down again; a host not known yet, with nobody to ask,
# refused; a file that isn't there said
if [[ "$MODE" == run ]]; then
	"$CLI" -c "$ROOT/tutorials/160-scp.cby" -o "$TMP/scp" > /dev/null 2>&1 || bad "scp compiled"
	scp_here() { (cd "$TMP/work" && env -u SSH_AUTH_SOCK CABBY_SSH_DIR="${DOT:-$TMP/dot}" "$TMP/scp" "$@" < /dev/null 2>&1); }
	got=$(scp_here -P "$PORT" here.txt "root@127.0.0.1:$TMP/area/s1.txt"); rc=$?
	if [[ $rc -eq 0 && "$(cat "$TMP/area/s1.txt" 2>/dev/null)" == "some words" ]]; then ok; else bad "scp: a file up" "exit $rc: $got"; fi
	mkdir -p "$TMP/work/tree/sub"
	echo a > "$TMP/work/tree/a.txt"
	echo b > "$TMP/work/tree/sub/b.txt"
	touch -d "2001-02-03 04:05:06 UTC" "$TMP/work/tree/sub/b.txt"
	got=$(scp_here -rp -P "$PORT" tree "root@127.0.0.1:$TMP/area/"); rc=$?
	if [[ $rc -eq 0 && "$(cat "$TMP/area/tree/sub/b.txt" 2>/dev/null)" == b && "$(stat -c %Y "$TMP/area/tree/sub/b.txt")" == "$OLD" ]]; then ok
	else bad "scp -rp: a folder up, its times kept" "exit $rc: $got" "$(ls -lR "$TMP/area" 2>&1 | head)"; fi
	got=$(scp_here -r -P "$PORT" "root@127.0.0.1:$TMP/area/tree" back); rc=$?
	if [[ $rc -eq 0 ]] && diff -r "$TMP/work/tree" "$TMP/work/back" > /dev/null; then ok; else bad "scp -r: a folder down again" "exit $rc: $got"; fi
	mkdir -p "$TMP/dot2" && cp "$TMP/dot/id_ed25519"* "$TMP/dot2/" && chmod 700 "$TMP/dot2"
	got=$(DOT="$TMP/dot2" scp_here -P "$PORT" here.txt "root@127.0.0.1:$TMP/area/s2.txt"); rc=$?
	if [[ $rc -eq 1 && "$got" == *"Host key verification failed"* && ! -f "$TMP/area/s2.txt" ]]; then ok
	else bad "scp: a host not known, nobody to ask: refused" "exit $rc: $got"; fi
	got=$(scp_here -P "$PORT" "root@127.0.0.1:$TMP/area/nothing.txt" .); rc=$?
	if [[ $rc -eq 1 && "$got" == *"nothing.txt: No such file or directory"* ]]; then ok; else bad "scp: a file there that isn't" "exit $rc: $got"; fi
fi

# the server's key changed (reinstalled, or someone in between): refused
kill "$(cat "$TMP/srv/sshd.pid")"
rm -f "$TMP/srv/sshd.pid" "$TMP/srv/host_key" "$TMP/srv/host_key.pub"
sleep 0.3
ssh-keygen -q -t ed25519 -N '' -f "$TMP/srv/host_key"
start
got=$(run changed)
if [[ "$got" == "changed: false false"*"isn't the one trusted before"*"Someone may be in between: not connected"*"ssh-keygen -R '[127.0.0.1]:$PORT'"* ]]; then ok
else bad "a host whose key changed: refused" "$got"; fi

echo "ssh ($MODE): $pass passed, $fail failed"
[[ $fail -eq 0 ]]
