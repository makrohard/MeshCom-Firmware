"""fake_daemon.py: simulated LoRaHAM daemons behind real bridges, for checks/radio.py. Test code only.

The daemon itself is not ours to copy: this starts LHPC's own stand-in (class FakeLoRaHAMDaemon in
lhpc/data/meshcore_host/tests of a loraham-pi-control checkout, MIT), one per name, and wires them
like one radio channel: what one bridge sends, every other daemon hands to its bridge.

    fake_daemon.py <loraham-pi-control checkout> <name> [<name> ...]

It prints   sockets <name> <data socket> <conf socket>   once per name, then `ready`
            tx <name> <hex>                              each frame a bridge gave its daemon to send
and reads   rx <name> <hex> <rssi dBm> <snr dB>          that daemon hands this frame to its bridge
            wire off | wire <rssi dBm> <snr dB>          how sent frames reach the others (start: -90 5);
                                                         it prints the line again when it counts
It ends at the end of its input or at SIGTERM, and takes its sockets along.
"""
import asyncio
import signal
import sys


async def main(checkout, names):
    host = f"{checkout}/lhpc/data/meshcore_host"
    sys.path[:0] = [host, f"{host}/tests"]
    from fake_loraham_daemon import FakeLoRaHAMDaemon  # noqa: PLC0415  the path is known only here

    daemons = {name: FakeLoRaHAMDaemon(".") for name in names}
    wire = [-90.0, 5.0]  # empty = off

    async def hand(name, frame, rssi, snr):
        try:
            await daemons[name].send_rx(frame, rssi_cdbm=round(rssi * 100), snr_cdb=round(snr * 100))
        except RuntimeError:
            print(f"lost {name}: no bridge is connected", flush=True)

    def sender(name):
        async def sent(frame):
            print(f"tx {name} {frame.hex()}", flush=True)
            for other in names:
                if other != name and wire:
                    await hand(other, frame, *wire)
        return sent

    for name, daemon in daemons.items():
        daemon.on_tx = sender(name)
        await daemon.start()
        print(f"sockets {name} {daemon.data_socket} {daemon.config_socket}", flush=True)
    print("ready", flush=True)

    loop = asyncio.get_running_loop()
    lines = asyncio.StreamReader()
    await loop.connect_read_pipe(lambda: asyncio.StreamReaderProtocol(lines), sys.stdin)
    loop.add_signal_handler(signal.SIGTERM, lines.feed_eof)
    while line := await lines.readline():
        words = line.decode().split()
        if words[:1] == ["rx"]:
            await hand(words[1], bytes.fromhex(words[2]), float(words[3]), float(words[4]))
        elif words[:1] == ["wire"]:
            wire[:] = [] if words[1] == "off" else [float(words[1]), float(words[2])]
            print(*words, flush=True)
    for daemon in daemons.values():
        await daemon.close()


if __name__ == "__main__":
    if len(sys.argv) < 3:
        sys.exit(__doc__)
    asyncio.run(main(sys.argv[1], sys.argv[2:]))
