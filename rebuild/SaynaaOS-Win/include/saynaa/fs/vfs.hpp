#pragma once

#include "saynaa/types.hpp"

#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace saynaa::fs {

struct Dirent {
    std::string name;
    std::uint32_t inode{0};
    std::uint32_t flags{0};
    std::uint32_t size{0};
};

struct Stat {
    std::uint32_t flags{0};
    std::uint32_t size{0};
    std::uint32_t inode{0};
};

class VfsNode {
public:
    virtual ~VfsNode() = default;

    [[nodiscard]] virtual std::string name() const = 0;
    [[nodiscard]] virtual std::uint32_t flags() const = 0;
    [[nodiscard]] virtual std::uint32_t size() const = 0;
    [[nodiscard]] virtual std::uint32_t inode() const { return 0; }

    [[nodiscard]] bool isDir() const noexcept { return (flags() & kNodeDir) != 0; }
    [[nodiscard]] bool isFile() const noexcept { return (flags() & kNodeFile) != 0; }

    virtual SSize read(std::uint32_t offset, std::uint32_t len, std::uint8_t* buffer) {
        (void) offset;
        (void) len;
        (void) buffer;
        return -1;
    }

    virtual SSize write(std::uint32_t offset, std::uint32_t len, const std::uint8_t* buffer) {
        (void) offset;
        (void) len;
        (void) buffer;
        return -1;
    }

    virtual bool readdir(std::uint32_t index, Dirent& out) {
        (void) index;
        (void) out;
        return false;
    }

    virtual std::shared_ptr<VfsNode> finddir(std::string_view childName) {
        (void) childName;
        return nullptr;
    }

    virtual bool createFile(std::string_view childName, const std::vector<std::uint8_t>& initialData) {
        (void) childName;
        (void) initialData;
        return false;
    }

    virtual bool createDir(std::string_view childName) {
        (void) childName;
        return false;
    }

    virtual bool removeChild(std::string_view childName) {
        (void) childName;
        return false;
    }
};

class Vfs {
public:
    void setRoot(std::shared_ptr<VfsNode> root);
    [[nodiscard]] std::shared_ptr<VfsNode> root() const noexcept { return root_; }

    // Mounts a subtree (such as /dev or /home writable ramfs) at an absolute mount point.
    void mountSubtree(std::string_view mountPath, std::shared_ptr<VfsNode> rootNode);

    [[nodiscard]] std::shared_ptr<VfsNode> lookup(std::string_view absPath) const;
    [[nodiscard]] SSize pread(std::string_view absPath, std::uint32_t offset, std::uint32_t len, std::uint8_t* buf) const;
    [[nodiscard]] bool stat(std::string_view absPath, Stat& out) const;
    [[nodiscard]] bool readdir(std::string_view absPath, std::uint32_t index, Dirent& out) const;

    // Writable extensions for user convenience on Windows
    [[nodiscard]] bool writeFile(std::string_view absPath, const std::vector<std::uint8_t>& data);
    [[nodiscard]] bool makeDir(std::string_view absPath);
    [[nodiscard]] bool unlinkPath(std::string_view absPath);

private:
    struct MountPoint {
        std::string path;
        std::shared_ptr<VfsNode> node;
    };

    std::shared_ptr<VfsNode> root_;
    std::vector<MountPoint> mounts_;
};

} // namespace saynaa::fs
