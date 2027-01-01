#!/usr/bin/env bash
# Libraries of Cabby code (cabby -c --library): tests/library/shapes.cby
# compiled into lib/ (libcabbyshapes.so and .a, shapes.hby), then used
# (use local lib/shapes) by the interpreter, a compiled program and the
# interactive session, each giving the same answers; what can't cross yet
# said and left out; its source's own folder refused. tests/library/
# records.cby the same: structs with lists inside, lists of lists, and an
# object of the library's, lent, replaced and panicking inside (caught by
# an else, what it had made dropped). tests/library/families.cby: objects
# made from each other (each method the one of what it is, each dropped as
# what it is), lists of them, and lookups. And extern functions giving back
# a str (C's text, copied).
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
	"$ROOT/tests/library/records.cby" "$ROOT/tests/library/uses_records.cby" \
	"$ROOT/tests/library/families.cby" "$ROOT/tests/library/uses_families.cby" \
	"$ROOT/tests/library/mixed.cby" "$ROOT/tests/library/uses_mixed.cby" "$TMP/"
cd "$TMP"
want=$'12.566370614359172\ntrue false\nQ\n1229\nSalvē, amīce, amīce!\nSALVE, LUCIA 12\nhello from the library\nSalvē, A! Salvē, B!\n4 6'

made=$("$CLI" -c --library shapes.cby 2>&1)
if [[ -f lib/libcabbyshapes.so && -f lib/libcabbyshapes.a && -f lib/shapes.hby ]]; then ok; else bad "the library built" "$made"; fi
if [[ "$made" == *"'counts' left out of the library"* ]]; then ok; else bad "an array alone left out, and said" "$made"; fi
if grep -q "^extern cabby str cbl_shapes_greet const str &Who, int Times$" lib/shapes.hby && grep -q "^str greet const str &Who, int Times {$" lib/shapes.hby \
	&& grep -q "^// a greeting: a str lent" lib/shapes.hby; then ok; else bad "its header: the library's function and the Cabby one, with its comment" "$(cat lib/shapes.hby)"; fi
if ! grep -q "counts" lib/shapes.hby; then ok; else bad "the array's function not in the header"; fi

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
if grep -q "^struct mark {$" lib/records.hby && grep -q "^object log : records_held {$" lib/records.hby && grep -q "^	address Native" lib/records.hby; then ok
else bad "its header: the struct as written, the object holding the library's own" "$(cat lib/records.hby)"; fi
rw=$'best: Mo 19 true A 1 2.5\ngrid: 4 9 2\nmerged: 2\nlog dropped with 2 lines\nrenewed: fresh\nlog dropped with 1 lines\ncaught: "x" is not a whole number (check first with .is_int)\nafter the panic: 1\ncounted: 2997\nlog dropped with 1 lines\nlog dropped with 1 lines'
got=$("$CLI" uses_records.cby 2>&1)
if [[ "$got" == "$rw" ]]; then ok; else bad "the interpreter, using structs, lists and an object of the library's" "want: $rw" "got:  $got"; fi
got=$("$CLI" -c uses_records.cby -o uses_records 2>/dev/null && ./uses_records 2>&1)
if [[ "$got" == "$rw" ]]; then ok; else bad "a compiled program, using them" "want: $rw" "got:  $got"; fi
got=$(printf 'use local lib/records\nlog L\nL.say "hi"\nprintln L.all[0], grid(3)[2][2]\n' | "$CLI" 2>&1)
if [[ "$got" == *"hi 4"* ]]; then ok; else bad "the interactive session, using them" "$got"; fi

# objects made from each other, lists of them, lookups
"$CLI" -c --library families.cby >/dev/null 2>&1
if grep -q "^object circle : shape {$" lib/families.hby && grep -q "^extern cabby list address cbl_families_two_shapes$" lib/families.hby \
	&& grep -q "^extern cabby lookup str int cbl_families_tally const list str &Words$" lib/families.hby; then ok
