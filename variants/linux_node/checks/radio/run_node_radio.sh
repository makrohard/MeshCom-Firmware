#!/bin/bash
# run_node_radio.sh <meshcom-node> <bridge binary> <work dir>
# The real node (the whole firmware) against the real bridge (its "fake" radio: no daemon, no RF): the node
# links, comes back after the firmware's own restart, and a position report and a text from the console are
# sent by the bridge's radio. Every check has a control. Takes about 60 s.
set -u
N=$1; B=$2; W=$3
rm -rf "$W"; mkdir -p "$W"; cd "$W" || exit 99
bad=0; PID=""; BPID=""; PORT=""
trap '[ -n "$PID" ] && kill -9 "$PID" 2>/dev/null; [ -n "$BPID" ] && kill "$BPID" 2>/dev/null' EXIT
expect() {         # $1 = wanted exit code, $2 = name, rest = command
    local want=$1 name=$2; shift 2
    "$@" > "$name.log" 2>&1; local got=$?
    if [ "$got" = "$want" ]; then echo "ok    $name (exit $want as expected)"
    else echo "WRONG $name: wanted exit $want, got $got: $(tail -1 "$name.log")"; bad=1; fi
}
count() { local n; n=$(grep -c -- "$2" "$1" 2>/dev/null); echo "${n:-0}"; }
seen() {           # $1 = log, $2 = text, $3 = seconds to wait at most, $4 = how often (default 1)
    for _ in $(seq $(($3 * 5))); do [ "$(count "$1" "$2")" -ge "${4:-1}" ] && return 0; sleep 0.2; done
    return 1
}
bridge_start() {   # $1 = log, then extra bridge options; sets BPID and PORT
    local log=$1; shift
    "$B" --backend fake --port 0 "$@" > "$log" 2>&1 &
    BPID=$!
    seen "$log" 'listening on 127' 5 || { echo "bridge did not start"; exit 99; }
    PORT=$(grep -oE 'listening on 127\.0\.0\.1:[0-9]+' "$log" | grep -oE '[0-9]+$')
}
bridge_stop() { kill "$BPID" 2>/dev/null; wait "$BPID" 2>/dev/null; BPID=""; }
start() {          # $1 = log, then more node options; the node's console is fd 3
    local log=$1; shift
    rm -f console; mkfifo console
    "$N" --dir="$W/node" --net_addr=127.0.1.3 "$@" < console > "$log" 2>&1 &
    PID=$!
    exec 3> console
    seen "$log" '\[BOOT\];ready' 30 || { echo "node did not come up: $(tail -1 "$log")"; exit 99; }
}
say() { printf '%s\n' "$1" >&3; sleep 0.5; }
stop() { kill -9 "$PID"; wait "$PID" 2>/dev/null; PID=""; exec 3>&-; }
transmit() {       # asks the node for a position report and a text
    say '--loradebug on'; say '--sendpos'; sleep 2; say '::hello from linux'
}

# 1. a new node links to the bridge with the power of its own settings; a node without callsign sends nothing
bridge_start bridge1.log --max-power 17
start run1.log --radio=tcp:127.0.0.1:$PORT
expect 0 node-links-to-the-bridge     seen bridge1.log 'XR configured: power 14 dBm' 10
expect 0 no-callsign-no-transmission  seen run1.log 'TX\];refuse;unconfigured' 5

# 2. callsign and position set: the firmware restarts the node itself, the same program links again
say '--setcall DL0XYZ-12'; say '--setlat 48.1'; say '--setlon 11.5'
expect 0 firmware-restarts-the-node   seen run1.log '\[BOOT\];ready' 40 2
expect 0 node-links-again             seen bridge1.log 'XR configured' 10 2

# 3. position report and text go out through the bridge's radio and its answer comes back
transmit
expect 0 position-report-sent         seen run1.log 'NEW-POS .*DL0XYZ-12>\*!4806.00N/01130.00E' 10
expect 0 text-sent                    seen run1.log 'NEW-TXT .*DL0XYZ-12>\*:hello from linux' 10
expect 0 bridge-answers-sent-twice    seen run1.log 'ext-TX RF-sent' 15 2
stop; bridge_stop

# 4. control: the bridge allows less power than the node asks for: no radio, nothing is sent
bridge_start bridge2.log --max-power 10
start run2.log --radio=tcp:127.0.0.1:$PORT
transmit
expect 0 node-still-makes-the-frames  seen run2.log 'NEW-TXT .*DL0XYZ-12>\*:hello from linux' 10
expect 1 control-power-refused-nothing-sent seen run2.log 'ext-TX RF-sent' 10
stop; bridge_stop

# 5. control: nobody listens at the radio address: nothing is sent, the node lives
start run3.log --radio=tcp:127.0.0.1:$PORT
transmit
expect 1 control-no-bridge-nothing-sent seen run3.log 'ext-TX RF-sent' 10
say '--info'
expect 0 node-lives-without-bridge    seen run3.log 'Call: <DL0XYZ-12>' 10
stop

[ $bad = 0 ] && echo "node radio: all checks as expected" || echo "node radio: FAILED"
exit $bad
