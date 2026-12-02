#pragma once

#include <cstdint>
#include <deque>
#include <mutex>
#include <string>
#include <vector>

namespace saynaa::sys {

enum class ProcessState : std::uint8_t {
    Ready = 0,
    Running = 1,
    Sleeping = 2,
    Waiting = 3,
    Terminated = 4
};

struct Process {
    std::uint32_t pid{0};
    std::uint32_t ppid{0};
    std::string name;
    std::string cwd{"/"};
    ProcessState state{ProcessState::Ready};
    std::uint32_t sleepTicks{0};
    int exitCode{0};
    std::vector<std::string> argv;
};

// Faithful C++20 implementation of Saynaa OS's circular Round-Robin scheduler (sched_robin.c)
class RoundRobinScheduler {
public:
    RoundRobinScheduler() = default;

    std::uint32_t spawnProcess(
        std::string name,
        std::uint32_t ppid,
        std::string inheritedCwd,
        std::vector<std::string> argv);

    [[nodiscard]] Process* current() noexcept;
    [[nodiscard]] const Process* current() const noexcept;
    [[nodiscard]] Process* findByPid(std::uint32_t pid) noexcept;
    [[nodiscard]] bool exists(std::uint32_t pid) const noexcept;

    Process* scheduleNext() noexcept;
    void terminateProcess(std::uint32_t pid, int exitCode = 0);
    void reset();

    [[nodiscard]] std::vector<Process> snapshotProcesses() const;

private:
    std::deque<Process> ring_;
    std::uint32_t nextPid_{1};
    mutable std::mutex mutex_;
};

} // namespace saynaa::sys
