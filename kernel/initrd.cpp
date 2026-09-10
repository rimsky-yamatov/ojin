#include "ojin/initrd.h"
#include "ojin/fs.h"
#include "ojin/serial.h"
#include "liteclib.h"

namespace initrd {
void extract_to_fs(const u8* blob, u32 blob_size) {
    if (!fs::exists("/bin")) fs::mkdir("/bin");
    const u8* p = blob; const u8* end = blob + blob_size;
    int count = 0;
    while (p < end) {
        u8 name_len = *p++;
        if (name_len == 0) break;
        if (p + name_len + 4 > end) { serial::printf("[ojin] initrd: truncated entry\n"); break; }
        char name[32];
        u32 n = name_len < sizeof(name) - 1 ? name_len : sizeof(name) - 1;
        memcpy(name, p, n); name[n] = 0;
        p += name_len;
        u32 size = p[0] | (p[1] << 8) | (p[2] << 16) | ((u32)p[3] << 24);
        p += 4;
        if (p + size > end) { serial::printf("[ojin] initrd: size oob for %s\n", name); break; }
        char path[64];
        ksnprintf(path, sizeof(path), "/bin/%s", name);
        if (!fs::exists(path)) {
            fs::create_file(path);
            int fd = fs::open(path, false);
            if (fd >= 0) { fs::write(fd, p, size); fs::close(fd); serial::printf("[ojin] initrd: installed %s (%d bytes)\n", path, size); }
        }
        p += size; count++;
    }
    serial::printf("[ojin] initrd: %d entries processed\n", count);
}
}
