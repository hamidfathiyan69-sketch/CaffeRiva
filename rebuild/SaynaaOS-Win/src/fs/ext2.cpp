#include "saynaa/fs/ext2.hpp"

#include <algorithm>
#include <cstring>
#include <mutex>

namespace saynaa::fs {

namespace {

struct Ext2Volume {
    std::vector<std::uint8_t> image;
    std::uint32_t blockSize{1024};
    std::uint32_t inodeSize{128};
    std::uint32_t inodesPerGroup{0};
    std::uint32_t inodesCount{0};
    std::uint32_t blocksCount{0};
    std::uint32_t gdtOffset{2048};

    [[nodiscard]] const std::uint8_t* blockPtr(std::uint32_t blockNum) const noexcept {
        if (blockNum == 0) {
            return nullptr;
        }
        const std::uint64_t off = static_cast<std::uint64_t>(blockNum) * blockSize;
        if (off + blockSize > image.size()) {
            return nullptr;
        }
        return image.data() + off;
    }

    [[nodiscard]] const Ext2Inode* getInode(std::uint32_t inodeNo) const noexcept {
        if (inodeNo == 0 || inodeNo > inodesCount || inodesPerGroup == 0) {
            return nullptr;
        }
        const std::uint32_t group = (inodeNo - 1u) / inodesPerGroup;
        const std::uint32_t index = (inodeNo - 1u) % inodesPerGroup;
        const std::uint64_t gdOff = gdtOffset + static_cast<std::uint64_t>(group) * sizeof(Ext2GroupDesc);
        if (gdOff + sizeof(Ext2GroupDesc) > image.size()) {
            return nullptr;
        }
        Ext2GroupDesc gd{};
        std::memcpy(&gd, image.data() + gdOff, sizeof(gd));
        const std::uint64_t tableOff =
            static_cast<std::uint64_t>(gd.inode_table) * blockSize +
            static_cast<std::uint64_t>(index) * inodeSize;
        if (tableOff + sizeof(Ext2Inode) > image.size()) {
            return nullptr;
        }
        return reinterpret_cast<const Ext2Inode*>(image.data() + tableOff);
    }

    [[nodiscard]] std::uint32_t getDataBlock(const Ext2Inode& inode, std::uint32_t fileBlockIdx) const noexcept {
        if (fileBlockIdx < 12u) {
            return inode.block[fileBlockIdx];
        }
        const std::uint32_t ptrsPerBlock = blockSize / 4u;
        const std::uint32_t indirectIdx = fileBlockIdx - 12u;
        if (indirectIdx < ptrsPerBlock && inode.block[12] != 0) {
            const auto* indPtr = blockPtr(inode.block[12]);
            if (!indPtr) {
                return 0;
            }
            std::uint32_t target = 0;
            std::memcpy(&target, indPtr + indirectIdx * 4u, sizeof(target));
            return target;
        }
        return 0;
    }
};

class Ext2Node final : public VfsNode {
public:
    Ext2Node(std::shared_ptr<Ext2Volume> vol, std::uint32_t ino, std::string nodeName)
        : vol_(std::move(vol)), inodeNo_(ino), name_(std::move(nodeName)) {
        if (const auto* raw = vol_->getInode(inodeNo_)) {
            inode_ = *raw;
        }
    }

    [[nodiscard]] std::string name() const override { return name_; }

    [[nodiscard]] std::uint32_t flags() const override {
        const std::uint16_t fmt = inode_.mode & 0xF000u;
        return (fmt == kExt2ModeDir) ? kNodeDir : kNodeFile;
    }

    [[nodiscard]] std::uint32_t size() const override { return inode_.size; }
    [[nodiscard]] std::uint32_t inode() const override { return inodeNo_; }

    SSize read(std::uint32_t offset, std::uint32_t len, std::uint8_t* buffer) override {
        if (!buffer || isDir()) {
            return -1;
        }
        if (offset >= inode_.size || len == 0) {
            return 0;
        }
        const std::uint32_t toRead = std::min<std::uint32_t>(len, inode_.size - offset);
        const std::uint32_t bs = vol_->blockSize;
        std::uint32_t blockIdx = offset / bs;
        std::uint32_t blockOff = offset % bs;
        std::uint32_t copied = 0;

        while (copied < toRead) {
            const std::uint32_t chunk = std::min<std::uint32_t>(bs - blockOff, toRead - copied);
            const std::uint32_t diskBlk = vol_->getDataBlock(inode_, blockIdx);
            if (diskBlk == 0) {
                std::memset(buffer + copied, 0, chunk);
            } else {
                const auto* ptr = vol_->blockPtr(diskBlk);
                if (!ptr) {
                    break;
                }
                std::memcpy(buffer + copied, ptr + blockOff, chunk);
            }
            copied += chunk;
            ++blockIdx;
            blockOff = 0;
        }
        return static_cast<SSize>(copied);
    }

