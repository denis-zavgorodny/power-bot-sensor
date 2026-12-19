#include "Debouncer.h"

Debouncer::Debouncer(bool initialState, uint32_t stableMs)
    : stable_(initialState),
      pending_(false),
      pendingSinceMs_(0),
      stableMs_(stableMs) {}

bool Debouncer::update(bool sample, uint32_t nowMs) {
    if (sample == stable_) {
        pending_ = false;
        return false;
    }

    if (!pending_) {
        pending_ = true;
        pendingSinceMs_ = nowMs;
    }

    if (nowMs - pendingSinceMs_ >= stableMs_) {
        stable_ = sample;
        pending_ = false;
        return true;
    }

    return false;
}
