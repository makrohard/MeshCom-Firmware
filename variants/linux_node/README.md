# MeshCom as a Linux program

This folder builds MeshCom's own firmware sources, unchanged, as a normal Linux program (`meshcom-node`),
and a simulated air (`meshcom-air`) on which many such nodes form a mesh on one PC. No display, no Bluetooth.
Everything of it lies in `variants/linux_node/` and `test/test_softnode_*/`; no other file of MeshCom is
changed, and no environment here is in `default_envs`.

## Build
In a checkout of MeshCom that holds these two paths:

    pio run -e linux_node -e linux_air     # .pio/build/linux_node/meshcom-node, .pio/build/linux_air/meshcom-air
    pio test -e native_softnode            # the unit checks

Needs GCC, PlatformIO, git, and the development files of Mbed TLS and OpenSSL (libcrypto). The first build of
the air or of the unit checks fetches our bridge's sources at the commit in `PIN` (`air/LICENCES.md`).
Built on x86-64 and on aarch64 (Debian 13 userland, in emulation; not on a Raspberry Pi yet). On aarch64
the unit checks and a mesh of two nodes ran, not the whole of `tools/check`.

## Start a node
    meshcom-node --dir=<folder> [--seed=<n>] [--clock=real|sim|sim:unix:<path>] [--<key>=<value> ...]

One node is one process with its own folder; a second node needs a second folder. More settings go in
`<folder>/node.conf`, one `key=value` per line. `core/include/port.h` lists what every part gets from the core.
`--hang_s=<n>` (default 60, 0 = off; real clock only): a node whose running task has not let go for n
seconds in a row writes `node: task <name> has not let go for <n> s` and ends with exit 70. The line is
left out when the node's error output is a full pipe.
`--clock_start_ms=<n>` (default 0): the node's clock starts at n milliseconds, not at 0. It is there for
the checks; a node that restarts starts at 0 again.

The console is the node's standard input and output. A console line `@<ms> <text>` (a whole number, one
blank) is held until the node's clock shows `<ms>` milliseconds; then the firmware reads `<text>` as if it
was typed. Lines behind a held line wait too, and a line whose time is over is read at once. `<ms>` counts
in the air's clock when the node has one (`--clock=sim:unix:`), else it is what `millis()` shows. Under a
simulated clock such lines need a file as standard input (`< lines.txt`): from a pipe or a terminal the
same input would not give the same run, and the node ends with exit 70 at the first such line. A node
that restarts reads on where it stopped and reads a line it held at that moment again; from a pipe or a
terminal that line is lost.

## The parts
| Folder | What it is |
|---|---|
| `core/` | the Arduino, FreeRTOS and ESP32 names MeshCom calls; the node's folder, clock, seed and tasks |
| `net/` | network and web page on Linux sockets, address and ports per node |
| `store/` | saved settings and files in the node's folder |
| `radio/` | the node's side of the radio line (MeshCom's external-radio backend); `radio/SEAM.md` |
| `air/` | the simulated air and the cable to a real bridge |
| `tools/` | `check`, `size.py`, `run_mesh.py`, which runs a mesh from one text file of `meshes/`, and `fetch_pin.py`, which fetches a pinned commit for the build |
| `checks/` | the proofs `tools/check` runs |
| `platformio.ini`, `build.py`, `configuration.h` | the three environments, what they need beyond the ini, the board profile |

What is faked or missing and what that costs a user: the `STUBS.md` of each part. Licences of what is used
unchanged: the `LICENCES.md` of each part. Our own files: MIT, as MeshCom.

## Check
    variants/linux_node/tools/check quick      # on every commit
    variants/linux_node/tools/check full --bridge <binary> --lhpc <checkout>    # on every move of the pin

The check clones MeshCom at the commit the file `PIN` names, copies this repository's two paths over it,
builds there and runs the proofs. It fails when a path of ours exists in MeshCom's tree, when our
`platformio.ini` names a section that is not an environment of ours, when a size ceiling is passed
(`tools/size.py`), or when a file of MeshCom differs after build and proofs. `tools/check --help` has the rest.

One proof of `full` needs MeshCom as it runs on a board: `checks/interop.py` lets a Linux node and an emulator
node (MeshCom's ESP32 build in QEMU) send each other a message over the simulated air. The emulator is not part
of this tree. With `SOFTNODE_EMULATOR=<program that starts one emulator node>` in the environment the proof
runs. Without it the proof is skipped and its line still starts with "ok"; the reason is in its log,
`proofs-of-interop.log`. The file's first lines say how the program is called.

## Moving the pin
New commit in `PIN`, build, add a stand-in for each new ESP32 name MeshCom uses (with its cost in the part's
`STUBS.md`), compare `lib_deps` in `platformio.ini` with MeshCom's `[libs]` and `[esp32libs]`, then
`tools/check full`.
