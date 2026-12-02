#include "saynaa/sys/process.hpp"

#include <algorithm>

namespace saynaa::sys {

std::uint32_t RoundRobinScheduler::spawnProcess(
    std::string name,
    std::uint32_t ppid,
    std::string inheritedCwd,
    std::vector<std::string> argv) {
    std::lock_guard<std::mutex> lock(mutex_);
    Process p{};
    p.pid = nextPid_++;
    p.ppid = ppid;
    p.name = std::move(name);
    p.cwd = inheritedCwd.empty() ? "/" : std::move(inheritedCwd);
    p.state = ring_.empty() ? ProcessState::Running : ProcessState::Ready;
    p.argv = std::move(argv);

    if (ring_.empty()) {
        ring_.push_back(std::move(p));
        return ring_.front().pid;
    }

    // Insert right after current front process (matching Saynaa OS sched_robin_add)
    const std::uint32_t assignedPid = p.pid;
    ring_.insert(ring_.begin() + 1, std::move(p));
    return assignedPid;
}

Process* RoundRobinScheduler::current() noexcept {
    std::lock_guard<std::mutex> lock(mutex_);
    return ring_.empty() ? nullptr : &ring_.front();
}

const Process* RoundRobinScheduler::current() const noexcept {
    std::lock_guard<std::mutex> lock(mutex_);
    return ring_.empty() ? nullptr : &ring_.front();
}

Process* RoundRobinScheduler::findByPid(std::uint32_t pid) noexcept {
    std::lock_guard<std::mutex> lock(mutex_);
    for (auto& p : ring_) {
        if (p.pid == pid) {
            return &p;
        }
    }
    return nullptr;
}

bool RoundRobinScheduler::exists(std::uint32_t pid) const noexcept {
    std::lock_guard<std::mutex> lock(mutex_);
    for (const auto& p : ring_) {
        if (p.pid == pid) {
            return true;
        }
    }
    return false;
}

Process* RoundRobinScheduler::scheduleNext() noexcept {
    std::lock_guard<std::mutex> lock(mutex_);
    if (ring_.empty()) {
        return nullptr;
    }
    if (ring_.size() == 1) {
        ring_.front().state = ProcessState::Running;
        return &ring_.front();
    }

    if (ring_.front().state == ProcessState::Running) {
        ring_.front().state = ProcessState::Ready;
    }

    const std::size_t n = ring_.size();
    for (std::size_t i = 0; i < n; ++i) {
        Process front = std::move(ring_.front());
        ring_.pop_front();
        ring_.push_back(std::move(front));

        if (ring_.front().sleepTicks > 0) {
            --ring_.front().sleepTicks;
        } else {
            ring_.front().state = ProcessState::Running;
            return &ring_.front();
        }
    }

    ring_.front().state = ProcessState::Running;
    return &ring_.front();
}

void RoundRobinScheduler::terminateProcess(std::uint32_t pid, int exitCode) {
    std::lock_guard<std::mutex> lock(mutex_);
    for (auto it = ring_.begin(); it != ring_.end(); ++it) {
        if (it->pid == pid) {
            it->exitCode = exitCode;
            it->state = ProcessState::Terminated;
            ring_.erase(it);
            break;
        }
    }
    if (!ring_.empty()) {
        ring_.front().state = ProcessState::Running;
    }
}

void RoundRobinScheduler::reset() {
    std::lock_guard<std::mutex> lock(mutex_);
    ring_.clear();
    nextPid_ = 1;
}

std::vector<Process> RoundRobinScheduler::snapshotProcesses() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return {ring_.begin(), ring_.end()};
}

} // namespace saynaa::sys
