#pragma once

#include "saynaa/fs/vfs.hpp"

#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace saynaa::fs {

inline constexpr std::uint16_t kExt2SuperMagic = 0xEF53u;
inline constexpr std::uint16_t kExt2ModeDir    = 0x4000u;
inline constexpr std::uint16_t kExt2ModeReg    = 0x8000u;

#pragma pack(push, 1)
struct Ext2Superblock {
    std::uint32_t inodes_count;
    std::uint32_t blocks_count;
    std::uint32_t r_blocks_count;
    std::uint32_t free_blocks_count;
    std::uint32_t free_inodes_count;
    std::uint32_t first_data_block;
    std::uint32_t log_block_size;
    std::uint32_t log_frag_size;
    std::uint32_t blocks_per_group;
    std::uint32_t frags_per_group;
    std::uint32_t inodes_per_group;
    std::uint32_t mtime;
    std::uint32_t wtime;
    std::uint16_t mnt_count;
    std::uint16_t max_mnt_count;
    std::uint16_t magic;
    std::uint16_t state;
    std::uint16_t errors;
    std::uint16_t minor_rev_level;
    std::uint32_t lastcheck;
    std::uint32_t checkinterval;
    std::uint32_t creator_os;
    std::uint32_t rev_level;
    std::uint16_t def_resuid;
    std::uint16_t def_resgid;
    std::uint32_t first_ino;
    std::uint16_t inode_size;
    std::uint16_t block_group_nr;
    std::uint32_t feature_compat;
    std::uint32_t feature_incompat;
    std::uint32_t feature_ro_compat;
    std::uint8_t  uuid[16];
    char          volume_name[16];
    char          last_mounted[64];
    std::uint32_t algo_bitmap;
};

struct Ext2GroupDesc {
    std::uint32_t block_bitmap;
    std::uint32_t inode_bitmap;
    std::uint32_t inode_table;
    std::uint16_t free_blocks_count;
    std::uint16_t free_inodes_count;
    std::uint16_t used_dirs_count;
    std::uint16_t pad;
    std::uint8_t  reserved[12];
};

struct Ext2Inode {
    std::uint16_t mode;
    std::uint16_t uid;
    std::uint32_t size;
    std::uint32_t atime;
    std::uint32_t ctime;
    std::uint32_t mtime;
    std::uint32_t dtime;
    std::uint16_t gid;
    std::uint16_t links_count;
    std::uint32_t blocks;
    std::uint32_t flags;
    std::uint32_t osd1;
    std::uint32_t block[15];
    std::uint32_t generation;
    std::uint32_t file_acl;
    std::uint32_t dir_acl;
    std::uint32_t faddr;
    std::uint8_t  osd2[12];
};

struct Ext2DirentHeader {
    std::uint32_t inode;
    std::uint16_t rec_len;
    std::uint8_t  name_len;
    std::uint8_t  file_type;
};
#pragma pack(pop)

static_assert(sizeof(Ext2GroupDesc) == 32, "Ext2GroupDesc must be 32 bytes");
static_assert(sizeof(Ext2Inode) == 128, "Ext2Inode must be 128 bytes");
static_assert(sizeof(Ext2DirentHeader) == 8, "Ext2DirentHeader must be 8 bytes");

struct Ext2MountInfo {
    std::uint32_t blockSize{0};
    std::uint32_t inodesCount{0};
    std::uint32_t blocksCount{0};
    std::string volumeName;
};

// Mounts a raw ext2 disk image from memory (matching Saynaa OS ext2_mount).
[[nodiscard]] std::shared_ptr<VfsNode> mountExt2Image(
    std::vector<std::uint8_t> imageBytes,
    Ext2MountInfo* infoOut = nullptr);

// Generates a genuine, specification-compliant ext2 ramdisk image in memory
// containing /bin/* stubs, /etc/motd, /etc/os-release, /docs/*, and /home/user/*
// so SaynaaOS.exe boots out-of-the-box on Windows without external tools.
[[nodiscard]] std::vector<std::uint8_t> buildDefaultExt2Ramdisk(
    const std::vector<std::string>& binProgramNames);

// Creates a writable in-memory directory tree (mounted at /home and /tmp, or as an overlay)
[[nodiscard]] std::shared_ptr<VfsNode> createRamFsDir(std::string name);

} // namespace saynaa::fs
