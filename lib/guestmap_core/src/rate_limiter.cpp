#include "rate_limiter.h"

namespace guestmap {

RateLimiter::RateLimiter(int64_t cooldownSeconds, size_t maxClients)
    : cooldown_(cooldownSeconds), maxClients_(maxClients) {}

int64_t RateLimiter::retryAfter(const std::string& client, int64_t nowSeconds) const {
  const auto it = lastAction_.find(client);
  if (it == lastAction_.end()) return 0;
  const int64_t elapsed = nowSeconds - it->second;
  if (elapsed < 0) return cooldown_;  // clock went backwards; be conservative
  return elapsed >= cooldown_ ? 0 : cooldown_ - elapsed;
}

void RateLimiter::record(const std::string& client, int64_t nowSeconds) {
  if (maxClients_ == 0) return;
  if (lastAction_.size() >= maxClients_ && lastAction_.find(client) == lastAction_.end()) {
    makeRoom(nowSeconds);
  }
  lastAction_[client] = nowSeconds;
}

void RateLimiter::forgetExpired(int64_t nowSeconds) {
  for (auto it = lastAction_.begin(); it != lastAction_.end();) {
    if (nowSeconds - it->second >= cooldown_) {
      it = lastAction_.erase(it);
    } else {
      ++it;
    }
  }
}

void RateLimiter::makeRoom(int64_t nowSeconds) {
  forgetExpired(nowSeconds);
  // Still full (a burst of distinct clients): forget the oldest to stay bounded.
  while (lastAction_.size() >= maxClients_) {
    auto oldest = lastAction_.begin();
    for (auto it = lastAction_.begin(); it != lastAction_.end(); ++it) {
      if (it->second < oldest->second) oldest = it;
    }
    lastAction_.erase(oldest);
  }
}

}  // namespace guestmap
