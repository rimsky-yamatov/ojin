#include "ojin/elf.h"
#include "ojin/paging.h"
#include "ojin/pmm.h"
#include "ojin/serial.h"
#include "liteclib.h"

namespace {
struct __attribute__((packed)) Elf32_Ehdr {
    u8 e_ident[16]; u16 e_type, e_machine; u32 e_version, e_entry, e_phoff, e_shoff, e_flags;
    u16 e_ehsize, e_phentsize, e_phnum, e_shentsize, e_shnum, e_shstrndx;
};
struct __attribute__((packed)) Elf32_Phdr { u32 p_type, p_offset, p_vaddr, p_paddr, p_filesz, p_memsz, p_flags, p_align; };
constexpr u32 PT_LOAD = 1;
constexpr u32 PF_W = 2;
constexpr u32 MIN_USER_VADDR = 0x00400000;
}

namespace elf {
LoadedElf load(const void* data, u32 size) {
    LoadedElf result{};
