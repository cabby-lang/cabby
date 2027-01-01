#!/usr/bin/env bash
# cabby --missing and --get, with a stand-in package manager (Homebrew's,
# here: CABBY_PACKAGE_MANAGER), which logs what it's asked to install. A
# need Homebrew has no package for (libsmb2) is built from its source by
# Cabby's script (a stand-in one, in a stand-in source folder); a package
# the manager doesn't know is left out, not stopping the rest.
set -u
source "$(dirname "${BASH_SOURCE[0]}")/common.sh"
CLI=$(from_here "${1:-}" cabby)
TMP=$(mktemp -d)
trap 'rm -rf "$TMP"' EXIT
pass=0; fail=0
ok() { pass=$((pass+1)); }
bad() { fail=$((fail+1)); echo "FAIL packages: $1"; shift; for l in "$@"; do echo "$l" | sed 's/^/  | /'; done; }

# the stand-in Homebrew: knows every package but libsmb2 and nosuch-lib;
# install logs its packages
mkdir -p "$TMP/bin" "$TMP/source/tools" "$TMP/source/runtime"
cat > "$TMP/bin/brew" <<EOB
#!/bin/sh
case "\$1" in
info) case "\$2" in libsmb2|nosuch-lib) exit 1;; esac; exit 0;;
install) shift; echo "\$*" >> "$TMP/installed"; exit 0;;
esac
exit 0
EOB
chmod +x "$TMP/bin/brew"
# a stand-in Cabby source folder, with a stand-in build-libsmb2.sh
touch "$TMP/source/version.h" "$TMP/source/runtime/rt.c"
printf '#!/bin/sh\necho built >> "%s/built"\n' "$TMP" > "$TMP/source/tools/build-libsmb2.sh"
chmod +x "$TMP/source/tools/build-libsmb2.sh"
export PATH="$TMP/bin:$PATH" CABBY_PACKAGE_MANAGER=brew CABBY_SOURCE="$TMP/source" CABBY_LIBSMB2=

# whether libsmb2 is really here (then what's missing can't be tried: it
# isn't). Any one of the places: ls of them all fails if one isn't there.
have_libsmb2() {
	local f
	for f in /usr/lib*/libsmb2.so* /usr/lib/*/libsmb2.so* /usr/local/lib/libsmb2.so* /usr/local/lib/libsmb2*.dylib /opt/homebrew/lib/libsmb2*.dylib; do
		[[ -e "$f" ]] && return 0
	done
	return 1
}

# --missing: libsmb2 isn't Homebrew's, it's built from its source
if ! have_libsmb2; then
	got=$("$CLI" --missing 2>&1)
	if grep -q "^libsmb2 .*no: built from its source (Homebrew has no package for it)$" <<< "$got"; then ok
	else bad "--missing: libsmb2 built from its source, not Homebrew's" "$got"; fi

	# --get libsmb2: cmake installed (what the script builds with), then the script
	rm -f "$TMP/installed" "$TMP/built"
	got=$("$CLI" --get libsmb2 --yes 2>&1)
	if [[ "$(cat "$TMP/installed" 2>/dev/null)" == "cmake" && "$(cat "$TMP/built" 2>/dev/null)" == "built" ]] \
		&& grep -q "built from its source: $TMP/source/tools/build-libsmb2.sh" <<< "$got"; then ok
	else bad "--get libsmb2: cmake installed, then Cabby's script run" "$got" "installed: $(cat "$TMP/installed" 2>/dev/null)"; fi
else
	echo "(libsmb2 is installed here: its --missing and --get not tried)"
fi

# a package the manager doesn't know (cmake, here): said and left out, not
# stopping the rest (Homebrew installs none of a list with one it doesn't know)
if ! have_libsmb2; then
	printf '#!/bin/sh\ncase "$1" in info) case "$2" in libsmb2|cmake) exit 1;; esac; exit 0;; install) shift; echo "$*" >> "%s/installed";; esac\nexit 0\n' "$TMP" > "$TMP/bin/brew"
	rm -f "$TMP/installed" "$TMP/built"
	got=$("$CLI" --get libsmb2 --yes 2>&1)
	if grep -q "libsmb2: Homebrew doesn't know the package 'cmake' (left out)" <<< "$got" && [[ ! -f "$TMP/installed" ]] \
		&& [[ "$(cat "$TMP/built" 2>/dev/null)" == "built" ]]; then ok
	else bad "an unknown package left out, the rest done" "$got" "installed: $(cat "$TMP/installed" 2>/dev/null)"; fi
fi

echo "packages: $pass passed, $fail failed"
[[ $fail -eq 0 ]]
