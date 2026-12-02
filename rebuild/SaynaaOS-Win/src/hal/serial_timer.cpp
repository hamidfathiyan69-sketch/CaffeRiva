#include "saynaa/hal/serial_timer.hpp"

namespace saynaa::hal {

Timer::Timer() : bootTime_(std::chrono::steady_clock::now()) {}

void Timer::reset() {
    bootTime_ = std::chrono::steady_clock::now();
}

std::uint64_t Timer::ticks() const noexcept {
    const auto elapsedMs = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now() - bootTime_).count();
    return static_cast<std::uint64_t>((elapsedMs * kTickHz) / 1000);
}

double Timer::uptimeSeconds() const noexcept {
    const auto elapsedUs = std::chrono::duration_cast<std::chrono::microseconds>(
        std::chrono::steady_clock::now() - bootTime_).count();
    return static_cast<double>(elapsedUs) / 1'000'000.0;
}

SerialPort::SerialPort(const std::string& logFilePath) {
    setLogFile(logFilePath);
}

void SerialPort::setLogFile(const std::string& logFilePath) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (file_.is_open()) {
        file_.close();
    }
    if (!logFilePath.empty()) {
        file_.open(logFilePath, std::ios::out | std::ios::trunc | std::ios::binary);
    }
}

void SerialPort::writeChar(char c) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (c == '\f') {
        return;
    }
    ringBuffer_.push_back(c);
    if (ringBuffer_.size() > kMaxRingBytes) {
        ringBuffer_.erase(0, ringBuffer_.size() - kMaxRingBytes);
    }
    if (file_.is_open()) {
        file_.put(c);
        if (c == '\n') {
            file_.flush();
        }
    }
}

void SerialPort::writeString(std::string_view text) {
    for (char c : text) {
        writeChar(c);
    }
}

std::string SerialPort::recentLog() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return ringBuffer_;
}

} // namespace saynaa::hal
