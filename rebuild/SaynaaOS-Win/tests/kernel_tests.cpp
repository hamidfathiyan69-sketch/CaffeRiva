#include "saynaa/fs/ext2.hpp"
#include "saynaa/fs/pathutil.hpp"
#include "saynaa/hal/framebuffer.hpp"
#include "saynaa/hal/memory.hpp"
#include "saynaa/kernel.hpp"

#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <string>
#include <vector>

namespace {

int g_passed = 0;
int g_failed = 0;

void check(bool cond, const char* expr, const char* file, int line) {
    if (cond) {
        ++g_passed;
    } else {
        ++g_failed;
        std::cerr << "[FAIL] " << file << ":" << line << " -> " << expr << "\n";
    }
}

#define CHECK(expr) check((expr), #expr, __FILE__, __LINE__)

void testPathUtils() {
    CHECK(saynaa::fs::normalizePath("/") == "/");
    CHECK(saynaa::fs::normalizePath("///etc//motd") == "/etc/motd");
    CHECK(saynaa::fs::normalizePath("/home/user/../admin/./notes.txt") == "/home/admin/notes.txt");
    CHECK(saynaa::fs::normalizePath("\\home\\user\\readme.txt") == "/home/user/readme.txt");
    CHECK(saynaa::fs::normalizePath("/../../..") == "/");

    std::string abs;
    CHECK(saynaa::fs::makeAbsPath("/home/user", "../shared/doc.md", abs));
    CHECK(abs == "/home/shared/doc.md");

    std::string parent, base;
    CHECK(saynaa::fs::splitParentAndName("/home/user/readme.txt", parent, base));
    CHECK(parent == "/home/user");
    CHECK(base == "readme.txt");
}

void testPhysicalMemoryManager() {
    saynaa::hal::PhysicalMemoryManager pmm(16u * 1024u * 1024u); // 16 MiB = 4096 frames
    pmm.reset(1024u * 1024u, 512u * 1024u);                      // 256 + 128 = 384 reserved frames
    const auto st0 = pmm.stats();
    CHECK(st0.totalFrames == 4096u);
    CHECK(st0.usedFrames == 384u);

    const std::uint32_t addr = pmm.allocFrames(8u);
    CHECK(addr == 384u * 4096u);
    CHECK(pmm.stats().usedFrames == 392u);

    pmm.freeFrames(addr, 8u);
    CHECK(pmm.stats().usedFrames == 384u);
}

void testExt2BuilderAndMount() {
    const auto img = saynaa::fs::buildDefaultExt2Ramdisk({"shell", "ls", "cat"});
    CHECK(img.size() == 512u * 1024u);

    saynaa::fs::Ext2MountInfo info{};
    auto root = saynaa::fs::mountExt2Image(img, &info);
    CHECK(root != nullptr);
    CHECK(info.blockSize == 1024u);
    CHECK(info.volumeName == "SAYNAA_OS");

    auto etc = root->finddir("etc");
    CHECK(etc != nullptr && etc->isDir());

    auto motd = etc->finddir("motd");
    CHECK(motd != nullptr && motd->isFile());

    std::vector<std::uint8_t> buf(256, 0);
    const auto n = motd->read(0, static_cast<std::uint32_t>(buf.size()), buf.data());
    CHECK(n > 20);
    const std::string text(reinterpret_cast<const char*>(buf.data()), static_cast<std::size_t>(n));
    CHECK(text.find("Saynaa OS") != std::string::npos);
}

void testKernelShellAndFixedBugs() {
    const auto tmpDir = std::filesystem::temp_directory_path();
    saynaa::KernelConfig cfg{};
    cfg.serialLogPath = (tmpDir / "saynaa_test_serial.log").string();
    cfg.echoToStdout = false;
    const std::string bmpPath = (tmpDir / "saynaa_test_fb.bmp").string();

    {
        saynaa::Kernel kernel(cfg);
        CHECK(kernel.boot());

        // 1. Verify `cd` builtin actually updates shell CWD (fixes original Saynaa OS 0.0.6 child-only cd bug)
        CHECK(kernel.runScript("cd /etc; pwd") == 0);
        std::string cwd;
        kernel.syscalls().sysGetCwd(cwd);
        CHECK(cwd == "/etc");

        // 2. Verify `ls` with no arguments lists `/etc` (fixes original Saynaa OS 0.0.6 hardcoded "/" bug)
        CHECK(kernel.runScript("ls") == 0);
        const std::string logAfterLs = kernel.serial().recentLog();
        CHECK(logAfterLs.find("os-release") != std::string::npos);

        // 3. Verify writable `/home/user` file creation, reading, and removal
        CHECK(kernel.runScript("cd /home/user; write test.txt Salam_Saynaa_Win; cat test.txt") == 0);
        CHECK(kernel.serial().recentLog().find("Salam_Saynaa_Win") != std::string::npos);
        CHECK(kernel.runScript("rm /home/user/test.txt") == 0);

        // 4. Verify `/dev/uptime` and `/dev/meminfo` virtual device reads
        CHECK(kernel.runScript("cat /dev/uptime; cat /dev/meminfo; hello; ps; mem; sysinfo") == 0);
        CHECK(kernel.serial().recentLog().find("Hello from userspace via sys_write!") != std::string::npos);

        // 5. Verify vertical scrolling on >100 lines without out-of-bounds crash & BMP export
        for (int i = 0; i < 80; ++i) {
            kernel.kprintf("Scroll stress line " + std::to_string(i) + "\n");
        }
        CHECK(kernel.framebuffer().saveBmp(bmpPath));
        CHECK(std::filesystem::exists(bmpPath));
        CHECK(std::filesystem::file_size(bmpPath) == 54u + 1024u * 768u * 4u);
    }

    std::error_code ec;
    std::filesystem::remove(bmpPath, ec);
    std::filesystem::remove(cfg.serialLogPath, ec);
}

} // namespace

int main() {
    testPathUtils();
    testPhysicalMemoryManager();
    testExt2BuilderAndMount();
    testKernelShellAndFixedBugs();

    std::cout << "[SaynaaOS Tests] Passed: " << g_passed << ", Failed: " << g_failed << "\n";
    return (g_failed == 0) ? 0 : 1;
}
