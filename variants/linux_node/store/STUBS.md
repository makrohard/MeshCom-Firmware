# store: what a user does not get
- Storage figures (`--info`, `nvs_get_stats`, `freeEntries`): used = namespaces + keys, total fixed at 65536, free = the rest (0 from 65536 used on). The disk is the real limit, not these figures.
- Update from the node's own web page or `--safeboot`: refused ("nopart"), a PC node has no flash partitions. The program is updated like any PC program (LHPC).
- Info page, update row: no image id ("img" is left out), so the page cannot tell an installed update from a plain restart.
- Files (SPIFFS, LittleFS, SD): none. The headless firmware uses none; only the `File`/`FS` class declarations exist.
