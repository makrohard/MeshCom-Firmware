# The radio seam (decided by node3 and air, 2026-12-24)

**One seam for simulated air, bridge and real radio: the node speaks MeshCom's own external-radio protocol
(XR version 0x01, firmware/lib/external_radio_protocol) as a client over one byte stream.** On the other end
is the air, or our bridge (meshcom-loraham-bridge, real radio through the LoRaHAM daemon). The node cannot
tell them apart.

## The reason
XR is the only radio seam that already exists in MeshCom's own tree (merged, with their tests). The node
needs no new radio code and none of their files changes; XR carries what an air needs (the radio setting per
node for time on air, RSSI/SNR per received frame, a TX result including "channel busy"); and our bridge
already ends it on a real radio. UDP (proposed in their discussion 1216) would be a second, new radio backend
in their files, or a fake LoRa chip below RadioLib, plus own framing and ordering, for the same job: loss and
delay are made by the air, not by the transport.

## What the node side is
- Their `src/esp32/external_radio_glue.cpp` and `lib/external_radio_{protocol,tcp,txq}`: compiled unchanged.
- Ours, `port_radio` (about 150 lines): where this node's air or bridge is.
  - `radio=unix:<path>`: the air for replay. A write to a Unix socket is in the peer's queue when send()
    returns, so the air sees every frame of a step before it moves the clock. (Tried first: TCP plus
    "wait until the send queue is empty". air measured 40-90 ms real time per write on loopback, delayed
    ACK. Dropped.)
  - `radio=tcp:<ipv4>:<port>`: the bridge, or the air in real time, or another host.
  - `radio_password_file=<path>`: optional, the bridge's own file rule.
  - no `radio=`: the node runs without a radio (their glue retries quietly).
- How, without changing their file: the glue has host and port fixed at build time and opens a TCP socket.
  `port_radio.h` (force-included) gives it a placeholder address, 0.0.0.1 port 1; the program is linked with
  `-Wl,--wrap=connect` and `port_radio.cpp` sends that one connection to the node's real target. Every other
  connect() of the program passes through untouched. `port_radio_init()` runs once in main() before setup().
- The air's clock rule (top of port/air/src/main.cpp): after the node wrote to the radio socket it tells
  the air's clock before its own time moves. The glue calls `send()` itself, so the program is also linked
  with `-Wl,--wrap=send`: after each write on the glue's socket ours calls the core's
  `port_clock_radio_wrote()`. Every other send() passes through untouched.
- Their weak `externalRadioNetworkReady()` (means Wi-Fi) is answered by ours: always true.
- SIGPIPE is ignored: their send() has no MSG_NOSIGNAL (lwIP needs none).

## What the other side must do (air, bridge)
- One listener per node; HELLO carries no node id.
- Only the server sends PING. The node's timeouts (connect 5 s, handshake 3 s, config 5 s, TX result 8 s,
  reconnect 1-30 s) all run on millis(), so on the node's one clock.
- One TX in flight per node; the server holds TX_RESULT back for the time on air.

## Timing against the emulator
The bridge's own defaults (PING every 15 s, PONG within 10 s) hold: 35 s of silence, one connection. Nothing
of the emulator's allowances is needed. The control shows what the emulator did: a node that does not run
its loop for 6 s loses a link with short keepalive times.

## Limits
- Their start line always says "auth=password": the glue gets a password pointer from us also when the
  password is empty. The bridge's line shows the truth ("auth=open").
- With XR the firmware's own channel access (CAD, listen before talk through RadioLib) is not run; the air
  or the bridge says "busy". Relays, duplicates, ACKs and the store node sit above it and are covered.
- The log line of their glue shows the placeholder ("bridge 0.0.0.1:1"); the real target is in our line
  `[RADIO] air or bridge at ...`.

## Smallest change in their file that would remove our trick (listed, NOT made)
`external_radio_glue.cpp`: take host/port (and password) from a weak function like the weak
`externalRadioNetworkReady()` already there, and accept a Unix socket path as host. About 15 lines. Then the
placeholder, the wrap of connect() and `port_radio_init()` go away. A second weak function called after each
write (or the write itself behind a weak function) would remove the wrap of send() too.

## Proof
`test/run_test_radio.sh`: their radio files on port_core against the real bridge 609fcabca (v0.4.0, its fake
radio: no daemon, no RF): 17 checks, 10 of them controls that must fail. Not covered there: a received frame
(the bridge's fake radio never receives; comes with the air), the daemon behind the bridge (this PC's own
LHPC is not touched).

`test/run_node_radio.sh` (joined build, `-DBRIDGE_BIN=...`): the real node against the same bridge, 12 checks:
it links with the power of its settings (14 dBm), links again after the firmware's own restart, a position
report and a text typed on the console are sent and the bridge's answer reaches the firmware ("RF-sent");
controls: a bridge that allows only 10 dBm gives no radio, no bridge at all, a node without callsign.

