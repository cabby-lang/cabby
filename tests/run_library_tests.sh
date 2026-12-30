#!/usr/bin/env bash
# Libraries of Cabby code (cabby -c --library): tests/library/shapes.cby
# compiled into lib/ (libcabbyshapes.so and .a, shapes.hby), then used
# (use local lib/shapes) by the interpreter, a compiled program and the
# interactive session, each giving the same answers; what can't cross yet
# said and left out; its source's own folder refused. tests/library/
# records.cby the same: structs with lists inside, lists of lists, and an
# object of the library's, lent, replaced and panicking inside (caught by
# an else, what it had made dropped). And extern functions giving back a
# str (C's text, copied).
#   usage: run_library_tests.sh path/to/cabby
set -u
source "$(dirname "${BASH_SOURCE[0]}")/common.sh"
CLI=$(from_here "${1:-}" cabby)
needs "$CLI"
TMP=$(mktemp -d)
trap 'rm -rf "$TMP"' EXIT
pass=0 fail=0
ok() { pass=$((pass+1)); }
bad() { fail=$((fail+1)); echo "FAIL $1"; shift; for l in "$@"; do echo "  $l"; done; }

cp "$ROOT/tests/library/shapes.cby" "$ROOT/tests/library/uses.cby" "$ROOT/tests/library/fromc.cby" \
	"$ROOT/tests/library/records.cby" "$ROOT/tests/library/uses_records.cby" "$TMP/"
cd "$TMP"
want=$'12.566370614359172\ntrue false\nQ\n1229\nSalvē, amīce, amīce!\nSALVE, LUCIA 12\nhello from the library\nSalvē, A! Salvē, B!\n4 6'

made=$("$CLI" -c --library shapes.cby 2>&1)
if [[ -f lib/libcabbyshapes.so && -f lib/libcabbyshapes.a && -f lib/shapes.hby ]]; then ok; else bad "the library built" "$made"; fi
if [[ "$made" == *"'counts' left out of the library"* ]]; then ok; else bad "a lookup left out, and said" "$made"; fi
if grep -q "^extern cabby str cbl_shapes_greet const str &Who, int Times$" lib/shapes.hby && grep -q "^str greet const str &Who, int Times {$" lib/shapes.hby \
	&& grep -q "^// a greeting: a str lent" lib/shapes.hby; then ok; else bad "its header: the library's function and the Cabby one, with its comment" "$(cat lib/shapes.hby)"; fi
if ! grep -q "counts" lib/shapes.hby; then ok; else bad "the lookup's function not in the header"; fi

got=$("$CLI" uses.cby 2>&1)
if [[ "$got" == "$want" ]]; then ok; else bad "the interpreter, using it" "want: $want" "got:  $got"; fi
got=$("$CLI" -c uses.cby -o uses 2>/dev/null && ./uses 2>&1)
if [[ "$got" == "$want" ]]; then ok; else bad "a compiled program, using it" "want: $want" "got:  $got"; fi
got=$(printf 'use local lib/shapes\nprintln primes_below(100)\nprintln greet("Lūcia", 1)\n' | "$CLI" 2>&1)
if [[ "$got" == *"25"* && "$got" == *"Salvē, Lūcia!"* ]]; then ok; else bad "the interactive session, using it" "$got"; fi
printf 'use shapes\n\nvoid main {\n\tprintln capital(%s)\n}\n' "'z'" > bylib.cby
got=$(CABBY_LIB="$TMP/lib" "$CLI" bylib.cby 2>&1)
if [[ "$got" == "Z" ]]; then ok; else bad "use shapes, with CABBY_LIB" "$got"; fi

mkdir -p own && cp shapes.cby own/
got=$(cd own && "$CLI" -c --library shapes.cby -o . 2>&1)
if [[ $? -ne 0 && "$got" == *"a folder of its own"* ]]; then ok; else bad "its source's folder refused" "$got"; fi
got=$("$CLI" --check --library shapes.cby 2>&1)
if [[ $? -eq 0 ]]; then ok; else bad "--check --library: no main needed" "$got"; fi

# structs, lists of lists, and an object of the library's
"$CLI" -c --library records.cby >/dev/null 2>&1
if grep -q "^struct mark {$" lib/records.hby && grep -q "^object log {$" lib/records.hby && grep -q "^	address Native" lib/records.hby; then ok
else bad "its header: the struct as written, the object holding the library's own" "$(cat lib/records.hby)"; fi
rw=$'best: Mo 19 true A 1 2.5\ngrid: 4 9 2\nmerged: 2\nlog dropped with 2 lines\nrenewed: fresh\nlog dropped with 1 lines\ncaught: "x" is not a whole number (check first with .is_int)\nafter the panic: 1\ncounted: 2997\nlog dropped with 1 lines\nlog dropped with 1 lines'
got=$("$CLI" uses_records.cby 2>&1)
if [[ "$got" == "$rw" ]]; then ok; else bad "the interpreter, using structs, lists and an object of the library's" "want: $rw" "got:  $got"; fi
got=$("$CLI" -c uses_records.cby -o uses_records 2>/dev/null && ./uses_records 2>&1)
if [[ "$got" == "$rw" ]]; then ok; else bad "a compiled program, using them" "want: $rw" "got:  $got"; fi
got=$(printf 'use local lib/records\nlog L\nL.say "hi"\nprintln L.all[0], grid(3)[2][2]\n' | "$CLI" 2>&1)
if [[ "$got" == *"hi 4"* ]]; then ok; else bad "the interactive session, using them" "$got"; fi

fw=$'[word]\n[]\n:value'
got=$(CABBY_TEST_WORD=word "$CLI" fromc.cby 2>&1)
if [[ "$got" == "$fw" ]]; then ok; else bad "an extern str given back, interpreted" "want: $fw" "got:  $got"; fi
got=$("$CLI" -c fromc.cby -o fromc 2>/dev/null && CABBY_TEST_WORD=word ./fromc 2>&1)
if [[ "$got" == "$fw" ]]; then ok; else bad "an extern str given back, compiled" "want: $fw" "got:  $got"; fi

echo "library tests: $pass passed, $fail failed"
[[ $fail -eq 0 ]]
