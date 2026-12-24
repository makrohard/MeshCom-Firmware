# Licences of what port/air uses

| What | Where | Licence | Changed |
|---|---|---|---|
| meshcom-loraham-bridge v0.4.0, commit 609fcab (ours): XR session + connection, auth, airtime, clock, log, its copy of the XR protocol code | `third_party/meshcom-loraham-bridge/` (17 files of the repo, the rest left out) | MIT (`LICENSE`, `THIRD_PARTY_NOTICES.md` there) | no |
| MeshCom-Firmware `lib/external_radio_protocol`, `lib/external_radio_tcp` | `firmware/` of this tree, used by the stand-in (`test/standin.cpp`) and the cable (`src/cable.cpp`) | MIT | no |
| OpenSSL libcrypto (system) | linked by the bridge's auth code | Apache-2.0 | no |
