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

bool bitmap_test(u32 b) { return g_bitmap[b/8] & (1 << (b%8)); }
void bitmap_set(u32 b) { g_bitmap[b/8] |= (u8)(1 << (b%8)); }
void bitmap_clear(u32 b) { g_bitmap[b/8] &= (u8)~(1 << (b%8)); }
void flush_bitmap() { for (u32 b = 0; b < g_sb.bitmap_blocks; b++) write_block(g_sb.bitmap_start + b, g_bitmap + (u64)b * BLOCK_SIZE); }

u32 alloc_block() {
    for (u32 b = g_sb.data_start; b < g_sb.total_blocks; b++) {
        if (!bitmap_test(b)) { bitmap_set(b); flush_bitmap(); return b; }
    }
    return 0;
}
void free_block(u32 blk) { if (blk == 0) return; bitmap_clear(blk); flush_bitmap(); }

void write_inode(u32 idx) {
    u32 inodes_per_block = BLOCK_SIZE / sizeof(Inode);
    u32 block_off = idx / inodes_per_block;
    u32 base_idx = block_off * inodes_per_block;
    write_block(g_sb.inode_table_start + block_off, &g_inodes[base_idx]);
}
void flush_all_inodes() { for (u32 b = 0; b < g_sb.inode_table_blocks; b++) write_block(g_sb.inode_table_start + b, (u8*)g_inodes + (u64)b * BLOCK_SIZE); }
u32 alloc_inode() { for (u32 i = 1; i < g_sb.inode_count; i++) if (g_inodes[i].type == TYPE_FREE) return i; return NOT_FOUND; }

u32 block_for_index(Inode& inode, u32 file_blk_idx, bool alloc) {
    if (file_blk_idx < 12) {
        if (inode.direct[file_blk_idx] == 0 && alloc) inode.direct[file_blk_idx] = alloc_block();
        return inode.direct[file_blk_idx];
    }
    u32 ind_idx = file_blk_idx - 12;
    constexpr u32 PTRS_PER_BLOCK = BLOCK_SIZE / sizeof(u32);
    if (ind_idx >= PTRS_PER_BLOCK) return 0;
    static u8 zero_block[BLOCK_SIZE];
    if (inode.indirect == 0) {
        if (!alloc) return 0;
        inode.indirect = alloc_block();
        if (!inode.indirect) return 0;
        write_block(inode.indirect, zero_block);
    }
    static u32 ptrs[PTRS_PER_BLOCK];
    read_block(inode.indirect, ptrs);
    if (ptrs[ind_idx] == 0 && alloc) { ptrs[ind_idx] = alloc_block(); write_block(inode.indirect, ptrs); }
    return ptrs[ind_idx];
}

u32 dir_find(u32 dir_idx, const char* name) {
    Inode& dir = g_inodes[dir_idx];
    u32 num_blocks = (dir.size + BLOCK_SIZE - 1) / BLOCK_SIZE;
    static DiskDirEntry entries[ENTRIES_PER_BLOCK];
    for (u32 b = 0; b < num_blocks; b++) {
        u32 blk = block_for_index(dir, b, false);
        if (!blk) continue;
        read_block(blk, entries);
        for (u32 i = 0; i < ENTRIES_PER_BLOCK; i++)
            if (entries[i].inode != 0 && strcmp(entries[i].name, name) == 0) return entries[i].inode;
    }
    return NOT_FOUND;
}
bool dir_add_entry(u32 dir_idx, const char* name, u32 child_inode, u32 child_type) {
    Inode& dir = g_inodes[dir_idx];
    u32 num_blocks = (dir.size + BLOCK_SIZE - 1) / BLOCK_SIZE;
    static DiskDirEntry entries[ENTRIES_PER_BLOCK];
    for (u32 b = 0; b < num_blocks; b++) {
        u32 blk = block_for_index(dir, b, false);
        if (!blk) continue;
        read_block(blk, entries);
        for (u32 i = 0; i < ENTRIES_PER_BLOCK; i++) {
            if (entries[i].inode == 0) {
                entries[i].inode = child_inode;
                strncpy(entries[i].name, name, MAX_NAME); entries[i].name[MAX_NAME] = 0;
                entries[i].type = child_type;
                write_block(blk, entries);
                return true;
            }
        }
    }
    u32 new_blk = block_for_index(dir, num_blocks, true);
    if (!new_blk) return false;
    memset(entries, 0, sizeof(entries));
    entries[0].inode = child_inode;
    strncpy(entries[0].name, name, MAX_NAME); entries[0].name[MAX_NAME] = 0;
    entries[0].type = child_type;
    write_block(new_blk, entries);
    dir.size = (num_blocks + 1) * BLOCK_SIZE;
    write_inode(dir_idx);
    return true;
}
bool dir_remove_entry(u32 dir_idx, const char* name) {
    Inode& dir = g_inodes[dir_idx];
    u32 num_blocks = (dir.size + BLOCK_SIZE - 1) / BLOCK_SIZE;
    static DiskDirEntry entries[ENTRIES_PER_BLOCK];
    for (u32 b = 0; b < num_blocks; b++) {
        u32 blk = block_for_index(dir, b, false);
        if (!blk) continue;
        read_block(blk, entries);
        for (u32 i = 0; i < ENTRIES_PER_BLOCK; i++) {
            if (entries[i].inode != 0 && strcmp(entries[i].name, name) == 0) {
                entries[i].inode = 0; write_block(blk, entries); return true;
            }
        }
    }
    return false;
}
bool dir_is_empty(u32 dir_idx) {
    Inode& dir = g_inodes[dir_idx];
    u32 num_blocks = (dir.size + BLOCK_SIZE - 1) / BLOCK_SIZE;
    static DiskDirEntry entries[ENTRIES_PER_BLOCK];
    for (u32 b = 0; b < num_blocks; b++) {
        u32 blk = block_for_index(dir, b, false);
        if (!blk) continue;
        read_block(blk, entries);
        for (u32 i = 0; i < ENTRIES_PER_BLOCK; i++) if (entries[i].inode != 0) return false;
    }
    return true;
}

