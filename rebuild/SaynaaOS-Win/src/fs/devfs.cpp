#include "saynaa/fs/devfs.hpp"

#include <algorithm>
#include <cstring>
#include <functional>
#include <iomanip>
#include <sstream>
#include <vector>

namespace saynaa::fs {

namespace {

class DevKbdNode final : public VfsNode {
public:
    explicit DevKbdNode(hal::KeyboardQueue& kb) : kb_(kb) {}
    [[nodiscard]] std::string name() const override { return "kbd"; }
    [[nodiscard]] std::uint32_t flags() const override { return kNodeFile | kNodeDev; }
    [[nodiscard]] std::uint32_t size() const override { return 0; }
    [[nodiscard]] std::uint32_t inode() const override { return 1001; }

    SSize read(std::uint32_t /*offset*/, std::uint32_t len, std::uint8_t* buffer) override {
        if (!buffer || len == 0) {
            return 0;
        }
        const int ch = kb_.getChar();
        if (ch < 0) {
            return 0;
        }
        buffer[0] = static_cast<std::uint8_t>(ch & 0xFF);
        return 1;
    }

private:
    hal::KeyboardQueue& kb_;
};

class DevNullNode final : public VfsNode {
public:
    [[nodiscard]] std::string name() const override { return "null"; }
    [[nodiscard]] std::uint32_t flags() const override { return kNodeFile | kNodeDev; }
    [[nodiscard]] std::uint32_t size() const override { return 0; }
    [[nodiscard]] std::uint32_t inode() const override { return 1002; }

    SSize read(std::uint32_t, std::uint32_t, std::uint8_t*) override { return 0; }
    SSize write(std::uint32_t, std::uint32_t len, const std::uint8_t*) override {
        return static_cast<SSize>(len);
    }
};

class DevZeroNode final : public VfsNode {
public:
    [[nodiscard]] std::string name() const override { return "zero"; }
    [[nodiscard]] std::uint32_t flags() const override { return kNodeFile | kNodeDev; }
    [[nodiscard]] std::uint32_t size() const override { return 0; }
    [[nodiscard]] std::uint32_t inode() const override { return 1003; }

    SSize read(std::uint32_t, std::uint32_t len, std::uint8_t* buffer) override {
        if (!buffer) {
            return -1;
        }
        const std::uint32_t cap = std::min<std::uint32_t>(len, 4096u);
        std::memset(buffer, 0, cap);
        return static_cast<SSize>(cap);
    }

    SSize write(std::uint32_t, std::uint32_t len, const std::uint8_t*) override {
        return static_cast<SSize>(len);
    }
};

class DynamicTextDevNode final : public VfsNode {
public:
    using Generator = std::function<std::string()>;

    DynamicTextDevNode(std::string devName, std::uint32_t ino, Generator gen)
        : name_(std::move(devName)), inode_(ino), gen_(std::move(gen)) {}

    [[nodiscard]] std::string name() const override { return name_; }
    [[nodiscard]] std::uint32_t flags() const override { return kNodeFile | kNodeDev; }
    [[nodiscard]] std::uint32_t size() const override {
        return static_cast<std::uint32_t>(gen_().size());
    }
    [[nodiscard]] std::uint32_t inode() const override { return inode_; }

    SSize read(std::uint32_t offset, std::uint32_t len, std::uint8_t* buffer) override {
        if (!buffer) {
            return -1;
        }
        const std::string content = gen_();
        if (offset >= content.size()) {
            return 0;
        }
        const std::size_t avail = std::min<std::size_t>(len, content.size() - offset);
        std::memcpy(buffer, content.data() + offset, avail);
        return static_cast<SSize>(avail);
    }

private:
    std::string name_;
    std::uint32_t inode_;
    Generator gen_;
};

class DevRootNode final : public VfsNode {
public:
    DevRootNode(
        hal::KeyboardQueue& keyboard,
        const hal::Timer& timer,
        const hal::PhysicalMemoryManager& pmm) {
        entries_.push_back(std::make_shared<DevKbdNode>(keyboard));
        entries_.push_back(std::make_shared<DevNullNode>());
        entries_.push_back(std::make_shared<DevZeroNode>());
        entries_.push_back(std::make_shared<DynamicTextDevNode>("uptime", 1004, [&timer]() {
            std::ostringstream oss;
            oss << std::fixed << std::setprecision(2) << timer.uptimeSeconds()
                << "s (" << timer.ticks() << " ticks @ " << hal::Timer::kTickHz << " Hz)";
            return oss.str();
        }));
        entries_.push_back(std::make_shared<DynamicTextDevNode>("meminfo", 1005, [&pmm]() {
            const auto st = pmm.stats();
            std::ostringstream oss;
            oss << "MemTotal:    " << (st.totalBytes / 1024u) << " KiB\n"
                << "MemUsed:     " << ((st.usedFrames * st.pageSize) / 1024u) << " KiB\n"
                << "MemFree:     " << ((st.freeFrames * st.pageSize) / 1024u) << " KiB\n"
                << "PageFrames:  " << st.usedFrames << " / " << st.totalFrames << " (4 KiB pages)";
            return oss.str();
        }));
    }

    [[nodiscard]] std::string name() const override { return "dev"; }
    [[nodiscard]] std::uint32_t flags() const override { return kNodeDir | kNodeDev; }
    [[nodiscard]] std::uint32_t size() const override { return static_cast<std::uint32_t>(entries_.size()); }
    [[nodiscard]] std::uint32_t inode() const override { return 1000; }

    bool readdir(std::uint32_t index, Dirent& out) override {
        if (index >= entries_.size()) {
            return false;
        }
        const auto& e = entries_[index];
        out.name = e->name();
        out.inode = e->inode();
        out.flags = e->flags();
        out.size = e->size();
        return true;
    }

    std::shared_ptr<VfsNode> finddir(std::string_view childName) override {
        for (const auto& e : entries_) {
            if (e->name() == childName) {
                return e;
            }
        }
        return nullptr;
    }

private:
    std::vector<std::shared_ptr<VfsNode>> entries_;
};

} // namespace

std::shared_ptr<VfsNode> createDevFsRoot(
    hal::KeyboardQueue& keyboard,
    const hal::Timer& timer,
    const hal::PhysicalMemoryManager& pmm) {
    return std::make_shared<DevRootNode>(keyboard, timer, pmm);
}

} // namespace saynaa::fs
