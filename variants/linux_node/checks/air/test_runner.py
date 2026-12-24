#!/usr/bin/env python3
"""test_runner.py: the mesh runner on stand-in nodes, each check next to its control.

  test_runner.py BUILD_DIR SCRATCH_DIR

BUILD_DIR holds meshcom-air and air-standin. Every control is the good test meshes/line3.mesh
with one thing broken; the runner must fail on it and name the reason.

Last, the clock's free time (top of src/main.cpp): nodes that ask the air every millisecond
must give the same result as the good run; the control is a node that takes more free time
than the air grants, it must give another result.
"""
import os
import shutil
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "tools"))
sys.dont_write_bytecode = True  # no compiled copy of the runner beside the source
from run_mesh import first_difference  # the runner's own comparison of two runs

RUNNER = os.path.join(HERE, "..", "tools", "run_mesh.py")
MESHES = os.path.join(HERE, "..", "meshes")


def run(build, mesh, run_dir, *more):
    done = subprocess.run([sys.executable, RUNNER, mesh, "--dir", run_dir, "-D", "bin=" + build, *more],
                          stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, check=False)
    return done.returncode, done.stdout


def broken_copy(scratch, name, change):
    """A copy of meshes/ in scratch/name with change(text of line3.layout, text of line3.mesh) applied."""
    folder = os.path.join(scratch, name)
    shutil.rmtree(folder, ignore_errors=True)
    os.makedirs(folder)
    with open(os.path.join(MESHES, "line3.layout"), encoding="utf-8") as handle:
        layout = handle.read()
    with open(os.path.join(MESHES, "line3.mesh"), encoding="utf-8") as handle:
        mesh = handle.read()
    layout, mesh = change(layout, mesh)
    with open(os.path.join(folder, "line3.layout"), "w", encoding="utf-8") as handle:
        handle.write(layout)
    with open(os.path.join(folder, "line3.mesh"), "w", encoding="utf-8") as handle:
        handle.write(mesh)
    return os.path.join(folder, "line3.mesh")


def swap(text, old, new):
    assert text.count(old) == 1, f"the good test no longer holds '{old}'"
    return text.replace(old, new)


def main():
    if len(sys.argv) != 3:
        print(__doc__, file=sys.stderr)
        return 2
    build, scratch = os.path.abspath(sys.argv[1]), os.path.abspath(sys.argv[2])
    cases = [
        # (name, change, more runner arguments, exit code wanted, text wanted in the output)
        ("good", lambda layout, mesh: (layout, mesh), ["--replay"], 0,
         "ok   replay: both runs gave the same"),
        # C is switched on 2 s later, so its text no longer meets A's at B (in the good run they collide).
        ("late-start",
         lambda layout, mesh: (swap(layout, "node C\n", "node C start=2000\n"),
                               swap(swap(swap(mesh, "expect 2 air.log LOST B why=collision", "expect 0 air.log LOST B"),
                                         "expect 0 B.out RX A-again", "expect 1 B.out RX C-into-A"),
                                    "expect 1 air.log RX B from=A", "expect 2 air.log RX B from=A")),
         [], 0, "ok   expect 1 B.out RX C-into-A"),
        # A and B no longer hear each other: the expectations must notice.
        ("control-no-link", lambda layout, mesh: (swap(layout, "link A B rssi=-90 snr=8\n", ""), mesh), [], 1,
         "FAIL expect 1 air.log RX B from=A"),
        # A node with randomness outside the one seed (its process id as text): replay must notice.
        ("control-no-replay",
         lambda layout, mesh: (layout, swap(mesh, "run {bin}/air-standin",
                                            "run sh -c 'exec \"$0\" \"$@\" --send 5000:pid-$$' {bin}/air-standin")),
         ["--replay"], 1, "FAIL replay: the two runs differ at air.log"),
        # A node that ends at once: the run must fail on it, not wait for the air.
        ("control-node-ends", lambda layout, mesh: (layout, mesh + "args C --no-such-option\n"), [], 1,
         "FAIL node C ended before the air"),
        # A node that says it uses the PC's network (the start line of meshcom-node with the network on).
        ("control-network-on",
         lambda layout, mesh: (layout, swap(mesh, "run {bin}/air-standin",
                                            "run sh -c 'echo \"[NET ]...network on\" >&2; exec \"$0\" \"$@\"' "
                                            "{bin}/air-standin")),
         [], 1, "FAIL node A has the real network on"),
        # A layout the air does not understand.
        ("control-bad-layout", lambda layout, mesh: (layout + "lnik A C\n", mesh), [], 1,
         "FAIL the air did not start"),
    ]
    failed = 0
    for name, change, more, want_code, want_text in cases:
        mesh = broken_copy(scratch, name, change)
        code, output = run(build, mesh, os.path.join(scratch, name), *more)
        holds = code == want_code and want_text in output
        failed += not holds
        print(f"{'ok  ' if holds else 'FAIL'} {name}: exit code {code} (wanted {want_code}), "
              f"output {'holds' if want_text in output else 'lacks'} '{want_text}'")
        if not holds:
            print(output)
    good_run = os.path.join(scratch, "good", "run")
    for name, window, want_same in (("clock-every-ms", 0, True), ("control-clock-overrun", 500, False)):
        mesh = broken_copy(scratch, name, lambda layout, mesh, window=window: (
            layout, swap(mesh, "{node}.clock\n", "{node}.clock --window " + str(window) + "\n")))
        run(build, mesh, os.path.join(scratch, name))
        where = first_difference(good_run, os.path.join(scratch, name, "run"))
        holds = (where is None) == want_same
        failed += not holds
        print(f"{'ok  ' if holds else 'FAIL'} {name}: against the good run: "
              f"{'the same result' if where is None else 'differs at ' + where} "
              f"(wanted {'the same' if want_same else 'a difference'})")
    print("PASS" if not failed else f"FAIL ({failed})")
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