u32 resolve_path(const char* path) {
    if (path[0] == '\0' || (path[0] == '/' && path[1] == '\0')) return ROOT_INODE;
    u32 cur = ROOT_INODE;
    const char* p = path;
    if (*p == '/') p++;
    char comp[MAX_NAME + 1];
    while (*p) {
        int i = 0;
        while (*p && *p != '/' && i < MAX_NAME) comp[i++] = *p++;
        comp[i] = 0;
        while (*p == '/') p++;
        if (i == 0) break;
        if (g_inodes[cur].type != TYPE_DIR) return NOT_FOUND;
        u32 next = dir_find(cur, comp);
        if (next == NOT_FOUND) return NOT_FOUND;
        cur = next;
    }
    return cur;
}
bool resolve_parent(const char* path, u32& parent_out, char* name_out) {
    char buf[MAX_PATH];
    strncpy(buf, path, MAX_PATH - 1); buf[MAX_PATH - 1] = 0;
    u32 len = (u32)strlen(buf);
    while (len > 1 && buf[len - 1] == '/') { buf[len - 1] = 0; len--; }
    if (len == 0) return false;
    char* last_slash = (char*)strrchr(buf, '/');
    if (!last_slash) {
        strncpy(name_out, buf, MAX_NAME); name_out[MAX_NAME] = 0;
        parent_out = ROOT_INODE;
        return name_out[0] != 0;
    }
    strncpy(name_out, last_slash + 1, MAX_NAME); name_out[MAX_NAME] = 0;
    if (last_slash == buf) { parent_out = ROOT_INODE; }
    else {
        *last_slash = 0;
        u32 p = resolve_path(buf);
        if (p == NOT_FOUND || g_inodes[p].type != TYPE_DIR) return false;
        parent_out = p;
    }
    return name_out[0] != 0;
}

} // namespace

