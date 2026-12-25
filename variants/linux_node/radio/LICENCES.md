# Licences of what radio uses
- Mbed TLS (system library `libmbedcrypto`, here 3.6.7): Apache-2.0 OR GPL-2.0-or-later. Used for the HMAC-SHA256
  their glue calls (`<mbedtls/md.h>`); linked, not copied. Debian/Raspberry Pi OS package: libmbedtls-dev.
- meshcom-loraham-bridge (ours, MIT): only run by the checks, not linked.
- loraham-pi-control (ours, MIT): its stand-in of the LoRaHAM daemon is only run by the checks, not copied.
- RadioLib 7.6.0 by Jan Gromes, MIT: compiled in unchanged, because the firmware's files name its types; no chip
  is driven.