    bool readdir(std::uint32_t index, Dirent& out) override {
        if (!isDir()) {
            return false;
        }
        std::uint32_t seen = 0;
        const std::uint32_t bs = vol_->blockSize;

        for (std::uint32_t b = 0; b < 12u; ++b) {
            const std::uint32_t blk = inode_.block[b];
            if (blk == 0) {
                continue;
            }
            const auto* ptr = vol_->blockPtr(blk);
            if (!ptr) {
                continue;
            }
            std::uint32_t off = 0;
            while (off + sizeof(Ext2DirentHeader) <= bs) {
                Ext2DirentHeader dh{};
                std::memcpy(&dh, ptr + off, sizeof(dh));
                if (dh.rec_len == 0) {
                    break;
                }
                if (dh.inode != 0 && dh.name_len > 0 && off + sizeof(dh) + dh.name_len <= bs) {
                    std::string entryName(
                        reinterpret_cast<const char*>(ptr + off + sizeof(dh)),
                        dh.name_len);
                    if (entryName != "." && entryName != "..") {
                        if (seen == index) {
                            out.name = std::move(entryName);
                            out.inode = dh.inode;
                            if (const auto* childIno = vol_->getInode(dh.inode)) {
                                out.size = childIno->size;
                                out.flags = ((childIno->mode & 0xF000u) == kExt2ModeDir)
                                                ? kNodeDir
                                                : kNodeFile;
                            }
                            return true;
                        }
                        ++seen;
                    }
                }
                off += dh.rec_len;
            }
        }
        return false;
    }

    std::shared_ptr<VfsNode> finddir(std::string_view childName) override {
        if (!isDir() || childName.empty()) {
            return nullptr;
        }
        const std::uint32_t bs = vol_->blockSize;
        for (std::uint32_t b = 0; b < 12u; ++b) {
            const std::uint32_t blk = inode_.block[b];
            if (blk == 0) {
                continue;
            }
            const auto* ptr = vol_->blockPtr(blk);
            if (!ptr) {
                continue;
            }
            std::uint32_t off = 0;
            while (off + sizeof(Ext2DirentHeader) <= bs) {
                Ext2DirentHeader dh{};
                std::memcpy(&dh, ptr + off, sizeof(dh));
                if (dh.rec_len == 0) {
                    break;
                }
                if (dh.inode != 0 && dh.name_len == childName.size() &&
                    off + sizeof(dh) + dh.name_len <= bs) {
                    const std::string_view entryView(
                        reinterpret_cast<const char*>(ptr + off + sizeof(dh)),
                        dh.name_len);
                    if (entryView == childName) {
                        return std::make_shared<Ext2Node>(vol_, dh.inode, std::string(childName));
                    }
                }
                off += dh.rec_len;
            }
        }
        return nullptr;
    }

private:
    std::shared_ptr<Ext2Volume> vol_;
    std::uint32_t inodeNo_;
    std::string name_;
    Ext2Inode inode_{};
};

// -------------------- Writable In-Memory RamFS --------------------

class RamFsFileNode final : public VfsNode {
public:
    RamFsFileNode(std::string fileName, std::uint32_t ino, std::vector<std::uint8_t> initial)
        : name_(std::move(fileName)), inode_(ino), data_(std::move(initial)) {}

    [[nodiscard]] std::string name() const override { return name_; }
    [[nodiscard]] std::uint32_t flags() const override { return kNodeFile; }
    [[nodiscard]] std::uint32_t size() const override {
        std::lock_guard<std::mutex> lock(mutex_);
        return static_cast<std::uint32_t>(data_.size());
    }
    [[nodiscard]] std::uint32_t inode() const override { return inode_; }

    SSize read(std::uint32_t offset, std::uint32_t len, std::uint8_t* buffer) override {
        if (!buffer) {
            return -1;
        }
        std::lock_guard<std::mutex> lock(mutex_);
        if (offset >= data_.size() || len == 0) {
            return 0;
        }
        const std::size_t avail = std::min<std::size_t>(len, data_.size() - offset);
        std::memcpy(buffer, data_.data() + offset, avail);
        return static_cast<SSize>(avail);
    }