bool init() {
    u32 total_sectors = ata::total_sectors();
    u32 total_blocks = total_sectors / SECTORS_PER_BLOCK;
    static u8 sb_buf[BLOCK_SIZE];
    read_block(0, sb_buf);
    memcpy(&g_sb, sb_buf, sizeof(Superblock));
    bool fresh = (g_sb.magic != MAGIC);
    if (fresh) {
        memset(&g_sb, 0, sizeof(g_sb));
        g_sb.magic = MAGIC; g_sb.version = 1; g_sb.total_blocks = total_blocks;
        g_sb.bitmap_start = 1;
        u32 bitmap_bytes = (total_blocks + 7) / 8;
        g_sb.bitmap_blocks = (bitmap_bytes + BLOCK_SIZE - 1) / BLOCK_SIZE;
        if (g_sb.bitmap_blocks == 0) g_sb.bitmap_blocks = 1;
        g_sb.inode_table_start = g_sb.bitmap_start + g_sb.bitmap_blocks;
        g_sb.inode_count = MAX_INODES;
        u32 inode_table_bytes = MAX_INODES * sizeof(Inode);
        g_sb.inode_table_blocks = (inode_table_bytes + BLOCK_SIZE - 1) / BLOCK_SIZE;
        g_sb.data_start = g_sb.inode_table_start + g_sb.inode_table_blocks;
    }
    g_bitmap = (u8*)heap::kmalloc(g_sb.bitmap_blocks * BLOCK_SIZE);
    g_inodes = (Inode*)heap::kmalloc(g_sb.inode_table_blocks * BLOCK_SIZE);
    if (!g_bitmap || !g_inodes) { serial::printf("[ojin] fs: OOM allocating bitmap/inode cache\n"); return false; }
    if (fresh) {
        memset(g_bitmap, 0, g_sb.bitmap_blocks * BLOCK_SIZE);
        for (u32 b = 0; b < g_sb.data_start; b++) bitmap_set(b);
        memset(g_inodes, 0, g_sb.inode_table_blocks * BLOCK_SIZE);
        g_inodes[ROOT_INODE].type = TYPE_DIR;
        memset(sb_buf, 0, BLOCK_SIZE);
        memcpy(sb_buf, &g_sb, sizeof(Superblock));
        write_block(0, sb_buf);
        flush_bitmap();
        flush_all_inodes();
        serial::printf("[ojin] fs: formatted fresh OjinFS - total_blocks=%d data_start=%d inodes=%d\n", g_sb.total_blocks, g_sb.data_start, g_sb.inode_count);
    } else {
        for (u32 b = 0; b < g_sb.bitmap_blocks; b++) read_block(g_sb.bitmap_start + b, g_bitmap + (u64)b * BLOCK_SIZE);
        for (u32 b = 0; b < g_sb.inode_table_blocks; b++) read_block(g_sb.inode_table_start + b, (u8*)g_inodes + (u64)b * BLOCK_SIZE);
        serial::printf("[ojin] fs: mounted existing OjinFS - total_blocks=%d\n", g_sb.total_blocks);
    }
    memset(g_open_files, 0, sizeof(g_open_files));
    return true;
}

