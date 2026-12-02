#pragma once

#include "saynaa/fs/vfs.hpp"
#include "saynaa/types.hpp"

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace saynaa {
class Kernel;
}

namespace saynaa::sys {

// Syscall numbers matching Saynaa OS 0.0.6 (interrupt 0x30) + Windows-edition extensions
enum class SyscallId : std::uint32_t {
    Exit      = 1,
    Putchar   = 2,
    Write     = 3,
    GetPid    = 4,
    Yield     = 5,
    ReadFile  = 6,
    ReadDir   = 7,
    Exec      = 8,
    Stat      = 9,
    GetChar   = 10,
    WaitPid   = 11,
    GetCwd    = 12,
    Chdir     = 13,

    // Extended syscalls for interactive inspection & writable VFS
    WriteFile = 14,
    Mkdir     = 15,
    Unlink    = 16
};

class SyscallInterface {
public:
    explicit SyscallInterface(Kernel& kernel) noexcept : kernel_(kernel) {}

    void sysExit(int code = 0);
    void sysPutchar(char c);
    std::int32_t sysWrite(std::string_view text);
    [[nodiscard]] std::uint32_t sysGetPid() const;
    void sysYield();
    [[nodiscard]] SSize sysReadFile(std::string_view path, std::uint32_t offset, std::uint32_t size, std::uint8_t* buf);
    [[nodiscard]] int sysReadDir(std::string_view path, std::uint32_t index, fs::Dirent& out);
    [[nodiscard]] std::int32_t sysExec(std::string_view path, const std::vector<std::string>& argv, int* exitCodeOut = nullptr);
    [[nodiscard]] int sysStat(std::string_view path, fs::Stat& out);
    [[nodiscard]] int sysGetChar();
    int sysWaitPid(std::uint32_t pid);
    int sysGetCwd(std::string& out) const;
    [[nodiscard]] int sysChdir(std::string_view path);

    [[nodiscard]] int sysWriteFile(std::string_view path, std::string_view content);
    [[nodiscard]] int sysMkdir(std::string_view path);
    [[nodiscard]] int sysUnlink(std::string_view path);

    [[nodiscard]] Kernel& kernel() noexcept { return kernel_; }

private:
    [[nodiscard]] bool resolveUserPath(std::string_view input, std::string& resolved) const;
    Kernel& kernel_;
};

} // namespace saynaa::sys