    SSize write(std::uint32_t offset, std::uint32_t len, const std::uint8_t* buffer) override {
        std::lock_guard<std::mutex> lock(mutex_);
        if (offset == 0) {
            data_.clear();
        }
        if (len == 0) {
            return 0;
        }
        if (!buffer) {
            return -1;
        }
        if (offset + len > data_.size()) {
            data_.resize(offset + len, 0);
        }
        std::memcpy(data_.data() + offset, buffer, len);
        return static_cast<SSize>(len);
    }

private:
    std::string name_;
    std::uint32_t inode_;
    std::vector<std::uint8_t> data_;
    mutable std::mutex mutex_;
};

class RamFsDirNode final : public VfsNode {
public:
    RamFsDirNode(std::string dirName, std::uint32_t ino)
        : name_(std::move(dirName)), inode_(ino) {}

    [[nodiscard]] std::string name() const override { return name_; }
    [[nodiscard]] std::uint32_t flags() const override { return kNodeDir; }
    [[nodiscard]] std::uint32_t size() const override {
        std::lock_guard<std::mutex> lock(mutex_);
        return static_cast<std::uint32_t>(children_.size());
    }
    [[nodiscard]] std::uint32_t inode() const override { return inode_; }

    bool readdir(std::uint32_t index, Dirent& out) override {
        std::lock_guard<std::mutex> lock(mutex_);
        if (index >= children_.size()) {
            return false;
        }
        const auto& c = children_[index];
        out.name = c->name();
        out.inode = c->inode();
        out.flags = c->flags();
        out.size = c->size();
        return true;
    }

    std::shared_ptr<VfsNode> finddir(std::string_view childName) override {
        std::lock_guard<std::mutex> lock(mutex_);
        for (const auto& c : children_) {
            if (c->name() == childName) {
                return c;
            }
        }
        return nullptr;
    }

    bool createFile(std::string_view childName, const std::vector<std::uint8_t>& initialData) override {
        if (childName.empty() || childName == "." || childName == "..") {
            return false;
        }
        std::lock_guard<std::mutex> lock(mutex_);
        for (const auto& c : children_) {
            if (c->name() == childName) {
                return false;
            }
        }
        children_.push_back(std::make_shared<RamFsFileNode>(
            std::string(childName), nextInode(), initialData));
        return true;
    }

    bool createDir(std::string_view childName) override {
        if (childName.empty() || childName == "." || childName == "..") {
            return false;
        }
        std::lock_guard<std::mutex> lock(mutex_);
        for (const auto& c : children_) {
            if (c->name() == childName) {
                return false;
            }
        }
        children_.push_back(std::make_shared<RamFsDirNode>(
            std::string(childName), nextInode()));
        return true;
    }

    bool removeChild(std::string_view childName) override {
        std::lock_guard<std::mutex> lock(mutex_);
        for (auto it = children_.begin(); it != children_.end(); ++it) {
            if ((*it)->name() == childName) {
                if ((*it)->isDir() && (*it)->size() > 0) {
                    return false; // Refuse removing non-empty directory
                }
                children_.erase(it);
                return true;
            }
        }
        return false;
    }

private:
    static std::uint32_t nextInode() noexcept {
        static std::uint32_t counter = 50000;
        return ++counter;
    }

    std::string name_;
    std::uint32_t inode_;
    std::vector<std::shared_ptr<VfsNode>> children_;
    mutable std::mutex mutex_;
};

// -------------------- Ext2 Ramdisk Image Builder --------------------

class Ext2Builder {
public:
    static constexpr std::uint32_t kBlockSize = 1024;
    static constexpr std::uint32_t kTotalBlocks = 512; // 512 KiB compact valid ext2 image
    static constexpr std::uint32_t kTotalInodes = 128;
    static constexpr std::uint32_t kInodeSize = 128;
    // Layout (1024-byte blocks):
    // Block 0: Boot sector (zero)
    // Block 1: Superblock
    // Block 2: Block Group Descriptor Table
    // Block 3: Block Bitmap
    // Block 4: Inode Bitmap
    // Blocks 5..20: Inode Table (128 inodes * 128 bytes = 16,384 bytes = 16 blocks)
    // Blocks 21..511: Data blocks
    static constexpr std::uint32_t kBlockBitmapBlk = 3;
    static constexpr std::uint32_t kInodeBitmapBlk = 4;
    static constexpr std::uint32_t kInodeTableBlk = 5;
    static constexpr std::uint32_t kFirstDataBlk = 21;

