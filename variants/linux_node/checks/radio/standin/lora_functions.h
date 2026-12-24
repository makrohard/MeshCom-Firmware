// Test stand-in for the firmware header of the same name: same signatures as firmware/src/lora_functions.h.
#pragma once
#include <cstdint>
void OnRxDone(uint8_t *payload, uint16_t size, int16_t rssi, int8_t snr);
bool externalTxResolveSuccess(uint32_t token);
bool externalTxResolveChannelBusy(uint32_t token);
bool externalTxResolveUncertain(uint32_t token);
bool externalTxPending(void);
uint32_t externalTxMarkPendingNext(uint8_t *out, uint16_t out_cap, uint16_t *out_len);
unsigned long externalTxBusyBackoffMs(void);
