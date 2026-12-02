#include "saynaa/sys/syscall.hpp"
#include "saynaa/fs/pathutil.hpp"
#include "saynaa/kernel.hpp"

#include <vector>

namespace saynaa::sys {

bool SyscallInterface::resolveUserPath(std::string_view input, std::string& resolved) const {
    std::string cwd = "/";
    if (const auto* cur = kernel_.scheduler().current()) {
        cwd = cur->cwd;
    }
    return fs::makeAbsPath(cwd, input, resolved);
}

void SyscallInterface::sysExit(int code) {
    if (const auto* cur = kernel_.scheduler().current()) {
        const std::uint32_t pid = cur->pid;
        kernel_.scheduler().terminateProcess(pid, code);
    }
    if (kernel_.scheduler().current() == nullptr) {
        kernel_.requestShutdown();
    }
}

void SyscallInterface::sysPutchar(char c) {
    kernel_.serial().writeChar(c);
    kernel_.framebuffer().putChar(c);
}

std::int32_t SyscallInterface::sysWrite(std::string_view text) {
    if (text.empty()) {
        return 0;
    }
    kernel_.serial().writeString(text);
    kernel_.framebuffer().write(text);
    return static_cast<std::int32_t>(text.size());
}

std::uint32_t SyscallInterface::sysGetPid() const {
    if (const auto* cur = kernel_.scheduler().current()) {
        return cur->pid;
    }
    return 0;
}

void SyscallInterface::sysYield() {
    kernel_.scheduler().scheduleNext();
}

SSize SyscallInterface::sysReadFile(
    std::string_view path,
    std::uint32_t offset,
    std::uint32_t size,
    std::uint8_t* buf) {
    if (!buf) {
        return -1;
    }
    std::string resolved;
    if (!resolveUserPath(path, resolved)) {
        return -1;
    }
    return kernel_.vfs().pread(resolved, offset, size, buf);
}

int SyscallInterface::sysReadDir(std::string_view path, std::uint32_t index, fs::Dirent& out) {
    std::string resolved;
    if (!resolveUserPath(path, resolved)) {
        return -1;
    }
    return kernel_.vfs().readdir(resolved, index, out) ? 0 : -1;
}

std::int32_t SyscallInterface::sysExec(
    std::string_view path,
    const std::vector<std::string>& argv,
    int* exitCodeOut) {
    std::string resolved;
    if (!resolveUserPath(path, resolved)) {
        return -1;
    }
    if (!kernel_.programs().exists(resolved) && kernel_.vfs().lookup(resolved) == nullptr) {
        return -1;
    }
    if (!kernel_.programs().exists(resolved)) {
        return -1;
    }

    std::uint32_t parentPid = 0;
    std::string inheritedCwd = "/";
    if (auto* parent = kernel_.scheduler().current()) {
        parentPid = parent->pid;
        inheritedCwd = parent->cwd;
        parent->state = ProcessState::Waiting;
    }

    // Reserve 4 frames (code + user stack + kernel stack + page directory) in PMM for realistic memory tracking
    const std::uint32_t procFrames = kernel_.pmm().allocFrames(4);
    const std::uint32_t childPid = kernel_.scheduler().spawnProcess(resolved, parentPid, inheritedCwd, argv);
    if (auto* child = kernel_.scheduler().findByPid(childPid)) {
        child->state = ProcessState::Running;
    }

    // Switch scheduler focus so sysGetPid / sysGetCwd inside the child applet see `childPid`
    while (kernel_.scheduler().current() && kernel_.scheduler().current()->pid != childPid) {
        kernel_.scheduler().scheduleNext();
    }

    const int rc = kernel_.programs().run(resolved, *this, argv);

    // Clean up child if it didn't already call sysExit()
    if (kernel_.scheduler().exists(childPid)) {
        kernel_.scheduler().terminateProcess(childPid, rc);
    }
    if (procFrames != 0) {
        kernel_.pmm().freeFrames(procFrames, 4);
    }

    if (parentPid != 0) {
        while (kernel_.scheduler().current() && kernel_.scheduler().current()->pid != parentPid) {
            kernel_.scheduler().scheduleNext();
        }
        if (auto* parent = kernel_.scheduler().findByPid(parentPid)) {
            parent->state = ProcessState::Running;
        }
    }

    if (exitCodeOut) {
        *exitCodeOut = rc;
    }
    return static_cast<std::int32_t>(childPid);
}

int SyscallInterface::sysStat(std::string_view path, fs::Stat& out) {
    std::string resolved;
    if (!resolveUserPath(path, resolved)) {
        return -1;
    }
    return kernel_.vfs().stat(resolved, out) ? 0 : -1;
}

int SyscallInterface::sysGetChar() {
    return kernel_.keyboard().getChar();
}

int SyscallInterface::sysWaitPid(std::uint32_t pid) {
    while (kernel_.scheduler().exists(pid)) {
        kernel_.scheduler().scheduleNext();
    }
    return 0;
}

int SyscallInterface::sysGetCwd(std::string& out) const {
    if (const auto* cur = kernel_.scheduler().current()) {
        out = cur->cwd;
        return static_cast<int>(out.size());
    }
    out.clear();
    out.push_back('/');
    return 1;
}

int SyscallInterface::sysChdir(std::string_view path) {
    std::string resolved;
    if (!resolveUserPath(path, resolved)) {
        return -1;
    }
    fs::Stat st{};
    if (!kernel_.vfs().stat(resolved, st) || (st.flags & kNodeDir) == 0) {
        return -1;
    }
    if (auto* cur = kernel_.scheduler().current()) {
        cur->cwd = resolved;
        return 0;
    }
    return -1;
}

int SyscallInterface::sysWriteFile(std::string_view path, std::string_view content) {
    std::string resolved;
    if (!resolveUserPath(path, resolved)) {
        return -1;
    }
    const std::vector<std::uint8_t> bytes(content.begin(), content.end());
    return kernel_.vfs().writeFile(resolved, bytes) ? 0 : -1;
}

int SyscallInterface::sysMkdir(std::string_view path) {
    std::string resolved;
    if (!resolveUserPath(path, resolved)) {
        return -1;
    }
    return kernel_.vfs().makeDir(resolved) ? 0 : -1;
}

int SyscallInterface::sysUnlink(std::string_view path) {
    std::string resolved;
    if (!resolveUserPath(path, resolved)) {
        return -1;
    }
    return kernel_.vfs().unlinkPath(resolved) ? 0 : -1;
}

} // namespace saynaa::sys
