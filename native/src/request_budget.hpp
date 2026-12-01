#pragma once
#include <chrono>
#include <cstddef>
#include <functional>
#include <istream>
#include <stdexcept>
#include <string>

// One instance belongs to one CLI request, including all daughter channels.
// Poll callbacks never throw: they can safely cross the Rust C ABI.
class RequestBudget {
public:
    static constexpr std::size_t max_input_bytes = 1024 * 1024;
    static constexpr std::size_t max_channels = 128;
    static constexpr std::size_t max_samples = 10000;
    static constexpr std::size_t max_work = 50000000;
    static constexpr std::size_t max_result_bytes = 1024 * 1024;
    using Clock = std::chrono::steady_clock;
    explicit RequestBudget(Clock::time_point deadline = Clock::now() + std::chrono::seconds(30))
        : deadline_(deadline) {}

    static std::string read_input(std::istream& in) {
        std::string result;
        char c;
        while (in.get(c)) {
            if (result.size() == max_input_bytes)
                throw std::invalid_argument("request budget exceeded: input bytes");
            result.push_back(c);
        }
        if (in.bad()) throw std::invalid_argument("failed to read request");
        return result;
    }
    static void channels(std::size_t count) {
        if (count > max_channels)
            throw std::invalid_argument("request budget exceeded: channel count");
    }
    void samples(std::size_t count) { charge(samples_, count, max_samples, "samples"); }
    void retain(std::size_t bytes) { charge(results_, bytes, max_result_bytes, "retained results"); }
    void work(std::size_t units) { (void)cancelled(units); check(); }
    bool cancelled(std::size_t units = 1) {
        if (!reason_.empty()) return true;
        if (units > max_work - work_) reason_ = "numerical work";
        else { work_ += units; if (Clock::now() >= deadline_) reason_ = "deadline"; }
        return !reason_.empty();
    }
    void check() const {
        if (!reason_.empty()) throw std::invalid_argument("request budget exceeded: " + reason_);
    }
private:
    static void charge(std::size_t& used, std::size_t amount, std::size_t limit, const char* label) {
        if (amount > limit - used)
            throw std::invalid_argument(std::string("request budget exceeded: ") + label);
        used += amount;
    }
    Clock::time_point deadline_;
    std::size_t samples_ = 0, work_ = 0, results_ = 0;
    std::string reason_;
};
