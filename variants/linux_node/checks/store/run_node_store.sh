#!/bin/bash
# run_node_store.sh <meshcom-node> <work dir>
# The saved settings inside the real node (the whole firmware, built by port/CMakeLists.txt): what the
# firmware saves survives a hard stop, a person can edit the file, a damaged file stops the node.
# Every check has a control. Takes about 40 s (five starts of the node at about 5 s each).
set -u
N=$1; W=$2
rm -rf "$W"; mkdir -p "$W"; cd "$W" || exit 99
bad=0; PID=""
trap '[ -n "$PID" ] && kill -9 "$PID" 2>/dev/null' EXIT
expect() {         # $1 = wanted exit code, $2 = name, rest = command
    local want=$1 name=$2; shift 2
    "$@" > "$name.log" 2>&1; local got=$?
    if [ "$got" = "$want" ]; then echo "ok    $name (exit $want as expected)"
    else echo "WRONG $name: wanted exit $want, got $got: $(tail -1 "$name.log")"; bad=1; fi
}
seen() {           # $1 = log, $2 = text, $3 = seconds to wait at most
    for _ in $(seq $(($3 * 5))); do grep -q -- "$2" "$1" 2>/dev/null && return 0; sleep 0.2; done
    return 1
}
start() {          # $1 = folder, $2 = log; the node's console is fd 3
    rm -f console; mkfifo console
    "$N" --dir="$W/$1" --net_off=1 < console > "$2" 2>&1 &
    PID=$!
    exec 3> console
    seen "$2" '\[BOOT\];ready' 30 || { echo "node did not come up: $(tail -1 "$2")"; exit 99; }
}
say() { printf '%s\n' "$1" >&3; }
power_cut() { kill -9 "$PID"; wait "$PID" 2>/dev/null; PID=""; exec 3>&-; }
C=$W/n1/nvs/Credentials.txt

# 1. the firmware saves its settings through our store; a hard stop after the save loses nothing
#    (the firmware prints its answer first and saves then: the file is the sign, not the answer)
start n1 run1.log
expect 0 new-node-saved-an-empty-call  grep -q '^str node_call $' "$C"
say '--setcall DL0XYZ-12'
expect 0 firmware-answers-set         seen run1.log 'Call:DL0XYZ-12 Short:XYZ40 set' 10
expect 0 call-reaches-the-file        seen "$C" '^str node_call DL0XYZ-12$' 10
power_cut
expect 0 no-half-written-file-left    test -z "$(ls n1/nvs | grep -v '\.txt$')"

# 2. the next start reads it
start n1 run2.log
say '--info'
expect 0 restart-shows-the-call       seen run2.log 'Call: <DL0XYZ-12>' 10
expect 1 control-not-the-factory-call grep -q 'Call: <XX0XXX-00>' run2.log
power_cut

# 3. a person (or LHPC) edits the file while the node is stopped
sed -i 's/^str node_call DL0XYZ-12$/str node_call DL0ABC-7/' "$C"
start n1 run3.log
say '--info'
expect 0 edited-file-is-used          seen run3.log 'Call: <DL0ABC-7>' 10
power_cut

# 4. a second node has its own folder and its own settings
start n2 run4.log
say '--info'
expect 0 other-folder-other-settings  seen run4.log 'Call: <XX0XXX-00>' 10
power_cut

# 5. a damaged file stops the node at the firmware's first read of its settings (the first step of its
#    setup, before radio and network), and stays as it is
head -c 1000 "$C" > cut.txt; cp cut.txt "$C"
"$N" --dir="$W/n1" --net_off=1 < /dev/null > run5.log 2>&1; rc=$?
expect 0 damaged-file-stops-the-node  test "$rc" = 78
expect 0 message-names-the-file       grep -q "nvs/Credentials.txt line .*: the file is cut off inside a line" run5.log
expect 0 damaged-file-untouched       cmp -s cut.txt "$C"
expect 1 node-did-not-come-up         grep -q 'EXTRADIO\|BOOT\];ready' run5.log
expect 0 control-a-good-start-has-both test "$(grep -c 'EXTRADIO\] enabled\|BOOT\];ready' run4.log)" = 2

[ $bad = 0 ] && echo "node store: all checks as expected" || echo "node store: FAILED"
exit $bad
