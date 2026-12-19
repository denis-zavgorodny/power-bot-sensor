#pragma once

#include <stdint.h>

// Turns noisy samples of a digital input into a stable state.
//
// A new level counts only after it has been seen continuously for
// `stableMs`. Any sample back at the current state cancels the pending
// change. Times are millis()-style counters; wrap-around is handled by
// unsigned subtraction.
class Debouncer {
public:
    Debouncer(bool initialState, uint32_t stableMs);

    // Feeds one sample taken at `nowMs`. Returns true when the stable
    // state has just changed.
    bool update(bool sample, uint32_t nowMs);

    bool state() const { return stable_; }

private:
    bool stable_;
    bool pending_;
    uint32_t pendingSinceMs_;
    uint32_t stableMs_;
};
