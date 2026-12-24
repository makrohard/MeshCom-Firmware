# Licences of what port/radio uses
- Mbed TLS (system library `libmbedcrypto`, here 3.6.7): Apache-2.0 OR GPL-2.0-or-later. Used for the HMAC-SHA256
  their glue calls (`<mbedtls/md.h>`); linked, not copied. Debian/Raspberry Pi OS package: libmbedtls-dev.
- meshcom-loraham-bridge (ours, MIT): only run by the test, not linked.
- socat (GPL-2.0): only run by the test.
- Planned for RadioLib.h: RadioLib by Jan Gromes, MIT (the version MeshCom's platformio.ini names).
