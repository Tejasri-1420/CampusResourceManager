// backend/src/security/LoginThrottle.cpp
#include "security/LoginThrottle.hpp"

#include <utility>

#include "exceptions/AppException.hpp"

namespace crm::security {

LoginThrottle::LoginThrottle(int maxFailures, std::chrono::minutes window,
                             std::chrono::minutes lockout, NowFunction now)
    : maxFailures_(maxFailures), window_(window), lockout_(lockout), now_(std::move(now)) {}

void LoginThrottle::checkAllowed(const std::string& key) {
    std::lock_guard<std::mutex> guard(mutex_);
    const auto found = attempts_.find(key);
    if (found == attempts_.end()) return;

    const auto now = now_();
    if (now < found->second.lockedUntil) {
        const auto minutesLeft =
            std::chrono::duration_cast<std::chrono::minutes>(found->second.lockedUntil - now).count() + 1;
        throw exceptions::TooManyRequestsException(
            "Too many failed login attempts. Try again in " + std::to_string(minutesLeft) +
            " minute(s).");
    }
    // An old lock or old failures have expired: start fresh.
    if (now - found->second.firstFailure > window_) attempts_.erase(found);
}

void LoginThrottle::recordFailure(const std::string& key) {
    std::lock_guard<std::mutex> guard(mutex_);
    const auto now = now_();
    Attempts& entry = attempts_[key];  // operator[] inserts a default entry if missing
    if (entry.failures == 0 || now - entry.firstFailure > window_) {
        entry.failures = 0;
        entry.firstFailure = now;
    }
    if (++entry.failures >= maxFailures_) entry.lockedUntil = now + lockout_;
}

void LoginThrottle::recordSuccess(const std::string& key) {
    std::lock_guard<std::mutex> guard(mutex_);
    attempts_.erase(key);
}

}  // namespace crm::security
