// sim_backend.h — one node's radio at the simulated air.
//
// The bridge's XR session drives a RadioBackend; at a real bridge that is the
// LoRaHAM daemon, here it is this class, which hands frames to the shared Air.
// Results go back to the session only from poll(), as the bridge's rules ask.
#ifndef AIR_SIM_BACKEND_H
#define AIR_SIM_BACKEND_H

#include <deque>
#include <vector>

#include "air.h"
#include "backend/radio_backend.h"
#include "util/clock.h"

namespace air {

// The one time of the air, in microseconds. The main loop sets it: virtual
// time in a replay, the PC's monotonic clock otherwise.
class AirClock final : public mebridge::Clock {
public:
    uint64_t now_us = 0;
    uint64_t now_ms() const override { return now_us / 1000; }
};

class SimBackend final : public mebridge::RadioBackend {
public:
    SimBackend(Air& air, int node, const AirClock& clock) : air_(air), node_(node), clock_(clock) {}

    // From the air (through the main loop's Air::Sink).
    void air_rx(int16_t rssi_cdbm, int16_t snr_cdb, const std::vector<uint8_t>& data);
    void air_tx_done();
    // True if poll() has something to hand to the session right now.
    bool has_work() const { return cfg_pending_ || busy_pending_ || done_pending_ || !rx_.empty(); }

    void set_sink(mebridge::BackendSink* sink) override { sink_ = sink; }
    uint32_t begin_configure(const extradio::RadioConfig& requested) override;
    void start() override {}
    void stop() override;
    bool ready() const override { return configured_; }
    uint64_t next_deadline_ms() const override {
        return has_work() ? clock_.now_ms() : UINT64_MAX;
    }
    bool submit_tx(const uint8_t* data, size_t len) override;
    uint64_t tx_ceiling_ms(size_t len) const override;
    void abandon_pending_tx() override;
    void poll() override;

private:
    Air& air_;
    const int node_;
    const AirClock& clock_;
    mebridge::BackendSink* sink_ = nullptr;
    bool configured_ = false;
    extradio::RadioConfig cfg_{};
    bool cfg_pending_ = false;
    uint32_t cfg_token_ = 0;
    bool tx_in_flight_ = false;  // the session waits for a result
    bool busy_pending_ = false;  // ... and it will be "channel busy"
    bool done_pending_ = false;  // ... and it will be "success"
    std::deque<mebridge::RxEvent> rx_;
};

}  // namespace air

#endif  // AIR_SIM_BACKEND_H
