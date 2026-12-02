#include "saynaa/fs/vfs.hpp"
#include "saynaa/fs/pathutil.hpp"

#include <algorithm>
#include <unordered_set>

namespace saynaa::fs {

void Vfs::setRoot(std::shared_ptr<VfsNode> root) {
    root_ = std::move(root);
}

void Vfs::mountSubtree(std::string_view mountPath, std::shared_ptr<VfsNode> rootNode) {
    if (!rootNode) {
        return;
    }
    const std::string norm = normalizePath(mountPath);
    for (auto& m : mounts_) {
        if (m.path == norm) {
            m.node = std::move(rootNode);
            return;
        }
    }
    mounts_.push_back(MountPoint{norm, std::move(rootNode)});
    // Match longest mount prefix first
    std::sort(mounts_.begin(), mounts_.end(), [](const MountPoint& a, const MountPoint& b) {
        return a.path.size() > b.path.size();
    });
}

std::shared_ptr<VfsNode> Vfs::lookup(std::string_view absPath) const {
    if (!root_) {
        return nullptr;
    }
    const std::string norm = normalizePath(absPath);

    // Check mounted subtrees first (longest prefix match)
    for (const auto& m : mounts_) {
        if (norm == m.path) {
            return m.node;
        }
        if (m.path != "/" &&
            norm.size() > m.path.size() &&
            norm.compare(0, m.path.size(), m.path) == 0 &&
            norm[m.path.size()] == '/') {
            std::shared_ptr<VfsNode> cur = m.node;
            std::string_view rel = std::string_view(norm).substr(m.path.size() + 1);
            std::size_t pos = 0;
            while (cur && pos < rel.size()) {
                const auto nextSlash = rel.find('/', pos);
                const auto seg = (nextSlash == std::string_view::npos)
                                     ? rel.substr(pos)
                                     : rel.substr(pos, nextSlash - pos);
                if (!seg.empty()) {
                    cur = cur->finddir(seg);
                }
                if (nextSlash == std::string_view::npos) {
                    break;
                }
                pos = nextSlash + 1;
            }
            return cur;
        }
    }

    if (norm == "/") {
        return root_;
    }

    std::shared_ptr<VfsNode> current = root_;
    std::string_view rest = std::string_view(norm).substr(1);
    std::size_t pos = 0;
    while (current && pos < rest.size()) {
        const auto nextSlash = rest.find('/', pos);
        const auto seg = (nextSlash == std::string_view::npos)
                             ? rest.substr(pos)
                             : rest.substr(pos, nextSlash - pos);
        if (!seg.empty()) {
            current = current->finddir(seg);
        }
        if (nextSlash == std::string_view::npos) {
            break;
        }
        pos = nextSlash + 1;
    }
    return current;
}

SSize Vfs::pread(std::string_view absPath, std::uint32_t offset, std::uint32_t len, std::uint8_t* buf) const {
    const auto node = lookup(absPath);
    if (!node || node->isDir()) {
        return -1;
    }
    return node->read(offset, len, buf);
}

bool Vfs::stat(std::string_view absPath, Stat& out) const {
    const auto node = lookup(absPath);
    if (!node) {
        return false;
    }
    out.flags = node->flags();
    out.size = node->size();
    out.inode = node->inode();
    return true;
}

bool Vfs::readdir(std::string_view absPath, std::uint32_t index, Dirent& out) const {
    const std::string norm = normalizePath(absPath);
    const auto dirNode = lookup(norm);
    if (!dirNode || !dirNode->isDir()) {
        return false;
    }

    // Collect underlying entries + synthetic direct child mountpoints without duplicates
    std::vector<Dirent> combined;
    std::unordered_set<std::string> seen;

    for (std::uint32_t i = 0;; ++i) {
        Dirent d{};
        if (!dirNode->readdir(i, d)) {
            break;
        }
        if (seen.insert(d.name).second) {
            combined.push_back(std::move(d));
        }
    }

    for (const auto& m : mounts_) {
        std::string mountParent;
        std::string mountName;
        if (splitParentAndName(m.path, mountParent, mountName) && mountParent == norm) {
            if (seen.insert(mountName).second) {
                Dirent md{};
                md.name = mountName;
                md.inode = m.node->inode();
                md.flags = m.node->flags();
                md.size = m.node->size();
                combined.push_back(std::move(md));
            }
        }
    }

    if (index >= combined.size()) {
        return false;
    }
    out = combined[index];
    return true;
}

bool Vfs::writeFile(std::string_view absPath, const std::vector<std::uint8_t>& data) {
    const std::string norm = normalizePath(absPath);
    if (auto existing = lookup(norm)) {
        if (existing->isDir()) {
            return false;
        }
        const SSize written = existing->write(0, static_cast<std::uint32_t>(data.size()), data.data());
        return written >= 0;
    }

    std::string parentPath;
    std::string fileName;
    if (!splitParentAndName(norm, parentPath, fileName)) {
        return false;
    }
    auto parent = lookup(parentPath);
    if (!parent || !parent->isDir()) {
        return false;
    }
    return parent->createFile(fileName, data);
}

bool Vfs::makeDir(std::string_view absPath) {
    std::string parentPath;
    std::string dirName;
    if (!splitParentAndName(absPath, parentPath, dirName)) {
        return false;
    }
    auto parent = lookup(parentPath);
    if (!parent || !parent->isDir()) {
        return false;
    }
    if (lookup(absPath) != nullptr) {
        return false;
    }
    return parent->createDir(dirName);
}

bool Vfs::unlinkPath(std::string_view absPath) {
    std::string parentPath;
    std::string childName;
    if (!splitParentAndName(absPath, parentPath, childName)) {
        return false;
    }
    auto parent = lookup(parentPath);
    if (!parent || !parent->isDir()) {
        return false;
    }
    return parent->removeChild(childName);
}

} // namespace saynaa::fs
