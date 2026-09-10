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
    if (size < sizeof(Elf32_Ehdr)) return result;
    const u8* bytes = (const u8*)data;
    const Elf32_Ehdr* eh = (const Elf32_Ehdr*)data;
    if (bytes[0] != 0x7F || bytes[1] != 'E' || bytes[2] != 'L' || bytes[3] != 'F') { serial::printf("[ojin] elf: bad magic\n"); return result; }
    if (eh->e_ident[4] != 1 || eh->e_ident[5] != 1) { serial::printf("[ojin] elf: not 32-bit LE\n"); return result; }
    if (eh->e_type != 2 || eh->e_machine != 3) { serial::printf("[ojin] elf: not a static i386 exe\n"); return result; }
    if (eh->e_phoff + (u32)eh->e_phnum * eh->e_phentsize > size) { serial::printf("[ojin] elf: phdr oob\n"); return result; }

    u32 pgdir = paging::create_address_space();
    if (!pgdir) { serial::printf("[ojin] elf: no address space\n"); return result; }

    const Elf32_Phdr* phdrs = (const Elf32_Phdr*)(bytes + eh->e_phoff);
    for (u16 i = 0; i < eh->e_phnum; i++) {
        const Elf32_Phdr& ph = phdrs[i];
        if (ph.p_type != PT_LOAD) continue;
        if (ph.p_vaddr < MIN_USER_VADDR) { serial::printf("[ojin] elf: vaddr too low\n"); return result; }
        if ((u64)ph.p_offset + ph.p_filesz > size) { serial::printf("[ojin] elf: segment oob\n"); return result; }
        u32 seg_start = ph.p_vaddr & ~0xFFFu;
        u32 seg_end = (ph.p_vaddr + ph.p_memsz + 0xFFF) & ~0xFFFu;
        u32 flags = paging::PTE_USER;
        if (ph.p_flags & PF_W) flags |= paging::PTE_WRITABLE;
        for (u32 va = seg_start; va < seg_end; va += pmm::FRAME_SIZE) {
            u32 frame = pmm::alloc_frame();
            if (!frame) { serial::printf("[ojin] elf: OOM\n"); return result; }
            memset((void*)frame, 0, pmm::FRAME_SIZE);
            u32 page_end = va + pmm::FRAME_SIZE;
            u32 copy_start = (va > ph.p_vaddr) ? va : ph.p_vaddr;
            u32 file_data_end = ph.p_vaddr + ph.p_filesz;
            u32 copy_end = (page_end < file_data_end) ? page_end : file_data_end;
            if (copy_start < copy_end) {
                u32 file_off = ph.p_offset + (copy_start - ph.p_vaddr);
                u32 dst_off = copy_start - va;
                memcpy((u8*)frame + dst_off, bytes + file_off, copy_end - copy_start);
            }
            if (!paging::map_page(pgdir, va, frame, flags)) { serial::printf("[ojin] elf: map failed\n"); return result; }
        }
    }
    result.entry_point = eh->e_entry;
    result.page_dir_phys = pgdir;
    result.ok = true;
    return result;
}
}