    Ext2Builder() : img_(kTotalBlocks * kBlockSize, 0u) {
        // Pre-fill trailing padding bits in block & inode bitmaps with 1s per ext2 specification
        auto* bbm = img_.data() + kBlockBitmapBlk * kBlockSize;
        for (std::uint32_t bit = kTotalBlocks - 1u; bit < kBlockSize * 8u; ++bit) {
            bbm[bit / 8u] |= static_cast<std::uint8_t>(1u << (bit % 8u));
        }
        auto* ibm = img_.data() + kInodeBitmapBlk * kBlockSize;
        for (std::uint32_t bit = kTotalInodes; bit < kBlockSize * 8u; ++bit) {
            ibm[bit / 8u] |= static_cast<std::uint8_t>(1u << (bit % 8u));
        }

        for (std::uint32_t b = 1; b < kFirstDataBlk; ++b) {
            markBlockUsed(b);
        }
        // Write empty reserved root/special inodes; inode 2 will be overwritten by writeDirectory
        for (std::uint32_t ino = 1; ino <= 10; ++ino) {
            markInodeUsed(ino);
        }
        nextInode_ = 11;
        nextBlock_ = kFirstDataBlk;
    }

    std::uint32_t allocInode() {
        const std::uint32_t ino = nextInode_++;
        markInodeUsed(ino);
        return ino;
    }

    std::uint32_t allocBlock() {
        const std::uint32_t blk = nextBlock_++;
        markBlockUsed(blk);
        return blk;
    }

    void writeRegularFile(std::uint32_t ino, std::string_view bytes, std::uint16_t perms = 0644u) {
        Ext2Inode node{};
        node.mode = static_cast<std::uint16_t>(kExt2ModeReg | perms);
        node.size = static_cast<std::uint32_t>(bytes.size());
        node.links_count = 1;
        node.mtime = 1764547200u;
        node.ctime = 1764547200u;

        std::size_t offset = 0;
        std::uint32_t blkIdx = 0;
        while (offset < bytes.size() && blkIdx < 12u) {
            const std::uint32_t blk = allocBlock();
            node.block[blkIdx++] = blk;
            const std::size_t chunk = std::min<std::size_t>(kBlockSize, bytes.size() - offset);
            std::memcpy(img_.data() + blk * kBlockSize, bytes.data() + offset, chunk);
            offset += chunk;
        }
        node.blocks = blkIdx * (kBlockSize / 512u);
        storeInode(ino, node);
    }

    struct DirItem {
        std::uint32_t ino;
        std::string name;
        std::uint8_t fileType; // 1 = reg, 2 = dir
    };

    void writeDirectory(std::uint32_t dirIno, std::uint32_t parentIno, const std::vector<DirItem>& items) {
        std::vector<DirItem> all;
        all.push_back({dirIno, ".", 2});
        all.push_back({parentIno, "..", 2});
        for (const auto& it : items) {
            all.push_back(it);
        }

        const std::uint32_t blk = allocBlock();
        std::uint8_t* blkPtr = img_.data() + blk * kBlockSize;
        std::uint32_t off = 0;

        for (std::size_t i = 0; i < all.size(); ++i) {
            const auto& item = all[i];
            const auto rawLen = static_cast<std::uint16_t>(sizeof(Ext2DirentHeader) + item.name.size());
            const auto alignedLen = static_cast<std::uint16_t>((rawLen + 3u) & ~3u);
            const bool isLast = (i + 1 == all.size());
            const std::uint16_t recLen = isLast
                                             ? static_cast<std::uint16_t>(kBlockSize - off)
                                             : alignedLen;

            Ext2DirentHeader dh{};
            dh.inode = item.ino;
            dh.rec_len = recLen;
            dh.name_len = static_cast<std::uint8_t>(item.name.size());
            dh.file_type = item.fileType;

            std::memcpy(blkPtr + off, &dh, sizeof(dh));
            std::memcpy(blkPtr + off + sizeof(dh), item.name.data(), item.name.size());
            off += recLen;
        }

        std::uint16_t subDirCount = 0;
        for (const auto& it : items) {
            if (it.fileType == 2) {
                ++subDirCount;
            }
        }

        Ext2Inode node{};
        node.mode = static_cast<std::uint16_t>(kExt2ModeDir | 0755u);
        node.size = kBlockSize;
        node.links_count = static_cast<std::uint16_t>(2u + subDirCount);
        node.blocks = kBlockSize / 512u;
        node.block[0] = blk;
        node.mtime = 1764547200u;
        node.ctime = 1764547200u;
        storeInode(dirIno, node);
        ++usedDirs_;
    }

