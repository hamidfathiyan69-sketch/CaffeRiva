#include "saynaa/hal/memory.hpp"

#include <algorithm>

namespace saynaa::hal {

namespace {
constexpr std::uint32_t divideUp(std::uint32_t value, std::uint32_t divisor) noexcept {
    return (value + divisor - 1u) / divisor;
}
} // namespace

PhysicalMemoryManager::PhysicalMemoryManager(std::uint32_t totalBytes)
    : totalBytes_(totalBytes),
      totalFrames_(totalBytes / kPageSize),
      bitmap_(divideUp(totalFrames_, 32u), 0u) {
    reset(2u * 1024u * 1024u, 0u);
}

void PhysicalMemoryManager::setFrameUnlocked(std::uint32_t frameIdx, bool used) {
    if (frameIdx >= totalFrames_) {
        return;
    }
    const std::uint32_t wordIdx = frameIdx / 32u;
    const std::uint32_t bitMask = 1u << (frameIdx % 32u);
    const bool alreadyUsed = (bitmap_[wordIdx] & bitMask) != 0u;
    if (used && !alreadyUsed) {
        bitmap_[wordIdx] |= bitMask;
        ++usedFrames_;
    } else if (!used && alreadyUsed) {
        bitmap_[wordIdx] &= ~bitMask;
        if (usedFrames_ > 0) {
            --usedFrames_;
        }
    }
}

bool PhysicalMemoryManager::testFrameUnlocked(std::uint32_t frameIdx) const {
    if (frameIdx >= totalFrames_) {
        return true;
    }
    const std::uint32_t wordIdx = frameIdx / 32u;
    const std::uint32_t bitMask = 1u << (frameIdx % 32u);
    return (bitmap_[wordIdx] & bitMask) != 0u;
}

void PhysicalMemoryManager::reset(std::uint32_t kernelReservedBytes, std::uint32_t ramdiskBytes) {
    std::lock_guard<std::mutex> lock(mutex_);
    std::fill(bitmap_.begin(), bitmap_.end(), 0u);
    usedFrames_ = 0;

    kernelReservedFrames_ = std::min(totalFrames_, divideUp(kernelReservedBytes, kPageSize));
    ramdiskFrames_ = std::min(totalFrames_ - kernelReservedFrames_, divideUp(ramdiskBytes, kPageSize));

    const std::uint32_t reservedTotal = kernelReservedFrames_ + ramdiskFrames_;
    for (std::uint32_t i = 0; i < reservedTotal; ++i) {
        setFrameUnlocked(i, true);
    }
}

std::uint32_t PhysicalMemoryManager::allocFrames(std::uint32_t count) {
    if (count == 0) {
        return 0;
    }
    std::lock_guard<std::mutex> lock(mutex_);
    if (count > totalFrames_ - usedFrames_) {
        return 0;
    }

    std::uint32_t runStart = 0;
    std::uint32_t runLen = 0;
    for (std::uint32_t i = 0; i < totalFrames_; ++i) {
        if (!testFrameUnlocked(i)) {
            if (runLen == 0) {
                runStart = i;
            }
            ++runLen;
            if (runLen == count) {
                for (std::uint32_t j = 0; j < count; ++j) {
                    setFrameUnlocked(runStart + j, true);
                }
                return runStart * kPageSize;
            }
        } else {
            runLen = 0;
        }
    }
    return 0;
}

void PhysicalMemoryManager::freeFrames(std::uint32_t physAddr, std::uint32_t count) {
    std::lock_guard<std::mutex> lock(mutex_);
    const std::uint32_t startFrame = physAddr / kPageSize;
    const std::uint32_t minFreeable = kernelReservedFrames_ + ramdiskFrames_;
    for (std::uint32_t i = 0; i < count; ++i) {
        const std::uint32_t frame = startFrame + i;
        if (frame >= minFreeable && frame < totalFrames_) {
            setFrameUnlocked(frame, false);
        }
    }
}

MemoryStats PhysicalMemoryManager::stats() const {
    std::lock_guard<std::mutex> lock(mutex_);
    MemoryStats st{};
    st.totalBytes = totalBytes_;
    st.pageSize = kPageSize;
    st.totalFrames = totalFrames_;
    st.usedFrames = usedFrames_;
    st.freeFrames = totalFrames_ - usedFrames_;
    st.kernelReservedFrames = kernelReservedFrames_;
    st.ramdiskFrames = ramdiskFrames_;
    return st;
}

} // namespace saynaa::hal
