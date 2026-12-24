#!/bin/bash
# run_test_radio.sh <test_radio> <bridge binary> <work dir>
# The radio seam against the real bridge (its "fake" radio: no daemon, no RF). Every check has a control
# that must fail. Takes about 100 s, most of it the keepalive check at the bridge's own default times.
# The Unix socket form is checked through socat (Unix socket -> the bridge's TCP port).
set -u
T=$1; B=$2; W=$3
rm -rf "$W"; mkdir -p "$W"; cd "$W" || exit 99
BPID=""; PORT=""; bad=0
trap '[ -n "$BPID" ] && kill "$BPID" 2>/dev/null' EXIT

bridge_start() {   # $1 = port (0 = any free one), then extra bridge options; sets BPID and PORT
    local p=$1; shift
    : > bridge.log
    "$B" --backend fake --max-power 17 --port "$p" "$@" >> bridge.log 2>&1 &
    BPID=$!
    for _ in $(seq 50); do
        PORT=$(grep -oE 'listening on 127\.0\.0\.1:[0-9]+' bridge.log | grep -oE '[0-9]+$')
        [ -n "$PORT" ] && return 0
        sleep 0.1
    done
    echo "bridge did not start"; exit 99
}
bridge_stop() { kill "$BPID" 2>/dev/null; wait "$BPID" 2>/dev/null; BPID=""; }
expect() {         # $1 = pass|fail, $2 = name, rest = command
    local want=$1 name=$2; shift 2
    if "$@" > "$name.log" 2>&1; then got=pass; else got=fail; fi
    if [ "$got" = "$want" ]; then echo "ok    $name ($want as expected)"
    else echo "WRONG $name: wanted $want, got $got: $(tail -1 "$name.log")"; bad=1; fi
}

printf 'right-password\n' > pw.right; printf 'other-password\n' > pw.other
node() {           # $1 = radio address, $2 = test, $3 = limit in seconds, then more --key=value
    local radio=$1 test=$2 limit=$3; shift 3
    "$T" --dir="$W/node" --radio="$radio" --test="$test" --limit="$limit" "$@"
}

bridge_start 0
expect pass send-3-frames         node tcp:127.0.0.1:$PORT send 10 --n=3
expect fail control-bad-address   node tcp:localhost:$PORT send 5 --n=1
expect fail control-no-radio-given "$T" --dir="$W/node" --test=send --limit=5 --n=1
if command -v socat > /dev/null; then
    socat UNIX-LISTEN:"$W/air.sock",fork TCP:127.0.0.1:$PORT 2> /dev/null & SPID=$!
    for _ in $(seq 50); do [ -S "$W/air.sock" ] && break; sleep 0.1; done
    expect pass unix-send-3-frames    node unix:$W/air.sock send 10 --n=3
    # The node's clock is told after each write to the air: at least the hello and the three frames.
    expect pass clock-told-after-writes node unix:$W/air.sock send 10 --n=3 --told_min=4
    expect fail control-clock-told-count node unix:$W/air.sock send 10 --n=3 --told_min=1000
    kill $SPID; wait $SPID 2>/dev/null; rm -f "$W/air.sock"
    expect fail control-unix-nobody-listens node unix:$W/air.sock send 5 --n=1
else
    echo "WRONG socat is missing: the Unix socket form was NOT checked"; bad=1
fi
bridge_stop
expect fail control-no-bridge     node tcp:127.0.0.1:$PORT send 5 --n=1

bridge_start 0 --password-file pw.right
expect pass password-right        node tcp:127.0.0.1:$PORT send 10 --n=1 --radio_password_file=pw.right
expect fail control-password-other node tcp:127.0.0.1:$PORT send 5 --n=1 --radio_password_file=pw.other
expect fail control-password-none node tcp:127.0.0.1:$PORT send 5 --n=1
expect fail control-password-file-missing node tcp:127.0.0.1:$PORT send 5 --n=1 --radio_password_file=pw.nowhere
bridge_stop

# Keepalive at the bridge's own defaults (PING every 15 s, PONG within 10 s): 35 s of silence, ONE connection.
one_connection() { "$@" && [ "$(grep -c 'XR client connected' bridge.log)" = 1 ]; }
bridge_start 0
expect pass keepalive-default-times one_connection node tcp:127.0.0.1:$PORT idle 50 --n=35
bridge_stop
# Control with short times (PING every 2 s, PONG within 1 s): a node that stalls for 6 s loses the link
# and the count shows it; the same bridge with a node that keeps running holds ONE connection.
bridge_start 0 --ping-interval-ms 2000 --pong-timeout-ms 1000
expect pass keepalive-short-times one_connection node tcp:127.0.0.1:$PORT idle 20 --n=6
bridge_stop
bridge_start 0 --ping-interval-ms 2000 --pong-timeout-ms 1000
expect fail control-node-stalls   one_connection node tcp:127.0.0.1:$PORT stall 20 --n=6
bridge_stop

# The bridge goes away while the node sends, and comes back on the same port: the node must live and go on.
bridge_start 0
( sleep 2; kill "$BPID"; sleep 2; "$B" --backend fake --max-power 17 --port "$PORT" > bridge2.log 2>&1 & echo $! > bridge2.pid ) &
expect pass bridge-restart        node tcp:127.0.0.1:$PORT outage 30
wait; BPID=$(cat bridge2.pid 2>/dev/null); bridge_stop
# Control: no bridge comes back.
bridge_start 0
( sleep 2; kill "$BPID" ) &
expect fail control-bridge-stays-away node tcp:127.0.0.1:$PORT outage 8
wait; BPID=""

[ $bad = 0 ] && echo "ALL RADIO SEAM CHECKS AS EXPECTED" || echo "RADIO SEAM CHECKS: SOMETHING WRONG"
exit $bad
