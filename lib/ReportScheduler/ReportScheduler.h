#pragma once

#include <stdint.h>

// Decides when the sensor should send its state to the server.
//
// - Right after start and after every state change: at once.
// - After a successful send: again in `heartbeatMs`.
// - After a failed send: again after a back-off that starts at `retryMinMs`
//   and doubles up to `retryMaxMs`; a success resets it.
//
// Only the current state is ever sent, so there is no queue. Times are
// millis()-style counters; wrap-around is handled by unsigned subtraction.
class ReportScheduler {
public:
    ReportScheduler(uint32_t heartbeatMs, uint32_t retryMinMs, uint32_t retryMaxMs);

    // Starts the clock for msSinceLastSuccess() and asks for a first send.
    void begin(uint32_t nowMs);

    // Asks for a send as soon as possible (the state changed).
    void requestNow();

    bool isDue(uint32_t nowMs) const;

    void onSuccess(uint32_t nowMs);
    void onFailure(uint32_t nowMs);

    // Time since the last successful send, or since begin() if none yet.
    uint32_t msSinceLastSuccess(uint32_t nowMs) const;

    // True when the last attempt failed.
    bool isFailing() const { return failing_; }

private:
    uint32_t heartbeatMs_;
    uint32_t retryMinMs_;
    uint32_t retryMaxMs_;

    bool immediate_;
    bool failing_;
    uint32_t lastAttemptMs_;
    uint32_t waitMs_;
    uint32_t nextRetryMs_;
    uint32_t lastSuccessMs_;
};
