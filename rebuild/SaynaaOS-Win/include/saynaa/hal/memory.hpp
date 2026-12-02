#pragma once

#include "saynaa/types.hpp"

#include <cstdint>
#include <mutex>
#include <vector>

namespace saynaa::hal {

struct MemoryStats {
    std::uint32_t totalBytes{0};
    std::uint32_t pageSize{kPageSize};
    std::uint32_t totalFrames{0};
    std::uint32_t usedFrames{0};
    std::uint32_t freeFrames{0};
    std::uint32_t kernelReservedFrames{0};
    std::uint32_t ramdiskFrames{0};
};

// Models Saynaa OS's 4 KiB physical page frame bitmap allocator (pmm.c)
class PhysicalMemoryManager {
public:
    explicit PhysicalMemoryManager(std::uint32_t totalBytes = kDefaultRamBytes);

    void reset(std::uint32_t kernelReservedBytes, std::uint32_t ramdiskBytes);

    // Allocates `count` contiguous 4 KiB frames; returns physical base address or 0 on OOM.
    [[nodiscard]] std::uint32_t allocFrames(std::uint32_t count = 1);
    void freeFrames(std::uint32_t physAddr, std::uint32_t count = 1);

    [[nodiscard]] MemoryStats stats() const;

private:
    void setFrameUnlocked(std::uint32_t frameIdx, bool used);
    [[nodiscard]] bool testFrameUnlocked(std::uint32_t frameIdx) const;

    std::uint32_t totalBytes_;
    std::uint32_t totalFrames_;
    std::uint32_t usedFrames_{0};
    std::uint32_t kernelReservedFrames_{0};
    std::uint32_t ramdiskFrames_{0};
    std::vector<std::uint32_t> bitmap_;
    mutable std::mutex mutex_;
};

} // namespace saynaa::hal
