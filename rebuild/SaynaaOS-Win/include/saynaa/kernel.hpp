#pragma once

#include "saynaa/fs/ext2.hpp"
#include "saynaa/fs/vfs.hpp"
#include "saynaa/hal/framebuffer.hpp"
#include "saynaa/hal/keyboard.hpp"
#include "saynaa/hal/memory.hpp"
#include "saynaa/hal/serial_timer.hpp"
#include "saynaa/sys/process.hpp"
#include "saynaa/sys/syscall.hpp"
#include "saynaa/userspace/programs.hpp"

#include <atomic>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace saynaa {

struct KernelConfig {
    std::string diskImagePath; // Optional external ext2 disk.img path
    std::string serialLogPath{"serial.log"};
    bool echoToStdout{false};
    int initialFontScale{2};
};

class Kernel {
public:
    explicit Kernel(KernelConfig config = {});

    // Boots all subsystems (Serial, FPU/GDT/IDT/PIT model, PMM, VFS, ext2 ramdisk, DevFS, Framebuffer, Scheduler, Syscalls)
    bool boot();

    // Runs interactive /bin/shell until `exit` or input queue close
    int runShell();

    // Runs semicolon/newline-separated commands non-interactively and returns last exit status
    int runScript(std::string_view script);

    void requestShutdown();
    [[nodiscard]] bool isRunning() const noexcept { return running_.load(std::memory_order_acquire); }

    // Exports the active ext2 ramdisk bytes to a file on the host OS (e.g., disk.img)
    [[nodiscard]] bool exportRamdiskImage(const std::string& hostPath) const;

    void kprintf(std::string_view text);

    [[nodiscard]] hal::Framebuffer& framebuffer() noexcept { return fb_; }
    [[nodiscard]] const hal::Framebuffer& framebuffer() const noexcept { return fb_; }
    [[nodiscard]] hal::KeyboardQueue& keyboard() noexcept { return keyboard_; }
    [[nodiscard]] hal::PhysicalMemoryManager& pmm() noexcept { return pmm_; }
    [[nodiscard]] const hal::PhysicalMemoryManager& pmm() const noexcept { return pmm_; }
    [[nodiscard]] hal::Timer& timer() noexcept { return timer_; }
    [[nodiscard]] const hal::Timer& timer() const noexcept { return timer_; }
    [[nodiscard]] hal::SerialPort& serial() noexcept { return serial_; }
    [[nodiscard]] fs::Vfs& vfs() noexcept { return vfs_; }
    [[nodiscard]] const fs::Vfs& vfs() const noexcept { return vfs_; }
    [[nodiscard]] sys::RoundRobinScheduler& scheduler() noexcept { return scheduler_; }
    [[nodiscard]] const sys::RoundRobinScheduler& scheduler() const noexcept { return scheduler_; }
    [[nodiscard]] sys::SyscallInterface& syscalls() noexcept { return syscalls_; }
    [[nodiscard]] const userspace::ProgramRegistry& programs() const noexcept { return programs_; }
    [[nodiscard]] const fs::Ext2MountInfo& ext2Info() const noexcept { return ext2Info_; }

private:
    KernelConfig config_;
    hal::SerialPort serial_;
    hal::Timer timer_;
    hal::PhysicalMemoryManager pmm_;
    hal::Framebuffer fb_;
    hal::KeyboardQueue keyboard_;
    fs::Vfs vfs_;
    fs::Ext2MountInfo ext2Info_;
    std::vector<std::uint8_t> ramdiskBytes_;
    sys::RoundRobinScheduler scheduler_;
    userspace::ProgramRegistry programs_;
    sys::SyscallInterface syscalls_;
    std::atomic<bool> running_{false};
};

} // namespace saynaa
