#!/bin/bash
# gps.sh <meshcom-node> <work dir>
# GPS in the real node: NMEA sentences on the firmware's GPS port (serial port 1 = --serial1=<path>, here a
# FIFO as `gpspipe -r > fifo` would feed it) give a fix, the position and the node's date and time.
# The fed date is 2031-05-06, so it cannot come from the PC. Every check has a control. About 70 s.
# A feed does not answer the firmware's question for the module type, so the node says once
# "unbekanntes GPS Modul" and reads the sentences all the same.
set -u
N=$1; W=$2
rm -rf "$W"; mkdir -p "$W"; cd "$W" || exit 99
bad=0; PID=""; FEED=""
trap '[ -n "$PID" ] && kill -9 "$PID" 2>/dev/null; [ -n "$FEED" ] && kill "$FEED" 2>/dev/null' EXIT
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
sentence() {       # $1 = NMEA text without $ and checksum, $2 = number added to the checksum (0 = right)
    local s=$1 c=0 i
    for ((i = 0; i < ${#s}; i++)); do c=$((c ^ $(printf '%d' "'${s:i:1}"))); done
    printf '$%s*%02X\r\n' "$s" $(((c + $2) & 255))
}
feed() {           # $1 = fifo, $2 = number added to every checksum; one GGA + RMC per second, 2031-05-06 12:34:xx
    exec 4<> "$1"
    for s in $(seq 10 59); do
        sentence "GPGGA,1234$s.00,5231.200,N,01324.600,E,1,08,0.9,35.0,M,46.9,M,," "$2" >&4
        sentence "GPRMC,1234$s.00,A,5231.200,N,01324.600,E,0.0,0.0,060531,,,A" "$2" >&4
        sleep 1
    done
}
run() {            # $1 = name, $2 = feed: right | broken | none; leaves $1.log with the answer to --pos
    rm -f console gps.fifo; mkfifo console gps.fifo
    "$N" --dir="$W/$1" --net_off=1 --serial1="$W/gps.fifo" < console > "$1.log" 2>&1 &
    PID=$!
    exec 3> console
    seen "$1.log" '\[BOOT\];ready' 30 || { echo "node did not come up"; exit 99; }
    [ "$2" = right ] && { feed gps.fifo 0 & FEED=$!; }
    [ "$2" = broken ] && { feed gps.fifo 1 & FEED=$!; }
    printf '%s\n' '--gps on' >&3; sleep 1; printf '%s\n' '--gpsdebug on' >&3
    if [ "$2" = right ]; then seen "$1.log" 'fix:yes' 30; else sleep 20; fi
    sleep 3; printf '%s\n' '--pos' >&3
    seen "$1.log" '^\.\.\.GPS: on' 10
    kill -9 "$PID"; wait "$PID" 2>/dev/null; PID=""; exec 3>&-
    [ -n "$FEED" ] && { kill "$FEED" 2>/dev/null; wait "$FEED" 2>/dev/null; FEED=""; }
}

run gps right
expect 0 gps-fix                      grep -q 'fix:yes sat:8 hdop:0.9' gps.log
expect 0 position-from-gps            grep -q 'position  : lat:52.520000 lon:13.410000 alt:35.0' gps.log
expect 0 pos-command-shows-it         grep -q '^\.\.\.LAT: 52.5200 N' gps.log
expect 0 node-time-is-the-gps-time    grep -q '^\.\.\.DATE: 2031.05.06 .*\[GPS\]' gps.log

run broken broken
expect 1 control-wrong-checksums-no-fix grep -q 'fix:yes' broken.log
expect 1 control-and-no-gps-time      grep -q '^\.\.\.DATE: 2031' broken.log

run none none
expect 1 control-no-gps-no-fix        grep -q 'fix:yes' none.log
expect 1 control-no-gps-no-position   grep -q '^\.\.\.LAT: 52.5200 N' none.log

[ $bad = 0 ] && echo "node gps: all checks as expected" || echo "node gps: FAILED"
exit $bad
