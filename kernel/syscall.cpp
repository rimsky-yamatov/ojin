#include "ojin/idt.h"
#include "ojin/serial.h"
#include "ojin/process.h"
#include "ojin/pit.h"
#include "ojin/fs.h"
#include "ojin/heap.h"
#include "ojin/net.h"
#include "wm.h"
#include "syscall_defs.h"
#include "liteclib.h"

namespace {
    constexpr u32 USER_MIN = 0x00400000, USER_MAX = 0x48000000;
    bool valid_user_range(u32 addr, u32 len) {
        if (addr < USER_MIN || addr >= USER_MAX) return false;
        if (len > USER_MAX) return false;
        if (addr + len > USER_MAX) return false;
        return true;
    }
    bool valid_user_str(const char* s, u32 max_len) {
        u32 addr = (u32)s;
        if (addr < USER_MIN || addr >= USER_MAX) return false;
        for (u32 i = 0; i < max_len; i++) { if (addr + i >= USER_MAX) return false; if (s[i] == 0) return true; }
        return false;
    }
    void* load_whole_file(const char* path, u32& out_size) {
        u32 type, size;
        if (!fs::stat(path, type, size) || type != fs::TYPE_FILE) return nullptr;
        void* buf = heap::kmalloc(size ? size : 1);
        if (!buf) return nullptr;
        int fd = fs::open(path, false);
        if (fd < 0) { heap::kfree(buf); return nullptr; }
        u32 got = fs::read(fd, buf, size);
        fs::close(fd);
        if (got != size) { heap::kfree(buf); return nullptr; }
        out_size = size;
        return buf;
    }
}

