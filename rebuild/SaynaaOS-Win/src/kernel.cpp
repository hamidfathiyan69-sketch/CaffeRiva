#include "saynaa/kernel.hpp"
#include "saynaa/fs/devfs.hpp"

#include <fstream>
#include <iostream>
#include <sstream>

namespace saynaa {

Kernel::Kernel(KernelConfig config)
    : config_(std::move(config)),
      serial_(config_.serialLogPath),
      pmm_(kDefaultRamBytes),
      fb_(kDefaultFbWidth, kDefaultFbHeight),
      syscalls_(*this) {
    fb_.setFontScale(config_.initialFontScale);
    if (config_.echoToStdout) {
        fb_.setEchoCallback([](char c) {
            if (c == '\f') {
                std::cout << "\x1B[2J\x1B[H" << std::flush;
            } else if (c == '\b') {
                std::cout << '\b' << std::flush;
            } else {
                std::cout << c << std::flush;
            }
        });
    }
}

void Kernel::kprintf(std::string_view text) {
    serial_.writeString(text);
    fb_.write(text);
}

bool Kernel::boot() {
    timer_.reset();
    keyboard_.reset();
    scheduler_.reset();
    fb_.clear();

    // Collect /bin program names for populating /bin inside the ext2 ramdisk
    std::vector<std::string> binNames;
    for (const auto& [name, _] : programs_.listPrograms()) {
        binNames.push_back(name);
    }

    if (!config_.diskImagePath.empty()) {
        std::ifstream in(config_.diskImagePath, std::ios::binary | std::ios::ate);
        if (in) {
            const auto fileSize = in.tellg();
            if (fileSize > 0) {
                ramdiskBytes_.resize(static_cast<std::size_t>(fileSize));
                in.seekg(0, std::ios::beg);
                in.read(reinterpret_cast<char*>(ramdiskBytes_.data()), fileSize);
            }
        }
    }

    if (ramdiskBytes_.empty()) {
        ramdiskBytes_ = fs::buildDefaultExt2Ramdisk(binNames);
    }

    pmm_.reset(2u * 1024u * 1024u, static_cast<std::uint32_t>(ramdiskBytes_.size()));

    kprintf("Saynaa OS, from scratch (Windows Native C++20 Port)\n");
    kprintf("vfs: registered fs driver 'ext2'\n");

    auto rootNode = fs::mountExt2Image(ramdiskBytes_, &ext2Info_);
    if (!rootNode) {
        kprintf("[ERROR] failed to mount ext2 ramdisk image!\n");
        return false;
    }

    vfs_.setRoot(rootNode);

    {
        std::ostringstream oss;
        oss << "ext2: ramdisk (" << ext2Info_.blockSize << "B blk, "
            << ext2Info_.inodesCount << " ino, "
            << ext2Info_.blocksCount << " blks)\n";
        kprintf(oss.str());
    }

    // Mount /dev, /home (pre-populated with /home/user), and /tmp
    vfs_.mountSubtree("/dev", fs::createDevFsRoot(keyboard_, timer_, pmm_));

    auto homeRoot = fs::createRamFsDir("home");
    homeRoot->createDir("user");
    if (auto userDir = homeRoot->finddir("user")) {
        const std::string readme =
            "Saynaa OS v0.0.6 - User Home Directory\n"
            "You can create and edit files here using:\n"
            "  write notes.txt Hello from Windows SaynaaOS!\n"
            "  cat notes.txt\n"
            "  mkdir projects\n";
        userDir->createFile("readme.txt", std::vector<std::uint8_t>(readme.begin(), readme.end()));
    }
    vfs_.mountSubtree("/home", homeRoot);
    vfs_.mountSubtree("/tmp", fs::createRamFsDir("tmp"));

    kprintf("\n");
    running_.store(true, std::memory_order_release);

    // Spawn PID 1 (/bin/shell) in Round-Robin scheduler
    scheduler_.spawnProcess("/bin/shell", 0, "/", {"/bin/shell"});
    return true;
}

int Kernel::runShell() {
    if (!running_.load(std::memory_order_acquire)) {
        if (!boot()) {
            return 1;
        }
    }
    const int rc = userspace::runInteractiveShell(syscalls_, {"/bin/shell"});
    running_.store(false, std::memory_order_release);
    return rc;
}

int Kernel::runScript(std::string_view script) {
    if (!running_.load(std::memory_order_acquire)) {
        if (!boot()) {
            return 1;
        }
    }

    int lastRc = 0;
    std::size_t start = 0;
    while (start < script.size() && isRunning()) {
        const auto sep = script.find_first_of(";\n", start);
        const std::string_view stmt = (sep == std::string_view::npos)
                                          ? script.substr(start)
                                          : script.substr(start, sep - start);
        bool shouldExit = false;
        lastRc = userspace::executeShellLine(syscalls_, stmt, shouldExit);
        if (shouldExit) {
            requestShutdown();
            break;
        }
        if (sep == std::string_view::npos) {
            break;
        }
        start = sep + 1;
    }
    return lastRc;
}

void Kernel::requestShutdown() {
    running_.store(false, std::memory_order_release);
    keyboard_.close();
}

bool Kernel::exportRamdiskImage(const std::string& hostPath) const {
    if (ramdiskBytes_.empty()) {
        return false;
    }
    std::ofstream out(hostPath, std::ios::binary);
    if (!out) {
        return false;
    }
    out.write(
        reinterpret_cast<const char*>(ramdiskBytes_.data()),
        static_cast<std::streamsize>(ramdiskBytes_.size()));
    return out.good();
}

} // namespace saynaa
