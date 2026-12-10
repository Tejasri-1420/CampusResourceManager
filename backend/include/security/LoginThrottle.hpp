// backend/include/security/LoginThrottle.hpp
//
// Slows down password guessing ("brute force"): after `maxFailures` wrong
// passwords for one email within `window`, that email is locked for
// `lockout` - even the correct password is refused until it ends.
//
// Data structure: std::map<email, Attempts> (a balanced binary search
// tree): find/insert/erase are O(log n). A std::mutex protects it because
// login requests arrive on several threads at once.
//
// The clock is passed in as a function so the tests can move time forward
// instantly instead of waiting 15 real minutes.
#pragma once

#include <chrono>
#include <functional>
#include <map>
#include <mutex>
#include <string>

namespace crm::security {

class LoginThrottle {
public:
    using Clock = std::chrono::steady_clock;
    using NowFunction = std::function<Clock::time_point()>;

    LoginThrottle(int maxFailures = 5, std::chrono::minutes window = std::chrono::minutes(15),
                  std::chrono::minutes lockout = std::chrono::minutes(15),
                  NowFunction now = [] { return Clock::now(); });

    // Throws TooManyRequestsException (429) while `key` is locked.
    void checkAllowed(const std::string& key);
    void recordFailure(const std::string& key);
    void recordSuccess(const std::string& key);  // forgets earlier failures

private:
    struct Attempts {
        int failures = 0;
        Clock::time_point firstFailure{};
        Clock::time_point lockedUntil{};
    };

    int maxFailures_;
    std::chrono::minutes window_;
    std::chrono::minutes lockout_;
    NowFunction now_;
    std::map<std::string, Attempts> attempts_;
    std::mutex mutex_;
};

}  // namespace crm::security
