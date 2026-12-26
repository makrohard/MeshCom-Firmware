#!/usr/bin/env python3
"""fetch_pin.py ADDRESS COMMIT FOLDER: put the files of one commit of a git repository into FOLDER.

COMMIT is the full commit id (40 hex digits): git checks what arrives against it, so the id is the
proof that the files are the pinned ones. A FOLDER that holds that commit and nothing else is left alone,
so only the first build needs the network; one with a changed, missing or added file is made new. On
failure: one line "setup failed: ..." with the address and the first line of git's reason, exit code 1.
"""
import re
import shutil
import subprocess
import sys
from pathlib import Path


def fetch(address, commit, folder):
    """None when FOLDER holds the commit's files (fetched now or before), else the text of the failure."""
    if not re.fullmatch(r"[0-9a-f]{40}", commit):
        return f"'{commit}' is not a full commit id (40 hex digits)"
    call = "env -u GIT_DIR -u GIT_INDEX_FILE GIT_TERMINAL_PROMPT=0 git -C".split() + [folder]  # not a hook's repository
    state = [subprocess.run([*call, *words.split()], capture_output=True, text=True, check=False)
             for words in ("rev-parse HEAD", "status --porcelain --ignored --untracked-files=normal")]
    if (Path(folder) / ".git").exists() and [(s.returncode, s.stdout) for s in state] == [(0, commit + "\n"), (0, "")]:
        return None
    shutil.rmtree(folder, ignore_errors=True)
    Path(folder).mkdir(parents=True)
    for words in (["init", "-q"], ["fetch", "-q", "--depth=1", address, commit], ["checkout", "-q", "FETCH_HEAD"]):
        git = subprocess.run([*call, *words], capture_output=True, text=True, check=False)
        if git.returncode != 0:
            reason = git.stderr.strip().splitlines() or ["git said nothing"]
            return f"cannot get commit {commit} from {address}: {reason[0]}"
    return None


if __name__ == "__main__":
    if len(sys.argv) != 4:
        sys.exit(__doc__.split("\n")[0])
    failure = fetch(*sys.argv[1:])
    if failure:
        sys.exit(f"setup failed: {failure}")
