#include "sim_backend.h"

#include <cstring>

namespace air {

void SimBackend::air_rx(int16_t rssi_cdbm, int16_t snr_cdb, const std::vector<uint8_t>& data) {
    if (!configured_ || data.size() > extradio::kMaxLoraPayload) return;
    mebridge::RxEvent ev;
    ev.rssi_cdbm = rssi_cdbm;
    ev.snr_cdb = snr_cdb;
    ev.len = static_cast<uint16_t>(data.size());
    std::memcpy(ev.data, data.data(), data.size());
    rx_.push_back(ev);
}

void SimBackend::air_tx_done() {
    // A frame the session gave up on (or of a client that left) ends without a result.
    if (tx_in_flight_ && !busy_pending_) done_pending_ = true;
}

uint32_t SimBackend::begin_configure(const extradio::RadioConfig& requested) {
    cfg_ = requested;
    cfg_pending_ = true;
    if (++cfg_token_ == 0) ++cfg_token_;  // 0 means "refused"
    return cfg_token_;
}

void SimBackend::stop() {
    air_.node_down(node_, clock_.now_us);
    configured_ = cfg_pending_ = false;
    tx_in_flight_ = busy_pending_ = done_pending_ = false;
    rx_.clear();
}

bool SimBackend::submit_tx(const uint8_t* data, size_t len) {
    if (!configured_ || tx_in_flight_) return false;
    tx_in_flight_ = true;
    busy_pending_ = !air_.tx(node_, data, len, clock_.now_us);
    return true;
}

uint64_t SimBackend::tx_ceiling_ms(size_t len) const {
    return time_on_air_us(cfg_, len) / 1000 + 1000;
}

void SimBackend::abandon_pending_tx() {
    tx_in_flight_ = busy_pending_ = done_pending_ = false;
}

void SimBackend::poll() {
    if (!sink_) return;
    if (cfg_pending_) {
        cfg_pending_ = false;
        configured_ = true;
        air_.node_up(node_, cfg_, clock_.now_us);
        sink_->on_configure_complete(cfg_token_, mebridge::ConfigureResult{true, cfg_});
    }
    if (busy_pending_ || done_pending_) {
        const mebridge::TxOutcome outcome =
            busy_pending_ ? mebridge::TxOutcome::ChannelBusy : mebridge::TxOutcome::Success;
        tx_in_flight_ = busy_pending_ = done_pending_ = false;
        sink_->on_tx_complete(outcome);
    }
    while (!rx_.empty() && sink_) {
        const mebridge::RxEvent ev = rx_.front();
        rx_.pop_front();
        sink_->on_rx(ev);
    }
}

}  // namespace air