    std::vector<std::uint8_t> finalize() {
        Ext2Superblock sb{};
        sb.inodes_count = kTotalInodes;
        sb.blocks_count = kTotalBlocks;
        sb.free_blocks_count = kTotalBlocks - usedBlocks_;
        sb.free_inodes_count = kTotalInodes - usedInodes_;
        sb.first_data_block = 1;
        sb.log_block_size = 0; // 1024 << 0 = 1024
        sb.log_frag_size = 0;
        sb.blocks_per_group = kTotalBlocks * 8u;
        sb.frags_per_group = kTotalBlocks * 8u;
        sb.inodes_per_group = kTotalInodes;
        sb.mtime = 1764547200u;
        sb.wtime = 1764547200u;
        sb.mnt_count = 1;
        sb.max_mnt_count = 20;
        sb.magic = kExt2SuperMagic;
        sb.state = 1; // clean
        sb.errors = 1;
        sb.rev_level = 1;
        sb.first_ino = 11;
        sb.inode_size = kInodeSize;
        sb.feature_incompat = 0x0002u; // EXT2_FEATURE_INCOMPAT_FILETYPE
        std::memcpy(sb.volume_name, "SAYNAA_OS", 9);

        std::memcpy(img_.data() + 1024u, &sb, sizeof(sb));

        Ext2GroupDesc gd{};
        gd.block_bitmap = kBlockBitmapBlk;
        gd.inode_bitmap = kInodeBitmapBlk;
        gd.inode_table = kInodeTableBlk;
        gd.free_blocks_count = static_cast<std::uint16_t>(sb.free_blocks_count);
        gd.free_inodes_count = static_cast<std::uint16_t>(sb.free_inodes_count);
        gd.used_dirs_count = usedDirs_;

        std::memcpy(img_.data() + 2048u, &gd, sizeof(gd));
        return std::move(img_);
    }

private:
    void markBlockUsed(std::uint32_t blk) {
        if (blk == 0 || blk >= kTotalBlocks) {
            return;
        }
        // In 1024B-block ext2 (first_data_block = 1), bit 0 of block bitmap corresponds to block 1.
        const std::uint32_t bit = blk - 1u;
        auto* bm = img_.data() + kBlockBitmapBlk * kBlockSize;
        const std::uint8_t mask = static_cast<std::uint8_t>(1u << (bit % 8u));
        if ((bm[bit / 8u] & mask) == 0u) {
            bm[bit / 8u] |= mask;
            ++usedBlocks_;
        }
    }

    void markInodeUsed(std::uint32_t ino) {
        if (ino == 0 || ino > kTotalInodes) {
            return;
        }
        const std::uint32_t bit = ino - 1u;
        auto* bm = img_.data() + kInodeBitmapBlk * kBlockSize;
        const std::uint8_t mask = static_cast<std::uint8_t>(1u << (bit % 8u));
        if ((bm[bit / 8u] & mask) == 0u) {
            bm[bit / 8u] |= mask;
            ++usedInodes_;
        }
    }

    void storeInode(std::uint32_t ino, const Ext2Inode& node) {
        const std::uint32_t off = kInodeTableBlk * kBlockSize + (ino - 1u) * kInodeSize;
        std::memcpy(img_.data() + off, &node, sizeof(node));
    }

