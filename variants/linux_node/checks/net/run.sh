#!/bin/bash
# Runs test_net as TWO nodes on one PC (same firmware ports, own address each) and checks page,
# form post, a long answer, an early-closing browser and UDP. Each check has a control that must fail.
# Usage: test/run.sh <path to test_net> <scratch dir>
# Two runs at the same time need different addresses: NET_TEST_BASE=127.0.7 (default 127.0.1, the
# nodes take .1 to .4 of it) and NET_TEST_PORT (default 18080) in the environment.
set -u
BIN=$1; OUT=$2; mkdir -p "$OUT"
NET=${NET_TEST_BASE:-127.0.1}; WEB=${NET_TEST_PORT:-18080}; A=$NET.1; B=$NET.2
if curl -s -m 2 -o /dev/null "http://$A:$WEB/" || curl -s -m 2 -o /dev/null "http://$B:$WEB/"; then
  echo "FAIL another program answers on $A or $B port $WEB (a second run?): set NET_TEST_BASE"; exit 1
fi
fail=0
ok()  { echo "PASS $1"; }
bad() { echo "FAIL $1"; fail=1; }
udp() { python3 -I -c 'import socket,sys
s=socket.socket(socket.AF_INET,socket.SOCK_DGRAM); s.settimeout(2)
s.sendto(sys.argv[2].encode(),(sys.argv[1],1799))
try: print(s.recvfrom(100)[0].decode())
except Exception: print("no answer")' "$1" "$2"; }

"$BIN" --dir="$OUT/a" --net_addr=$A --net_port_80=$WEB >"$OUT/a.log" 2>&1 & PA=$!
"$BIN" --dir="$OUT/b" --net_addr=$B --net_port_80=$WEB >"$OUT/b.log" 2>&1 & PB=$!
for i in $(seq 50); do [[ $(grep -l listening "$OUT/a.log" "$OUT/b.log" 2>/dev/null | wc -l) == 2 ]] && break; sleep 0.1; done

for n in $A $B; do
  r=$(curl -s -m 5 "http://$n:$WEB/")
  [[ "$r" == "node $n from 127.0.0.1 status 3 events 3" ]] && ok "page of $n: $r" || bad "page of $n: $r"
done
grep -q "^localhost 1 127.0.0.1$" "$OUT/a.log" && ok "name lookup" || bad "name lookup: $(grep ^localhost "$OUT/a.log")"
r=$(grep "^lwip" "$OUT/a.log" | tr '\n' ';')
[[ "$r" == "lwip localhost 0 127.0.0.1;lwip unknown -16;lwip literal 1 0;" ]] && ok "lwIP name lookup, unknown name and literal address" || bad "lwIP lookup: $r"
r=$(curl -s -m 5 -d 'call=XX0XXX-1&txt=hello' "http://$A:$WEB/save")
[[ "$r" == "saved call=XX0XXX-1&txt=hello" ]] && ok "form post" || bad "form post: $r"
n=$(curl -s -m 20 "http://$A:$WEB/big" | wc -c)
[[ "$n" == 300000 ]] && ok "long answer, $n bytes" || bad "long answer, $n bytes"
n=$(curl -s -m 20 "http://$A:$WEB/raw" | wc -c)
[[ "$n" == 300000 ]] && ok "long answer through send(), $n bytes" || bad "long answer through send(), $n bytes"
curl -s -m 5 "http://$A:$WEB/rawbig" | head -c 100 >/dev/null  # browser closes early
r=$(curl -s -m 5 "http://$A:$WEB/")
[[ "$r" == node* ]] && ok "node alive after an early close" || bad "node dead after an early close"
# A browser that goes away in the middle of its request is noticed at once; one that stays is not taken for gone.
half() { python3 -I -c 'import socket,sys
s=socket.create_connection((sys.argv[1],int(sys.argv[2]))); s.settimeout(10); s.send(b"GET /half")
if sys.argv[3]=="stay": s.recv(1)   # until the node gives up and closes' $A $WEB "$1"; sleep 0.3; }
half go
[[ $(grep "^half request" "$OUT/a.log" | tr '\n' ';') == "half request, other side closed;" ]] && ok "a closed connection is seen as closed" || bad "closed connection: $(grep '^half' "$OUT/a.log" | tr '\n' ';')"
half stay
[[ $(grep "^half request" "$OUT/a.log" | tail -1) == "half request, other side open" ]] && ok "control: an open connection is not seen as closed" || bad "control: open connection: $(grep '^half' "$OUT/a.log" | tail -1)"
for n in $A $B; do
  r=$(udp $n "ping-$n"); [[ "$r" == "ping-$n" ]] && ok "udp echo $n" || bad "udp echo $n: $r"
done

udp $B restart >/dev/null
for i in $(seq 50); do [[ $(grep -c listening "$OUT/b.log") == 2 ]] && break; sleep 0.1; done
r=$(curl -s -m 5 "http://$B:$WEB/")
[[ "$r" == node* ]] && ok "page answers again after the node restarted itself" || bad "no page after a restart: $(tail -1 "$OUT/b.log")"

# Controls: each must fail.
curl -s -m 2 "http://$A:80/" >/dev/null && bad "control: port 80 answers, the port setting is not used" || ok "control: nothing on port 80"
curl -s -m 2 "http://$NET.3:$WEB/" >/dev/null && bad "control: a third address answers, the address setting is not used" || ok "control: nothing on a third address"
"$BIN" --dir="$OUT/c" --net_addr=$A --net_port_80=$WEB >"$OUT/c.log" 2>&1; rc=$?
[[ $rc == 3 ]] && ok "control: a second node on the same address and port is refused ($(grep -c 'cannot open port' "$OUT/c.log") line)" || bad "control: second node on the same address, rc $rc"
"$BIN" --dir="$OUT/d" --net_off=1 >"$OUT/d.log" 2>&1; rc=$?
[[ $rc == 2 ]] && ok "control: net_off=1 keeps the node offline" || bad "control: net_off, rc $rc"

# The off switch. A simulated clock means a replay: the network is off unless the run says net_off=0.
# The probe asks node A for a TCP connection and sends it UDP, through the classes and on a plain socket.
probe() { d=$1; shift; "$BIN" --dir="$OUT/$d" --net_addr=$NET.4 --test_probe=$A --test_probe_port=$WEB "$@" >"$OUT/$d.log" 2>&1; grep -h "^probe\|network o" "$OUT/$d.log" | tr '\n' ';'; }
OFF="[NET ]...network off;probe status 0 open 0 connect 0 send 0 plain send 0 lookup 0;"
ON="[NET ]...network on;probe status 1 open 1 connect 1 send 1 plain send 1 lookup 1;"
r=$(probe f --clock=sim);             [[ "$r" == "$OFF" ]] && ok "simulated clock: network off, nothing reaches node A" || bad "simulated clock: $r"
r=$(probe g --net_off=1);             [[ "$r" == "$OFF" ]] && ok "net_off=1: network off, nothing reaches node A" || bad "net_off=1: $r"
r=$(probe h --clock=sim --net_off=0); [[ "$r" == "$ON" ]] && ok "control: simulated clock with net_off=0 reaches node A" || bad "control: sim with net_off=0: $r"
r=$(probe i);                         [[ "$r" == "$ON" ]] && ok "control: real clock reaches node A" || bad "control: real clock: $r"

"$BIN" --dir="$OUT/e" --net_addr=$NET.4 --net_port_80=$WEB --test_default_sigpipe=1 >"$OUT/e.log" 2>&1 & PE=$!
for i in $(seq 50); do grep -q listening "$OUT/e.log" 2>/dev/null && break; sleep 0.1; done
curl -s -m 5 "http://$NET.4:$WEB/rawbig" | head -c 100 >/dev/null; sleep 0.5
if kill -0 $PE 2>/dev/null; then bad "control: node survives an early close without the SIGPIPE setting"; udp $NET.4 quit >/dev/null; wait $PE
else wait $PE; ok "control: without the SIGPIPE setting an early close kills the node (rc $?)"; fi

udp $A quit >/dev/null; udp $B quit >/dev/null
wait $PA; ra=$?; wait $PB; rb=$?
[[ $ra == 0 && $rb == 0 ]] && ok "both nodes ended cleanly" || bad "node exit codes $ra $rb"
[[ $fail == 0 ]] && echo "ALL PASS" || echo "SOME FAILED"
exit $fail
