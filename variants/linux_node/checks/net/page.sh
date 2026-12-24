#!/bin/bash
# Proof with MeshCom's own, unchanged web page in the joined program (meshcom-node): two nodes on
# one PC, each with its own folder and address. Checks the page, the login, saving a setting and
# sending a message; each check has a control that must fail. The nodes sit on 127.0.1.x, so nothing
# of them reaches a server outside the PC (only two name lookups do: MeshCom's server and NTP names).
# Usage: test/page.sh <path to meshcom-node> <scratch dir> [more node arguments]
# Two runs at the same time need different addresses: NET_TEST_BASE=127.0.7 (default 127.0.1, the
# nodes take .1 and .2 of it) and NET_TEST_PORT (default 18080) in the environment.
set -u
BIN=$1; OUT=$2; shift 2; EXTRA=("$@"); mkdir -p "$OUT"
# Both nodes start new: only what this script itself made in the scratch folder is removed.
rm -rf "$OUT/a" "$OUT/b"; rm -f "$OUT"/{a,b}.in "$OUT"/{a,b}.log "$OUT/jar" "$OUT/jar.bad"
NET=${NET_TEST_BASE:-127.0.1}; WEB=${NET_TEST_PORT:-18080}; A=$NET.1; B=$NET.2; PW=proof-pw
fail=0
ok()  { echo "PASS $1"; }
bad() { echo "FAIL $1"; fail=1; }
get() { curl -s -m 10 "$@"; }                       # body
code() { curl -s -m 10 -o /dev/null -w '%{http_code}' "$@"; }

