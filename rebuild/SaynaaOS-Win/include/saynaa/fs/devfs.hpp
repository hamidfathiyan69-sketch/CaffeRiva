#pragma once

#include "saynaa/fs/vfs.hpp"
#include "saynaa/hal/keyboard.hpp"
#include "saynaa/hal/memory.hpp"
#include "saynaa/hal/serial_timer.hpp"

#include <memory>

namespace saynaa::fs {

// Creates the /dev virtual filesystem node (/dev/kbd, /dev/null, /dev/zero, /dev/uptime, /dev/meminfo)
[[nodiscard]] std::shared_ptr<VfsNode> createDevFsRoot(
    hal::KeyboardQueue& keyboard,
    const hal::Timer& timer,
    const hal::PhysicalMemoryManager& pmm);

} // namespace saynaa::fs