    std::vector<std::uint8_t> img_;
    std::uint32_t nextInode_{11};
    std::uint32_t nextBlock_{kFirstDataBlk};
    std::uint32_t usedBlocks_{1}; // block 0 boot sector counted
    std::uint32_t usedInodes_{0};
    std::uint16_t usedDirs_{0};
};

} // namespace

std::shared_ptr<VfsNode> mountExt2Image(
    std::vector<std::uint8_t> imageBytes,
    Ext2MountInfo* infoOut) {
    if (imageBytes.size() < 2048u) {
        return nullptr;
    }

    Ext2Superblock sb{};
    std::memcpy(&sb, imageBytes.data() + 1024u, sizeof(sb));
    if (sb.magic != kExt2SuperMagic || sb.log_block_size > 6u) {
        return nullptr;
    }

    auto vol = std::make_shared<Ext2Volume>();
    vol->blockSize = 1024u << sb.log_block_size;
    vol->inodeSize = (sb.rev_level >= 1 && sb.inode_size >= 128u) ? sb.inode_size : 128u;
    vol->inodesPerGroup = sb.inodes_per_group;
    vol->inodesCount = sb.inodes_count;
    vol->blocksCount = sb.blocks_count;
    vol->gdtOffset = (vol->blockSize == 1024u) ? 2048u : vol->blockSize;
    vol->image = std::move(imageBytes);

    if (!vol->getInode(2u)) {
        return nullptr;
    }

    if (infoOut) {
        infoOut->blockSize = vol->blockSize;
        infoOut->inodesCount = vol->inodesCount;
        infoOut->blocksCount = vol->blocksCount;
        const std::size_t vlen = strnlen(sb.volume_name, sizeof(sb.volume_name));
        infoOut->volumeName.assign(sb.volume_name, vlen);
    }

    return std::make_shared<Ext2Node>(std::move(vol), 2u, "/");
}

std::vector<std::uint8_t> buildDefaultExt2Ramdisk(const std::vector<std::string>& binProgramNames) {
    Ext2Builder b;

    // Create /bin with 32-bit ELF stub headers so `ls -l /bin` and `hexdump /bin/shell` show realistic ELF binaries
    const std::uint32_t binDirIno = b.allocInode();
    std::vector<Ext2Builder::DirItem> binItems;
    for (const auto& prog : binProgramNames) {
        const std::uint32_t pIno = b.allocInode();
        std::string elfStub;
        elfStub.push_back('\x7F');
        elfStub.append("ELF");
        elfStub.push_back('\x01'); // ELFCLASS32
        elfStub.push_back('\x01'); // Little-endian
        elfStub.push_back('\x01'); // Version 1
        elfStub.append(9, '\0');
        elfStub.append("SAYNAA_WIN_APPLET:");
        elfStub.append(prog);
        elfStub.push_back('\n');
        b.writeRegularFile(pIno, elfStub, 0755u);
        binItems.push_back({pIno, prog, 1});
    }
    b.writeDirectory(binDirIno, 2u, binItems);

    // Create /etc
    const std::uint32_t etcDirIno = b.allocInode();
    const std::uint32_t motdIno = b.allocInode();
    const std::uint32_t releaseIno = b.allocInode();

    b.writeRegularFile(motdIno,
        "Welcome to Saynaa OS v0.0.6 (Windows C++20 Edition)\n"
        "Subsystems: PMM, VFS, Ext2, DevFS, RR-Sched, VBE 1024x768.\n"
        "Type 'help' for commands, or 'sysinfo' for diagnostics.\n");

    b.writeRegularFile(releaseIno,
        "NAME=\"Saynaa OS\"\n"
        "VERSION=\"0.0.6\"\n"
        "ID=saynaa\n"
        "ARCH=\"x86_32-model / win64-host\"\n"
        "LICENSE=\"MIT\"\n");

    b.writeDirectory(etcDirIno, 2u, {
        {motdIno, "motd", 1},
        {releaseIno, "os-release", 1}
    });

    // Create /docs
    const std::uint32_t docsDirIno = b.allocInode();
    const std::uint32_t archDocIno = b.allocInode();
    b.writeRegularFile(archDocIno,
        "Saynaa OS Architecture Summary\n"
        "------------------------------\n"
        "- Display:    1024x768x32bpp VBE Framebuffer with 8x8 bitmap font & vertical scroll\n"
        "- Memory:     4 KiB Physical Frame Bitmap Allocator (32 MiB simulated physical RAM)\n"
        "- Filesystem: VFS + Specification-compliant Ext2 ramdisk + /dev + writable /home & /tmp\n"
        "- Scheduler:  Circular Round-Robin process ring + INT 0x30 syscall interface\n");
    b.writeDirectory(docsDirIno, 2u, {
        {archDocIno, "architecture.txt", 1}
    });

    // Root directory (inode 2)
    b.writeDirectory(2u, 2u, {
        {binDirIno, "bin", 2},
        {etcDirIno, "etc", 2},
        {docsDirIno, "docs", 2}
    });

    return b.finalize();
}

std::shared_ptr<VfsNode> createRamFsDir(std::string name) {
    return std::make_shared<RamFsDirNode>(std::move(name), 40000u);
}

} // namespace saynaa::fs