# A node's console is its stdin: a fifo the script keeps open and writes commands to.
start() {  # <name> <address>
  [ -p "$OUT/$1.in" ] || mkfifo "$OUT/$1.in"
  "$BIN" --dir="$OUT/$1" --net_addr="$2" --net_port_80=$WEB "${EXTRA[@]}" <>"$OUT/$1.in" >>"$OUT/$1.log" 2>&1 &
  eval "PID_$1=$!"
}
say() { echo "$2" >"$OUT/$1.in"; sleep 0.3; }
up()  { for i in $(seq 100); do [ "$(code "http://$1:$WEB/")" != 000 ] && return 0; sleep 0.2; done; return 1; }
login() {  # <address> <password> <cookie jar>: prints the http code
  local n m; n=$(get "http://$1:$WEB/?loginnonce")
  m=$(printf %s "$n" | openssl dgst -sha256 -hmac "$2" | sed 's/.* //')
  code -c "$3" "http://$1:$WEB/?login=$n.$m"
}

[ "$(code "http://$A:$WEB/")$(code "http://$B:$WEB/")" = 000000 ] ||
  { echo "FAIL another program answers on $A or $B port $WEB (a second run?): set NET_TEST_BASE"; exit 1; }
start a $A; start b $B
# A fresh node serves its page at once: MeshCom's first-start state (no call sign yet) is access-point
# mode with the web server on. Once it has a call sign, MeshCom wants what a board wants: an SSID (any
# text of three letters or more; the PC is already on its network) and the web server switched on.
t0=$(date +%s.%N); up $A; t1=$(date +%s.%N)
echo "INFO seconds from a first start to the first page answer: $(echo "$t1 - $t0" | bc)"
say a "--setcall XX1AAA-1"; say b "--setcall XX1BBB-2"
for n in a b; do say $n "--setssid linux"; say $n "--setpwd linux"; say $n "--webserver on"; done
# MeshCom restarts the node by itself 15 s after the WiFi settings: wait for the second start of both.
for i in $(seq 150); do [[ $(grep -c "CLIENT STARTED" "$OUT/a.log") -ge 2 && $(grep -c "CLIENT STARTED" "$OUT/b.log") -ge 2 ]] && break; sleep 0.2; done
[[ $(grep -c "CLIENT STARTED" "$OUT/a.log") == 2 ]] && ok "node restarted itself after the WiFi settings" || bad "no restart after the WiFi settings"
up $A && up $B && ok "both pages answer" || bad "a page does not answer"

# 1 the page itself
r=$(get "http://$A:$WEB/")
[[ "$r" == *"<html"* && "$r" == *"XX1AAA-1 - Meshcom"* ]] && ok "page of $A is MeshCom's ($(echo "$r" | wc -c) bytes)" || bad "page of $A"
[ "$(code "http://$A:$WEB/mc.css")" = 200 ] && ok "style sheet" || bad "style sheet"
[ "$(code "http://$NET.3:$WEB/")" = 000 ] && ok "control: nothing on a third address" || bad "control: a third address answers"

# 2 login
say a "--webpwd $PW"
c=$(code "http://$A:$WEB/getparam/?setcall")
[ "$c" = 401 ] && ok "control: no value without a login (401)" || bad "control: without a login the node gives $c"
c=$(login $A wrong-pw "$OUT/jar.bad"); [ "$c" = 403 ] && ok "control: wrong password refused (403)" || bad "control: wrong password gives $c"
c=$(login $A "$PW" "$OUT/jar"); [ "$c" = 200 ] && grep -q mcs "$OUT/jar" && ok "login, session cookie set" || bad "login gives $c"
r=$(get -b "$OUT/jar" "http://$A:$WEB/getparam/?setcall")
[[ "$r" == *'"setcall":"XX1AAA-1"'* ]] && ok "value with the login: $r" || bad "value with the login: $r"

# 3 save a setting, read it back, still there after a restart, other node untouched
r=$(get -b "$OUT/jar" "http://$A:$WEB/setparam/?utcoffset=1.5")
[[ "$r" == *'"returncode":0'* ]] && ok "setting saved: $r" || bad "setting saved: $r"
r=$(get -b "$OUT/jar" "http://$A:$WEB/getparam/?utcoffset"); [[ "$r" == *'"utcoffset"'*1.5* ]] && ok "read back: $r" || bad "read back: $r"
c=$(code -b "$OUT/jar" "http://$A:$WEB/setparam/?nosuchname=1")
[ "$c" = 422 ] && ok "control: an unknown setting is refused (422)" || bad "control: unknown setting gives $c"
rb=$(get "http://$B:$WEB/getparam/?utcoffset"); [[ "$rb" != *1.5* ]] && ok "control: node $B keeps its own value: $rb" || bad "control: node $B changed: $rb"
kill $PID_a; wait $PID_a 2>/dev/null; t0=$(date +%s.%N); start a $A; up $A; t1=$(date +%s.%N)
echo "INFO seconds from start to the first page answer: $(echo "$t1 - $t0" | bc)"
c=$(login $A "$PW" "$OUT/jar"); r=$(get -b "$OUT/jar" "http://$A:$WEB/getparam/?utcoffset")
[[ "$c" = 200 && "$r" == *'"utcoffset"'*1.5* ]] && ok "after a restart: password and value kept: $r" || bad "after a restart: login $c, $r"

# 4 send a message
r=$(get -b "$OUT/jar" "http://$A:$WEB/?sendmessage&tocall=XX1BBB-2&message=page%20proof%2042")
[[ "$r" == *"sendmessage ok"* ]] && ok "message taken: $r" || bad "message: $r"
sleep 1; r=$(get -b "$OUT/jar" "http://$A:$WEB/?page=messages")
[[ "$r" == *"page proof 42"* ]] && ok "message shows in the page's own message list" || bad "message not in the message list"
c=$(code "http://$A:$WEB/?sendmessage&tocall=XX1BBB-2&message=no%20login")
r=$(get -b "$OUT/jar" "http://$A:$WEB/?page=messages")
[[ "$c" = 401 && "$r" != *"no login"* ]] && ok "control: no message without a login (401, not in the list)" || bad "control: message without a login: $c"

kill $PID_a $PID_b; wait 2>/dev/null
[[ $fail == 0 ]] && echo "ALL PASS" || echo "SOME FAILED"
exit $fail
