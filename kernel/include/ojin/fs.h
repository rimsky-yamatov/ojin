#pragma once
#include "ojin/types.h"

namespace fs {
constexpr u32 BLOCK_SIZE = 4096;
constexpr int MAX_NAME = 27;
constexpr int MAX_PATH = 256;
constexpr u32 MAX_INODES = 1024;
constexpr u32 ROOT_INODE = 0;
enum : u32 { TYPE_FREE = 0, TYPE_FILE = 1, TYPE_DIR = 2 };

struct DirEntry { char name[MAX_NAME + 1]; u32 type; };

bool init();
bool mkdir(const char* path);
bool create_file(const char* path);
bool remove(const char* path);
bool exists(const char* path);
bool stat(const char* path, u32& type_out, u32& size_out);
bool readdir(const char* path, u32 index, DirEntry& out);
int  open(const char* path, bool create_if_missing);
u32  read(int handle, void* buf, u32 len);
u32  write(int handle, const void* buf, u32 len);
void close(int handle);
void seek(int handle, u32 offset);
u32 total_blocks();
u32 free_blocks();
}