extern "C" u32 syscall_dispatch(Registers* regs) {
    u32 esp = (u32)regs;
    u32 op = regs->eax;
    u32 a1 = regs->ebx, a2 = regs->ecx, a3 = regs->edx, a4 = regs->esi;
    regs->eax = (u32)-1;

    switch (op) {
        case SYS_EXIT:
            if (Process* p = process::current()) wm::close_all_owned_by(p->pid);
            return process::exit_current(esp);
        case SYS_DEBUG_PRINT:
            if (valid_user_str((const char*)a1, 4096)) serial::puts((const char*)a1);
            regs->eax = 0; return esp;
        case SYS_YIELD: return process::yield(esp);
        case SYS_GET_TICKS: regs->eax = (u32)pit::ticks(); return esp;

        case SYS_WIN_CREATE: {
            if (!valid_user_str((const char*)a4, 64)) return esp;
            struct Args { i32 x, y, w, h; };
            if (!valid_user_range(a1, sizeof(Args))) return esp;
            Args* args = (Args*)a1;
            u32 pid = process::current() ? process::current()->pid : 0;
            regs->eax = (u32)wm::create_window(pid, args->x, args->y, args->w, args->h, (const char*)a4);
            return esp;
        }
        case SYS_WIN_CLOSE: wm::close_window((i32)a1); regs->eax = 0; return esp;
        case SYS_WIN_CLEAR: wm::win_clear((i32)a1, a2); regs->eax = 0; return esp;
        case SYS_WIN_DRAW_RECT: {
            struct Args { i32 x, y, w, h; u32 color; };
            if (!valid_user_range(a2, sizeof(Args))) return esp;
            Args* args = (Args*)a2;
            wm::win_draw_rect((i32)a1, args->x, args->y, args->w, args->h, args->color);
            regs->eax = 0; return esp;
        }
        case SYS_WIN_DRAW_TEXT: {
            struct Args { i32 x, y; u32 color; };
            if (!valid_user_range(a2, sizeof(Args)) || !valid_user_str((const char*)a3, 1024)) return esp;
            Args* args = (Args*)a2;
            wm::win_draw_text((i32)a1, args->x, args->y, (const char*)a3, args->color);
            regs->eax = 0; return esp;
        }
        case SYS_WIN_DRAW_LINE: {
            struct Args { i32 x0, y0, x1, y1; u32 color; };
            if (!valid_user_range(a2, sizeof(Args))) return esp;
            Args* args = (Args*)a2;
            wm::win_draw_line((i32)a1, args->x0, args->y0, args->x1, args->y1, args->color);
            regs->eax = 0; return esp;
        }
        case SYS_WIN_PRESENT: wm::win_present((i32)a1); regs->eax = 0; return esp;
        case SYS_WIN_POLL_EVENT: {
            if (!valid_user_range(a2, sizeof(SysEvent))) return esp;
            SysEvent* out = (SysEvent*)a2;
            SysEvent ev{};
            bool got = wm::poll_event((i32)a1, ev);
            if (got) *out = ev;
            regs->eax = got ? 1u : 0u; return esp;
        }

        case SYS_FS_OPEN:
            if (!valid_user_str((const char*)a1, fs::MAX_PATH)) return esp;
            regs->eax = (u32)fs::open((const char*)a1, a2 != 0); return esp;
        case SYS_FS_READ:
            if (!valid_user_range(a2, a3)) return esp;
            regs->eax = fs::read((int)a1, (void*)a2, a3); return esp;
        case SYS_FS_WRITE:
            if (!valid_user_range(a2, a3)) return esp;
            regs->eax = fs::write((int)a1, (const void*)a2, a3); return esp;
        case SYS_FS_CLOSE: fs::close((int)a1); regs->eax = 0; return esp;
        case SYS_FS_SEEK: fs::seek((int)a1, a2); regs->eax = 0; return esp;
        case SYS_FS_READDIR: {
            if (!valid_user_str((const char*)a1, fs::MAX_PATH) || !valid_user_range(a3, sizeof(SysDirEntry))) return esp;
            fs::DirEntry de;
            bool got = fs::readdir((const char*)a1, a2, de);
            if (got) { SysDirEntry* out = (SysDirEntry*)a3; memcpy(out->name, de.name, sizeof(out->name)); out->type = de.type; }
            regs->eax = got ? 1u : 0u; return esp;
        }
        case SYS_FS_MKDIR:
            if (!valid_user_str((const char*)a1, fs::MAX_PATH)) return esp;
            regs->eax = fs::mkdir((const char*)a1) ? 1u : 0u; return esp;
        case SYS_FS_REMOVE:
            if (!valid_user_str((const char*)a1, fs::MAX_PATH)) return esp;
            regs->eax = fs::remove((const char*)a1) ? 1u : 0u; return esp;
        case SYS_FS_STAT: {
            if (!valid_user_str((const char*)a1, fs::MAX_PATH) || !valid_user_range(a2, 8)) return esp;
            u32 type, size;
            bool got = fs::stat((const char*)a1, type, size);
            if (got) { ((u32*)a2)[0] = type; ((u32*)a2)[1] = size; }
            regs->eax = got ? 1u : 0u; return esp;
        }
        case SYS_FS_EXISTS:
            if (!valid_user_str((const char*)a1, fs::MAX_PATH)) return esp;
            regs->eax = fs::exists((const char*)a1) ? 1u : 0u; return esp;

        case SYS_EXEC: {
            if (!valid_user_str((const char*)a1, fs::MAX_PATH)) return esp;
            const char* arg = nullptr;
            if (a2 != 0) { if (!valid_user_str((const char*)a2, 4096)) return esp; arg = (const char*)a2; }
            u32 size = 0;
            void* data = load_whole_file((const char*)a1, size);
            if (!data) return esp;
            i32 pid = process::spawn(data, size, (const char*)a1, arg);
            heap::kfree(data);
            regs->eax = (u32)pid; return esp;
        }
        case SYS_NET_PING: {
            if (!valid_user_str((const char*)a1, 16)) return esp;
            u32 ip = net::parse_ipv4((const char*)a1);
            regs->eax = net::ping(ip, 300) ? 1u : 0u; return esp;
        }
        case SYS_NET_MYIP: {
            if (!valid_user_range(a1, 16)) return esp;
            net::format_ipv4(net::my_ip(), (char*)a1);
            regs->eax = 1; return esp;
        }
        case SYS_NET_HTTP_GET: {
            if (!valid_user_str((const char*)a1, 16) || !valid_user_str((const char*)a3, fs::MAX_PATH)) return esp;
            struct Args { u32 buf; u32 buf_size; };
            if (!valid_user_range(a4, sizeof(Args))) return esp;
            Args* args = (Args*)a4;
            if (!valid_user_range(args->buf, args->buf_size)) return esp;
            u32 ip = net::parse_ipv4((const char*)a1);
            i32 n = net::http_get(ip, (u16)a2, (const char*)a3, (char*)args->buf, args->buf_size);
            regs->eax = (u32)n; return esp;
        }
        default:
            serial::printf("[ojin] syscall: unknown eax=%d\n", op);
            return esp;
    }
}