else bad "its header: a circle made from a shape, a list of shapes as addresses, a lookup" "$(cat lib/families.hby)"; fi
fam=$'circle: circle 12.0 12.0\nmade: square 4.0\ntwo: 2 circle 12.0 square 4.0 16.0\ndropped: circle\ndropped: square\nlet go: 2\ntally: 3 1 3 5\nby length: 2 [zero, four] three\ndropped: square\ndropped: circle'
got=$("$CLI" uses_families.cby 2>&1)
if [[ "$got" == "$fam" ]]; then ok; else bad "the interpreter, using objects made from each other, lists of them and lookups" "want: $fam" "got:  $got"; fi
got=$("$CLI" -c uses_families.cby -o uses_families 2>/dev/null && ./uses_families 2>&1)
if [[ "$got" == "$fam" ]]; then ok; else bad "a compiled program, using them" "want: $fam" "got:  $got"; fi
got=$(printf 'use local lib/families\nsquare Q\nprintln Q.describe, tally({"x", "x"})["x"]\n' | "$CLI" 2>&1)
if [[ "$got" == *"square 4.0 2"* ]]; then ok; else bad "the interactive session, using them" "$got"; fi

# an object made from two of its own, a list of its objects lent for
# changing (what's taken out dropped by the library, what's put in held by
# the header's), and another library's objects (json's, by their node)
made=$("$CLI" -c --library mixed.cby 2>&1)
if [[ "$made" != *"left out"* ]]; then ok; else bad "all of mixed.cby crosses" "$made"; fi
if grep -q "^object tally : named, counter {$" lib/mixed.hby && grep -q "^extern cabby void cbl_mixed_tidy list address &All$" lib/mixed.hby \
	&& grep -q "^extern cabby long cbl_mixed_with_total long J$" lib/mixed.hby; then ok
else bad "its header: a tally made from two, a list lent to change, a json by its node" "$(cat lib/mixed.hby)"; fi
mx=$'tally: called sheep at 3 called sheep 3\ncounted: called sheep at 4\nas named: called goat\ndropped: let go\ndropped: let go\ntidied: 2 ann fresh\nshouted: ANN FRESH\ncounts: {"a":2,"b":1} 2\ntotal: 3 {"a":2,"b":1,"total":3}\ndropped: ANN\ndropped: FRESH\ndropped: goat\ndropped: sheep'
got=$("$CLI" uses_mixed.cby 2>&1)
if [[ "$got" == "$mx" ]]; then ok; else bad "the interpreter, using an object made from two, a list lent to change, and json" "want: $mx" "got:  $got"; fi
got=$("$CLI" -c uses_mixed.cby -o uses_mixed 2>/dev/null && ./uses_mixed 2>&1)
if [[ "$got" == "$mx" ]]; then ok; else bad "a compiled program, using them" "want: $mx" "got:  $got"; fi
got=$(printf 'use local lib/mixed\nuse json\ntally T = make_tally("x", 2)\nprintln T.said, names_in(word_counts({"p", "q"}))\n' | "$CLI" 2>&1)
if [[ "$got" == *"called x at 2 2"* ]]; then ok; else bad "the interactive session, using them" "$got"; fi

fw=$'[word]\n[]\n:value'
got=$(CABBY_TEST_WORD=word "$CLI" fromc.cby 2>&1)
if [[ "$got" == "$fw" ]]; then ok; else bad "an extern str given back, interpreted" "want: $fw" "got:  $got"; fi
got=$("$CLI" -c fromc.cby -o fromc 2>/dev/null && CABBY_TEST_WORD=word ./fromc 2>&1)
if [[ "$got" == "$fw" ]]; then ok; else bad "an extern str given back, compiled" "want: $fw" "got:  $got"; fi

echo "library tests: $pass passed, $fail failed"
[[ $fail -eq 0 ]]
