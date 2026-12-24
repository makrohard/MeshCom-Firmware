# Licences of what the air uses

| What | Where | Licence | Changed |
|---|---|---|---|
| meshcom-loraham-bridge v0.4.0, commit 609fcab (ours): XR session + connection, auth, airtime, clock, log, its copy of the XR protocol code | not in this tree: the build fetches the repository at the commit the file `PIN` names into `.pio/pins/bridge` (`tools/fetch_pin.py`) and builds six source files of it | MIT (`LICENSE`, `THIRD_PARTY_NOTICES.md` there) | no |
| MeshCom-Firmware `lib/external_radio_protocol`, `lib/external_radio_tcp` | `firmware/` of this tree, used by the cable (`src/cable.cpp`) | MIT | no |
| OpenSSL libcrypto (system) | linked by the bridge's auth code | Apache-2.0 | no |
