#pragma once

#include <chrono>
#include <cstdint>
#include <fstream>
#include <mutex>
#include <string>
#include <string_view>

namespace saynaa::hal {

class Timer {
public:
    static constexpr std::uint32_t kTickHz = 100; // 100 Hz PIT model

    Timer();
    void reset();

    [[nodiscard]] std::uint64_t ticks() const noexcept;
    [[nodiscard]] double uptimeSeconds() const noexcept;

private:
    std::chrono::steady_clock::time_point bootTime_;
};

class SerialPort {
public:
    explicit SerialPort(const std::string& logFilePath = "serial.log");

    void setLogFile(const std::string& logFilePath);
    void writeChar(char c);
    void writeString(std::string_view text);
    [[nodiscard]] std::string recentLog() const;

private:
    std::ofstream file_;
    std::string ringBuffer_;
    static constexpr std::size_t kMaxRingBytes = 16384;
    mutable std::mutex mutex_;
};

} // namespace saynaa::hal
