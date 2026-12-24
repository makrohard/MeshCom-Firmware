#!/bin/bash
# run_test_store.sh <test_store> <work dir>
# The saved settings: they survive a restart, a cut before the save and a kill at any moment of a save.
# Every check has a control that must fail. Takes about 40 s (100 rounds of kill -9;
# one save takes 0.1 to 0.3 s on a disk that really syncs).
set -u
T=$1; W=$2
rm -rf "$W"; mkdir -p "$W"; cd "$W" || exit 99
bad=0
expect() {         # $1 = wanted exit code, $2 = name, rest = command
    local want=$1 name=$2; shift 2
    "$@" > "$name.log" 2>&1; local got=$?
    if [ "$got" = "$want" ]; then echo "ok    $name (exit $want as expected)"
    else echo "WRONG $name: wanted exit $want, got $got: $(tail -1 "$name.log")"; bad=1; fi
}
node() { local dir=$1 test=$2; shift 2; "$T" --dir="$W/$dir" --test="$test" "$@"; }
same() { cmp -s "$1" "$2"; }
G=$W/n1/nvs/Gen.txt

# 1. restart
expect 0 write-gen-7                 node n1 write --gen=7
expect 0 restart-finds-gen-7         node n1 check --gen=7
expect 1 control-not-gen-8           node n1 check --gen=8
cp "$G" gen7.txt

# 2. a put of the same values writes nothing; a new value writes a new file
ino=$(stat -c %i "$G")
expect 0 write-gen-7-again           node n1 write --gen=7
expect 0 same-values-same-file       test "$(stat -c %i "$G")" = "$ino"
expect 0 write-gen-8                 node n1 write --gen=8
expect 1 control-new-values-new-file test "$(stat -c %i "$G")" = "$ino"

# 3. the power goes after the puts, before the save: the old generation is still there, complete
expect 0 cut-before-save-of-gen-9    node n1 cut --gen=9
expect 0 old-gen-8-complete          node n1 check --gen=8
expect 1 control-gen-9-not-there     node n1 check --gen=9

# 4. kill -9 at a random moment of a save, 100 times: the file always reads, holds ONE generation,
#    and never an older one than before. Leftovers of the cut save are counted and must be gone after a start.
last=8; leftovers=0; rounds=0
for round in $(seq 100); do
    node n1 loop > /dev/null 2>&1 &
    pid=$!
    sleep "$(printf "0.%03d" $((RANDOM % 380 + 20)))"
    kill -9 "$pid"; wait "$pid" 2>/dev/null
    [ -e "$G.tmp" ] && leftovers=$((leftovers + 1))
    out=$(node n1 one 2>&1); rc=$?
    gen=${out##* }
    if [ $rc -ne 0 ] || [ "${out%% *}" != complete ] || [ "$gen" -lt "$last" ] || [ -e "$G.tmp" ]; then
        echo "WRONG kill round $round: exit $rc, '$out', before $last"; bad=1; cp "$G" "broken-$round.txt"; break
    fi
    last=$gen; rounds=$round
done
echo "      kill rounds: $rounds, generations written: $((last - 8)), saves cut with a half-written file left: $leftovers"
expect 0 kill-100-rounds-all-complete test "$rounds" = 100
expect 0 kills-did-hit-saves          test "$leftovers" -ge 5 -a "$((last - 8))" -ge 20

# 5. controls for the checker of step 4, and files the node must refuse (exit 78) without touching them
mkdir -p n2/nvs n3/nvs n4/nvs n5/nvs n6/nvs
sed 's/^str k1 gen 7 item 1$/str k1 gen 6 item 1/' gen7.txt > n2/nvs/Gen.txt
expect 1 control-one-line-of-another-generation node n2 one
head -c $(($(stat -c %s gen7.txt) / 2)) gen7.txt > n3/nvs/Gen.txt; cp n3/nvs/Gen.txt n3.before
expect 78 file-cut-in-a-line-refused  node n3 one
expect 78 and-a-write-is-refused-too  node n3 write --gen=1
expect 0 refused-file-untouched       same n3/nvs/Gen.txt n3.before
head -n 10 gen7.txt > n4/nvs/Gen.txt
expect 78 file-cut-at-a-line-end-refused node n4 one
sed 's/^u64 k0 7000$/u64 k0 7000x/' gen7.txt > n5/nvs/Gen.txt
expect 78 value-not-of-its-type-refused node n5 one
expect 0 message-names-file-and-line  grep -q "n5/nvs/Gen.txt line 2: the value does not fit the type" value-not-of-its-type-refused.log
cp gen7.txt n6/nvs/Gen.txt; echo garbage > n6/nvs/Gen.txt.tmp
expect 0 leftover-of-a-cut-save-ignored node n6 check --gen=7
expect 1 and-removed                  test -e n6/nvs/Gen.txt.tmp

# 6. the interface cases, then the same values after a restart
expect 0 interface-cases              node n7 api --phase=1
expect 0 interface-after-restart      node n7 api --phase=2
expect 1 control-interface-check-fails node n8 api --phase=1 --wrong=1
expect 1 no-file-for-refused-begins   test -e n7/nvs/Missing.txt -o -e "n7/nvs/has space.txt"
expect 0 files-are-private            test "$(stat -c %a n7/nvs/Api.txt)" = 600

[ $bad = 0 ] && echo "store: all checks as expected" || echo "store: FAILED"
exit $bad
