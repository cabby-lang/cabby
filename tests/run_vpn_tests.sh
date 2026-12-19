#!/usr/bin/env bash
# The vpn library: tests/vpn/vpn.cby against a stand-in for NetworkManager's
# nmcli (tests/vpn/nmcli, first on the PATH), which keeps its connections
# in a file; it must print its //> lines.
#
# Usage: run_vpn_tests.sh ./cabby [run|compile]
source "$(dirname "${BASH_SOURCE[0]}")/common.sh"
CLI=$(from_here "${1:-}" cabby)
MODE=${2:-run}
needs "$CLI"
DIR=$ROOT/tests/vpn
TMP=$(mktemp -d)
trap 'rm -rf "$TMP"' EXIT
printf 'Home|1111-home|wireguard|no|\nOffice: Sydney|2222-office|vpn|no|org.freedesktop.NetworkManager.openvpn|needs-password\n' > "$TMP/state"
prog=("$CLI" "$DIR/vpn.cby")
if [[ "$MODE" == compile ]]; then
	if ! "$CLI" -c "$DIR/vpn.cby" -o "$TMP/vpn" > "$TMP/err" 2>&1; then
		echo "FAIL vpn (compile)"; head -10 "$TMP/err" | sed 's/^/  | /'; exit 1
	fi
	prog=("$TMP/vpn")
fi
sed -n 's/^\/\/> \{0,1\}//p' "$DIR/vpn.cby" > "$TMP/want"
(cd "$TMP" && PATH="$DIR:$PATH" NMCLI_STATE="$TMP/state" timeout 60 "${prog[@]}") > "$TMP/got" 2> "$TMP/err"
if cmp -s "$TMP/want" "$TMP/got" && [[ ! -s "$TMP/err" ]]; then
	echo "vpn ($MODE): 1 passed, 0 failed"
else
	echo "FAIL vpn ($MODE)"
	diff "$TMP/want" "$TMP/got" | head -20 | sed 's/^/  /'
	head -5 "$TMP/err" | sed 's/^/  | /'
	echo "vpn ($MODE): 0 passed, 1 failed"
	exit 1
fi