bool mkdir(const char* path) {
    u32 parent; char name[MAX_NAME + 1];
    if (!resolve_parent(path, parent, name)) return false;
    if (g_inodes[parent].type != TYPE_DIR) return false;
    if (dir_find(parent, name) != NOT_FOUND) return false;
    u32 idx = alloc_inode();
    if (idx == NOT_FOUND) return false;
    g_inodes[idx].type = TYPE_DIR; g_inodes[idx].size = 0;
    memset(g_inodes[idx].direct, 0, sizeof(g_inodes[idx].direct));
    g_inodes[idx].indirect = 0;
    write_inode(idx);
    if (!dir_add_entry(parent, name, idx, TYPE_DIR)) { g_inodes[idx].type = TYPE_FREE; write_inode(idx); return false; }
    return true;
}
bool create_file(const char* path) {
    u32 parent; char name[MAX_NAME + 1];
    if (!resolve_parent(path, parent, name)) return false;
    if (g_inodes[parent].type != TYPE_DIR) return false;
    if (dir_find(parent, name) != NOT_FOUND) return false;
    u32 idx = alloc_inode();
    if (idx == NOT_FOUND) return false;
    g_inodes[idx].type = TYPE_FILE; g_inodes[idx].size = 0;
    memset(g_inodes[idx].direct, 0, sizeof(g_inodes[idx].direct));
    g_inodes[idx].indirect = 0;
    write_inode(idx);
    if (!dir_add_entry(parent, name, idx, TYPE_FILE)) { g_inodes[idx].type = TYPE_FREE; write_inode(idx); return false; }
    return true;
}
bool remove(const char* path) {
    u32 idx = resolve_path(path);
    if (idx == NOT_FOUND || idx == ROOT_INODE) return false;
    if (g_inodes[idx].type == TYPE_DIR && !dir_is_empty(idx)) return false;
    u32 parent; char name[MAX_NAME + 1];
    if (!resolve_parent(path, parent, name)) return false;
    if (!dir_remove_entry(parent, name)) return false;
    Inode& inode = g_inodes[idx];
    for (int i = 0; i < 12; i++) if (inode.direct[i]) { free_block(inode.direct[i]); inode.direct[i] = 0; }
    if (inode.indirect) {
        constexpr u32 PTRS_PER_BLOCK = BLOCK_SIZE / sizeof(u32);
        static u32 ptrs[PTRS_PER_BLOCK];
        read_block(inode.indirect, ptrs);
        for (u32 i = 0; i < PTRS_PER_BLOCK; i++) if (ptrs[i]) free_block(ptrs[i]);
        free_block(inode.indirect); inode.indirect = 0;
    }
    inode.type = TYPE_FREE; inode.size = 0;
    write_inode(idx);
    return true;
}
bool exists(const char* path) { return resolve_path(path) != NOT_FOUND; }
bool stat(const char* path, u32& type_out, u32& size_out) {
    u32 idx = resolve_path(path);
    if (idx == NOT_FOUND) return false;
    type_out = g_inodes[idx].type; size_out = g_inodes[idx].size;
    return true;
}
bool readdir(const char* path, u32 index, DirEntry& out) {
    u32 idx = resolve_path(path);
    if (idx == NOT_FOUND || g_inodes[idx].type != TYPE_DIR) return false;
    Inode& dir = g_inodes[idx];
    u32 num_blocks = (dir.size + BLOCK_SIZE - 1) / BLOCK_SIZE;
    static DiskDirEntry entries[ENTRIES_PER_BLOCK];
    u32 seen = 0;
    for (u32 b = 0; b < num_blocks; b++) {
        u32 blk = block_for_index(dir, b, false);
        if (!blk) continue;
        read_block(blk, entries);
        for (u32 i = 0; i < ENTRIES_PER_BLOCK; i++) {
            if (entries[i].inode == 0) continue;
            if (seen == index) {
                strncpy(out.name, entries[i].name, MAX_NAME); out.name[MAX_NAME] = 0;
                out.type = entries[i].type;
                return true;
            }
            seen++;
        }
    }
    return false;
}
int open(const char* path, bool create_if_missing) {
    u32 idx = resolve_path(path);
    if (idx == NOT_FOUND) {
        if (!create_if_missing || !create_file(path)) return -1;
        idx = resolve_path(path);
        if (idx == NOT_FOUND) return -1;
    }
    if (g_inodes[idx].type != TYPE_FILE) return -1;
    for (int i = 0; i < MAX_OPEN_FILES; i++) {
        if (!g_open_files[i].valid) {
            g_open_files[i].valid = true; g_open_files[i].inode_idx = idx; g_open_files[i].offset = 0;
            return i;
        }
    }
    return -1;
}
u32 read(int handle, void* buf, u32 len) {
    if (handle < 0 || handle >= MAX_OPEN_FILES || !g_open_files[handle].valid) return 0;
    OpenFile& f = g_open_files[handle];
    Inode& inode = g_inodes[f.inode_idx];
    if (f.offset >= inode.size) return 0;
    u32 remaining = inode.size - f.offset;
    u32 to_read = (len < remaining) ? len : remaining;
    u32 done = 0; u8* out = (u8*)buf;
    static u8 blockbuf[BLOCK_SIZE];
    while (done < to_read) {
        u32 fbi = f.offset / BLOCK_SIZE, off = f.offset % BLOCK_SIZE;
        u32 chunk = BLOCK_SIZE - off;
        if (chunk > to_read - done) chunk = to_read - done;
        u32 blk = block_for_index(inode, fbi, false);
        if (blk) { read_block(blk, blockbuf); memcpy(out, blockbuf + off, chunk); }
        else memset(out, 0, chunk);
        out += chunk; f.offset += chunk; done += chunk;
    }
    return done;
}
u32 write(int handle, const void* buf, u32 len) {
    if (handle < 0 || handle >= MAX_OPEN_FILES || !g_open_files[handle].valid) return 0;
    OpenFile& f = g_open_files[handle];
    Inode& inode = g_inodes[f.inode_idx];
    const u8* in = (const u8*)buf;
    u32 done = 0;
    static u8 blockbuf[BLOCK_SIZE];
    while (done < len) {
        u32 fbi = f.offset / BLOCK_SIZE, off = f.offset % BLOCK_SIZE;
        u32 blk = block_for_index(inode, fbi, true);
        if (!blk) break;
        u32 chunk = BLOCK_SIZE - off;
        if (chunk > len - done) chunk = len - done;
        if (off != 0 || chunk != BLOCK_SIZE) read_block(blk, blockbuf);
        memcpy(blockbuf + off, in, chunk);
        write_block(blk, blockbuf);
        in += chunk; f.offset += chunk; done += chunk;
        if (f.offset > inode.size) inode.size = f.offset;
    }
    write_inode(f.inode_idx);
    return done;
}
void close(int handle) { if (handle >= 0 && handle < MAX_OPEN_FILES) g_open_files[handle].valid = false; }
void seek(int handle, u32 offset) { if (handle >= 0 && handle < MAX_OPEN_FILES && g_open_files[handle].valid) g_open_files[handle].offset = offset; }
u32 total_blocks() { return g_sb.total_blocks; }
u32 free_blocks() { u32 n = 0; for (u32 b = 0; b < g_sb.total_blocks; b++) if (!bitmap_test(b)) n++; return n; }

}
