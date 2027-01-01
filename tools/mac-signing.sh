#!/bin/sh
# mac-signing.sh -- Cabby's own code-signing identity on a Mac, made once in
# your login keychain: "Cabby Code Signing", a certificate of your own (not
# Apple's), with its key, that only codesign may use.
#
# Why: the keychain knows a program by its signature. A program Cabby
# builds was signed ad hoc, a signature new with each build, so after each
# update (every program built again) Cabweb's and CabLife's kept sync keys
# were asked for again, or refused, and their sync was lost. Signed by one
# identity, a program's the same program to the keychain build after build.
# cabby -c and cabby-mac-app use it whenever the keychain has it.
#
# Run it once (cabby-mac-setup.sh does). macOS asks for your password, to
# trust it for signing code. After the programs are built again with it,
# each asks once more for its kept secret ("Always Allow"), and then never.
#
#   tools/mac-signing.sh
set -eu
NAME="Cabby Code Signing"
if [ "$(uname -s)" != Darwin ]; then
	echo "mac-signing.sh: only on a Mac"
	exit 0
fi
if security find-certificate -c "$NAME" >/dev/null 2>&1; then
	echo "$NAME: already in your keychain"
	exit 0
fi
KEYCHAIN=$HOME/Library/Keychains/login.keychain-db
T=$(mktemp -d)
trap 'rm -rf "$T"' EXIT
cat >"$T/cert.cnf" <<CNF
[req]
distinguished_name = dn
x509_extensions = ext
prompt = no
[dn]
CN = $NAME
[ext]
basicConstraints = critical, CA:false
keyUsage = critical, digitalSignature
extendedKeyUsage = critical, codeSigning
CNF
# (the Mac's own openssl, LibreSSL: its .p12 is one the keychain reads, as
# OpenSSL 3's isn't without -legacy)
/usr/bin/openssl req -x509 -newkey rsa:2048 -nodes -days 3650 -config "$T/cert.cnf" \
	-keyout "$T/key.pem" -out "$T/cert.pem" 2>/dev/null
/usr/bin/openssl pkcs12 -export -inkey "$T/key.pem" -in "$T/cert.pem" -name "$NAME" \
	-out "$T/identity.p12" -passout pass:cabby
security import "$T/identity.p12" -k "$KEYCHAIN" -P cabby -T /usr/bin/codesign >/dev/null
echo "$NAME: made, in your login keychain"
echo "(macOS asks for your password now, to trust it for signing code)"
security add-trusted-cert -r trustRoot -p codeSign -k "$KEYCHAIN" "$T/cert.pem" ||
	echo "(not trusted: codesign may still sign with it; if not, Cabby signs ad hoc, as before)"
# (tried: a copy of a program signed with it)
cp /usr/bin/true "$T/tried"
if codesign --force --sign "$NAME" "$T/tried" >/dev/null 2>&1; then
	echo "$NAME: works. Programs built from now on are signed with it."
else
	echo "$NAME: codesign couldn't sign with it; Cabby signs ad hoc, as before"
	exit 1
fi
