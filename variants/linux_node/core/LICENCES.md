# Licences of what port/core uses
- Own code in this folder: MIT, like MeshCom-Firmware.
- arduino-esp32 2.0.17, cores/esp32: WString, Print, Printable, Stream, StreamString, IPAddress, WCharacter,
  stdlib_noniso, pgmspace.h, binary.h. LGPL-2.1-or-later. Used unchanged, taken from the installed framework at
  build time (not copied into this tree). MeshCom's board builds link the same files.
- glibc, libstdc++, pthreads: the system's.
