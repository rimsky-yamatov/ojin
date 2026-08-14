#include "ojin/fs.h"
#include "ojin/ata.h"
#include "ojin/heap.h"
#include "ojin/serial.h"
#include "liteclib.h"

namespace fs {
namespace {

constexpr u32 MAGIC = 0x4E494A4F;
constexpr u32 SECTORS_PER_BLOCK = BLOCK_SIZE / ata::SECTOR_SIZE;
constexpr u32 NOT_FOUND = 0xFFFFFFFFu;
constexpr int MAX_OPEN_FILES = 64;

struct __attribute__((packed)) Superblock {
    u32 magic, version, total_blocks, bitmap_start, bitmap_blocks;
    u32 inode_table_start, inode_table_blocks, inode_count, data_start;
};
struct Inode { u32 type; u32 size; u32 direct[12]; u32 indirect; u32 reserved; };
static_assert(sizeof(Inode) == 64, "Inode must stay 64 bytes");
struct DiskDirEntry { u32 inode; char name[MAX_NAME + 1]; u32 type; };
constexpr u32 ENTRIES_PER_BLOCK = BLOCK_SIZE / sizeof(DiskDirEntry);
struct OpenFile { bool valid; u32 inode_idx; u32 offset; };

Superblock g_sb;
u8* g_bitmap = nullptr;
Inode* g_inodes = nullptr;
OpenFile g_open_files[MAX_OPEN_FILES];

void read_block(u32 blk, void* buf) { ata::read_sectors(blk * SECTORS_PER_BLOCK, SECTORS_PER_BLOCK, buf); }
void write_block(u32 blk, const void* buf) { ata::write_sectors(blk * SECTORS_PER_BLOCK, SECTORS_PER_BLOCK, buf); }

