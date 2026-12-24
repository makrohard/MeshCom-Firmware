#!/usr/bin/env python3
"""test_cable.py: two airs joined by the cable, on the PC's clock (about 15 real seconds).

  test_cable.py BUILD_DIR SCRATCH_DIR

Air 1 has the nodes A and R, air 2 has B and R; the cable joins the two R. A stand-in at A
and one at B each send a text: with the cable each must hear the other's text, and the
control without the cable must hear nothing.
"""
import os
import shutil
import subprocess
import sys

RUN_MS = 6000
LAYOUT = "node {0}\nnode R\nlink {0} R rssi=-90 snr=8\n"


def one_run(build, folder, with_cable):
    """Runs both airs to their end; returns what the stand-ins at A and at B printed."""
    shutil.rmtree(folder, ignore_errors=True)
    started, airs = [], []
    try:
        for number, node in ((1, "A"), (2, "B")):
            air_dir = os.path.join(folder, f"air{number}")
            os.makedirs(air_dir)
            layout = os.path.join(air_dir, "layout")
            with open(layout, "w", encoding="utf-8") as handle:
                handle.write(LAYOUT.format(node))
            air = subprocess.Popen([os.path.join(build, "meshcom-air"), "--layout", layout, "--dir", air_dir,
                                    "--clock", "real", "--until", str(RUN_MS)],
                                   stdout=subprocess.PIPE, stderr=subprocess.DEVNULL)
            started.append(air)
            airs.append(air)
            if not air.stdout.readline().startswith(b"air ready"):
                raise RuntimeError("an air did not start")
        if with_cable:
            with open(os.path.join(folder, "cable.out"), "wb") as out:
                started.append(subprocess.Popen(
                    [os.path.join(build, "meshcom-air-cable"), "--a", f"unix:{folder}/air1/R.radio",
                     "--b", f"unix:{folder}/air2/R.radio"], stdout=out))
        outputs = []
        for number, node, send in ((1, "A", "1500:from-A-over-the-cable"), (2, "B", "3500:from-B-over-the-cable")):
            path = os.path.join(folder, node + ".out")
            outputs.append(path)
            with open(path, "wb") as out:
                started.append(subprocess.Popen(
                    [os.path.join(build, "air-standin"), "--radio", f"unix:{folder}/air{number}/{node}.radio",
                     "--send", send], stdout=out))
        for air in airs:
            air.wait(timeout=RUN_MS / 1000 + 30)
    finally:
        for proc in started:
            if proc.poll() is None:
                proc.terminate()
            proc.wait()
            if proc.stdout:
                proc.stdout.close()
    texts = []
    for path in outputs:
        with open(path, encoding="utf-8", errors="replace") as handle:
            texts.append(handle.read())
    return texts


def main():
    if len(sys.argv) != 3:
        print(__doc__, file=sys.stderr)
        return 2
    build, scratch = os.path.abspath(sys.argv[1]), os.path.abspath(sys.argv[2])
    failed = 0
    for name, with_cable in (("cable", True), ("control-no-cable", False)):
        at_a, at_b = one_run(build, os.path.join(scratch, name), with_cable)
        heard = ("from-B-over-the-cable" in at_a.split(), "from-A-over-the-cable" in at_b.split())
        sent = "SENT" in at_a and "SENT" in at_b  # in the control too: the stand-ins did send
        holds = sent and heard == (with_cable, with_cable)
        failed += not holds
        print(f"{'ok  ' if holds else 'FAIL'} {name}: both sent: {sent}; A heard B: {heard[0]}, B heard A: {heard[1]} "
              f"(wanted {with_cable})")
    print("PASS" if not failed else f"FAIL ({failed})")
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
