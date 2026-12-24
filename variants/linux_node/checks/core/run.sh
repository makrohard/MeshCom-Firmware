#!/bin/bash
# The checks of port_core. Usage: run.sh <test_core binary> <scratch folder>
# Every check has its control: a run that must come out differently when the thing checked is broken.
set -u
bin=$1 work=$2
here=$(cd "$(dirname "$0")" && pwd)
rm -rf "$work" && mkdir -p "$work" || exit 2
fails=0
check() {  # check <text> <command...>: the command must succeed
    local text=$1; shift
    if "$@"; then echo "ok   $text"; else echo "FAIL $text"; fails=$((fails + 1)); fi
}
run() {  # run <name> <arguments...>: trace in $work/<name>.out, exit code in $work/<name>.rc
    local name=$1; shift
    timeout 20 "$bin" --dir="$work/$name" "$@" > "$work/$name.out" 2> "$work/$name.err" < /dev/null
    echo $? > "$work/$name.rc"
}
rc() { cat "$work/$1.rc"; }

# Simulated clock: the same seed gives the same trace, another seed another one.
run sim1 --clock=sim --seed=1
run sim2 --clock=sim --seed=1
run sim3 --clock=sim --seed=2
check "simulated run ends well" test "$(rc sim1)" = 0
trace() { grep -v '^start' "$work/$1.out"; }  # the start line names the folder
check "same seed, same trace" cmp -s <(trace sim1) <(trace sim2)
check "control: another seed, another trace" bash -c "! cmp -s <(grep -v ^start '$work/sim1.out') <(grep -v ^start '$work/sim3.out')"

# The node counts in UTC like the board, whatever the PC's time zone is.
TZ=Asia/Tokyo run tokyo --clock=sim --seed=1
check "clock fields become seconds in UTC" grep -qx 'mktime 1782907200' "$work/sim1.out"
check "the same trace on a PC in another time zone" cmp -s <(trace sim1) <(trace tokyo)
check "control: Tokyo's own noon is another second" test "$(TZ=Asia/Tokyo date -d '2026-07-01 12:00:00' +%s)" != 1782907200

# Real clock: the same program against the PC's time.
run real --clock=real
check "real-time run ends well" test "$(rc real)" = 0

# Every node needs its own folder, and a folder takes one node.
timeout 20 "$bin" > /dev/null 2>&1; check "no folder: refused (64)" test $? = 64
mkdir -p "$work/shared"
"$bin" --dir="$work/shared" --clock=real > /dev/null 2>&1 < /dev/null &
first=$!
sleep 0.3
timeout 20 "$bin" --dir="$work/shared" --clock=sim > /dev/null 2>&1 < /dev/null
check "second node in a used folder: refused (73)" test $? = 73
wait $first; check "control: the first node in that folder ran" test $? = 0
timeout 20 "$bin" --dir="$work/shared" --clock=sim > /dev/null 2>&1 < /dev/null
check "control: the folder is free again afterwards" test $? = 0

# Restart: the program starts again in the same folder and inherits no open descriptor but the first three.
run restart --clock=sim --restart=1
before=$(sed -n 's/^descriptors before restart //p' "$work/restart.out")
after=$(sed -n 's/^descriptors after restart //p' "$work/restart.out")
check "restart ends well" test "$(rc restart)" = 0
check "restart: only stdin, stdout, stderr and the folder lock are open" test "${after:-x}" = 4
check "control: before the restart more were open" test "${before:-0}" -gt 4

# A serial port on a real line (GPS): raw bytes at the speed the firmware asks for.
check "Serial1 on a terminal line: raw, 9600, bytes read and written" python3 "$here/tty_check.py" "$bin" "$work/tty"

# A serial port on a fifo (a GPS feed, `gpspipe -r > fifo`) is only read: what the node writes to its GPS
# must not come back to it as if the GPS had said it. The control is the line above, where the write arrives.
mkfifo "$work/feed"
exec 4<> "$work/feed"  # the feeder's end; the two bytes wait in the fifo
printf '$G' >&4
run fifo --clock=sim --serial1="$work/feed"
exec 4>&-
check "Serial1 on a fifo: the waiting bytes are read" grep -qx 'serial1 G' "$work/fifo.out"
check "Serial1 on a fifo: the node's own byte does not come back" bash -c "! grep -qx 'serial1 W' '$work/fifo.out'"

# The air's clock: two nodes wait on one stand-in air and get the time only from it.
with_air() {  # with_air <name> <free window> <node arguments...>: two nodes <name>1 and <name>2 on one air
    local name=$1 window=$2; shift 2
    python3 "$here/fake_air.py" "$work/$name.sock" 2 "$window" > "$work/$name.air" 2>&1 &
    for i in $(seq 50); do [ -S "$work/$name.sock" ] && break; sleep 0.1; done
    run "${name}1" --clock=sim:unix:"$work/$name.sock" --seed=1 "$@" &
    run "${name}2" --clock=sim:unix:"$work/$name.sock" --seed=1 "$@" &
    wait
}
waits() { sed -n 's/^waits //p' "$work/$1.air"; }
with_air air 0          # the air says only GO <now>: the node asks for every step
with_air free 50000     # the air says GO <now> <free>: the node runs up to <free> without asking
with_air wrote 50000 --wrote=1  # ... and reports each of its radio writes with a WAIT of its own
check "two nodes on the air's clock end well" test "$(rc air1)$(rc air2)$(rc free1)$(rc free2)" = 0000
check "the air's clock gives the trace of the node's own simulated clock" cmp -s <(trace sim1) <(trace air1)
check "the same trace with a free window" cmp -s <(trace sim1) <(trace free1)
check "the air never went back in time" grep -q '^order ok' "$work/air.air" "$work/free.air" "$work/wrote.air"
check "a free window saves questions to the air" test "$(waits free)" -lt "$(waits air)"
check "radio writes are reported to the air with questions of their own" test "$(waits wrote)" -gt "$(waits free)"
check "reporting a radio write does not move the node's time" cmp -s <(trace sim1) <(trace wrote1)
run noair --clock=sim:unix:"$work/none.sock"
check "control: no air at that path, no run" test "$(rc noair)" != 0

echo "port_core: $fails failed"
[ "$fails" = 0 ]
