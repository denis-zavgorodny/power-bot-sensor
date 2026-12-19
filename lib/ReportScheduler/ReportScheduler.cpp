#include "ReportScheduler.h"

ReportScheduler::ReportScheduler(uint32_t heartbeatMs, uint32_t retryMinMs, uint32_t retryMaxMs)
    : heartbeatMs_(heartbeatMs),
      retryMinMs_(retryMinMs),
      retryMaxMs_(retryMaxMs),
      immediate_(true),
      failing_(false),
      lastAttemptMs_(0),
      waitMs_(0),
      nextRetryMs_(retryMinMs),
      lastSuccessMs_(0) {}

void ReportScheduler::begin(uint32_t nowMs) {
    immediate_ = true;
    failing_ = false;
    lastAttemptMs_ = nowMs;
    waitMs_ = 0;
    nextRetryMs_ = retryMinMs_;
    lastSuccessMs_ = nowMs;
}

void ReportScheduler::requestNow() {
    immediate_ = true;
}

bool ReportScheduler::isDue(uint32_t nowMs) const {
    return immediate_ || nowMs - lastAttemptMs_ >= waitMs_;
}

void ReportScheduler::onSuccess(uint32_t nowMs) {
    immediate_ = false;
    failing_ = false;
    lastAttemptMs_ = nowMs;
    waitMs_ = heartbeatMs_;
    nextRetryMs_ = retryMinMs_;
    lastSuccessMs_ = nowMs;
}

void ReportScheduler::onFailure(uint32_t nowMs) {
    immediate_ = false;
    failing_ = true;
    lastAttemptMs_ = nowMs;
    waitMs_ = nextRetryMs_;
    nextRetryMs_ = nextRetryMs_ >= retryMaxMs_ / 2 ? retryMaxMs_ : nextRetryMs_ * 2;
}

uint32_t ReportScheduler::msSinceLastSuccess(uint32_t nowMs) const {
    return nowMs - lastSuccessMs_;
}
