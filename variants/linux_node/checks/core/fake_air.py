#!/usr/bin/env python3
"""A stand-in for the air's clock: fake_air.py <unix socket path> <number of nodes> [<free window in us>].

Waits for all nodes, says GO to each, then always lets the node with the earliest `WAIT <until>` go, at that
time. With a free window it says `GO <now> <now + window>` (the node may run that far without asking), without
one the older `GO <now>`. Prints the number of WAIT lines it got, and `order ok` when no node ever got a time
earlier than one given before."""
import os
import socket
import sys

path, count = sys.argv[1], int(sys.argv[2])
window = int(sys.argv[3]) if len(sys.argv) > 3 else 0
waits = 0


def go(link):
    link.write(f"GO {now} {now + window}\n" if window else f"GO {now}\n")
    link.flush()


server = socket.socket(socket.AF_UNIX)
server.bind(path)
server.listen(count)
now = 1_000_000  # air time is not node time: a node counts from its first GO
nodes = {}
for _ in range(count):
    conn = server.accept()[0]
    nodes[conn.makefile("rw")] = None
for link in nodes:
    go(link)
ok = True
while nodes:
    for link in [l for l, until in nodes.items() if until is None]:
        line = link.readline()
        if not line.startswith("WAIT "):
            del nodes[link]  # the node ended
            continue
        nodes[link] = int(line.split()[1])
        waits += 1
    if not nodes:
        break
    link = min(nodes, key=nodes.get)
    ok = ok and nodes[link] >= now
    now = max(now, nodes[link])
    try:
        go(link)
    except BrokenPipeError:
        del nodes[link]
        continue
    nodes[link] = None
os.unlink(path)
print(f"waits {waits}")
print("order ok" if ok else "order BROKEN")
