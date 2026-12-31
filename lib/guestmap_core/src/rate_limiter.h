#pragma once

// One action per client per cooldown period, with bounded memory.
// Client keys (visitor addresses) are held in RAM only, never persisted.

#include <cstddef>
#include <cstdint>
#include <string>
#include <unordered_map>

namespace guestmap {

class RateLimiter {
 public:
  RateLimiter(int64_t cooldownSeconds, size_t maxClients);

  // Seconds the client must wait, or 0 if it may act now. Doesn't record anything.
  int64_t retryAfter(const std::string& client, int64_t nowSeconds) const;

  // Records that the client acted now. Call only when the action succeeded.
  void record(const std::string& client, int64_t nowSeconds);

  // Forgets every client whose cooldown has passed. Call this regularly: it's what keeps
  // the About page's promise that addresses are held for only a minute or so.
  void forgetExpired(int64_t nowSeconds);

  size_t trackedClients() const { return lastAction_.size(); }

 private:
  int64_t cooldown_;
  size_t maxClients_;
  std::unordered_map<std::string, int64_t> lastAction_;

  void makeRoom(int64_t nowSeconds);
};

}  // namespace guestmap
