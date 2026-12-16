#include "ojin/types.h"
#include "ojin/serial.h"
#include "ojin/gdt.h"
#include "ojin/idt.h"
#include "ojin/pic.h"
#include "ojin/pit.h"
#include "ojin/multiboot.h"
#include "ojin/pmm.h"
#include "ojin/paging.h"
#include "ojin/heap.h"
#include "ojin/keyboard.h"
#include "ojin/mouse.h"
#include "ojin/ata.h"
#include "ojin/fs.h"
#include "ojin/process.h"
#include "ojin/initrd.h"
#include "ojin/net.h"
#include "ojin/smp.h"
#include "ojin/uhci.h"
#include "framebuffer.h"
#include "splash.h"
#include "wm.h"
#include "liteclib.h"

extern "C" u8 _binary_initrd_bin_start[];
extern "C" u8 _binary_initrd_bin_end[];

namespace {
bool test_pmm() {
    u32 f1 = pmm::alloc_frame(), f2 = pmm::alloc_frame();
    if (!f1 || !f2 || f1 == f2) return false;
    *(volatile u32*)f1 = 0x11111111; *(volatile u32*)f2 = 0x22222222;
    bool ok = (*(volatile u32*)f1 == 0x11111111) && (*(volatile u32*)f2 == 0x22222222);
    pmm::free_frame(f1); pmm::free_frame(f2);
    return ok;
}
bool test_heap() {
    constexpr int N = 12;
    struct { u8* p; u32 size; u8 pattern; } blocks[N];
    for (int i = 0; i < N; i++) {
        u32 size = 16 + (u32)(i * 137) % 4000;
        u8* p = (u8*)heap::kmalloc(size);
        if (!p) return false;
        u8 pattern = (u8)(0xA0 + i);
        memset(p, pattern, size);
        blocks[i] = { p, size, pattern };
    }
    bool ok = true;
    for (int i = 0; i < N; i++) for (u32 j = 0; j < blocks[i].size; j++) if (blocks[i].p[j] != blocks[i].pattern) ok = false;
    for (int i = 0; i < N; i++) heap::kfree(blocks[i].p);
    return ok;
}
bool test_ata() {
    if (!ata::init()) return false;
    static u8 wbuf[2048], rbuf[2048];
    for (int i = 0; i < 2048; i++) wbuf[i] = (u8)(i * 31 + 7);
    if (!ata::write_sectors(100, 4, wbuf)) return false;
    if (!ata::read_sectors(100, 4, rbuf)) return false;
    return memcmp(wbuf, rbuf, sizeof(wbuf)) == 0;
}
void spawn_from_fs(const char* path, const char* name) {
    u32 type, size;
    if (!fs::stat(path, type, size) || type != fs::TYPE_FILE) { serial::printf("[ojin] kmain: %s not found\n", path); return; }
    void* buf = heap::kmalloc(size ? size : 1);
    if (!buf) return;
    int fd = fs::open(path, false);
    if (fd >= 0) { fs::read(fd, buf, size); fs::close(fd); process::spawn(buf, size, name); }
    heap::kfree(buf);
}
void on_tick() { wm::tick(); net::poll(); }
}

extern "C" void kmain(u32 mb_magic, u32 mb_info_addr) {
    serial::init();
    serial::printf("[ojin] kmain reached. magic=%x info=%x\n", mb_magic, mb_info_addr);

    gdt::init(); idt::init(); pic::init(); pit::init(100);
    asm volatile("sti");

    const MultibootData& mb = multiboot::parse(mb_info_addr);
    pmm::init(mb);
    paging::init(mb);
    heap::init();

    if (mb.fb.valid) { fb::init(mb.fb); splash::show(); }

    smp::init();

    keyboard::init();
    mouse::init((i32)fb::width(), (i32)fb::height());
    wm::init();
    pit::set_tick_callback(on_tick);
    serial::printf("[ojin] keyboard/mouse/wm ok\n");

    net::init();
    uhci::init();

    serial::printf("[test] pmm: %s\n", test_pmm() ? "PASS" : "FAIL");
    serial::printf("[test] heap: %s\n", test_heap() ? "PASS" : "FAIL");
    serial::printf("[test] ata: %s\n", test_ata() ? "PASS" : "FAIL");

    fs::init();

    if (!fs::exists("/home")) fs::mkdir("/home");
    if (!fs::exists("/home/ojin")) fs::mkdir("/home/ojin");
    if (!fs::exists("/home/ojin/Desktop")) fs::mkdir("/home/ojin/Desktop");
    if (!fs::exists("/home/ojin/Documents")) fs::mkdir("/home/ojin/Documents");
    if (!fs::exists("/home/ojin/Pictures")) fs::mkdir("/home/ojin/Pictures");
    if (!fs::exists("/home/ojin/Downloads")) fs::mkdir("/home/ojin/Downloads");
    if (!fs::exists("/etc")) fs::mkdir("/etc");
    if (!fs::exists("/home/ojin/.bashrc")) {
        static const char rc[] = "echo Welcome to Ojin.\necho Type help to see available commands.\n";
        fs::create_file("/home/ojin/.bashrc");
        int fd = fs::open("/home/ojin/.bashrc", false);
        if (fd >= 0) { fs::write(fd, rc, sizeof(rc) - 1); fs::close(fd); }
    }
    if (!fs::exists("/home/ojin/Documents/hello.c")) {
        static const char sample_c[] =
            "int fib(int n) {\n"
            "    if (n < 2) return n;\n"
            "    return fib(n - 1) + fib(n - 2);\n"
            "}\n"
            "int main() {\n"
            "    print(\"Hello from a program compiled by Ojin's own cc!\\n\");\n"
            "    int ok = 1;\n"
            "    if (fib(10) != 55) ok = 0;\n"
            "    if (fib(1) != 1) ok = 0;\n"
            "    if (fib(0) != 0) ok = 0;\n"
            "    int i = 0;\n"
            "    while (i < 5) { print(\"looping...\\n\"); i = i + 1; }\n"
            "    if (ok) print(\"fib(10) == 55: PASS\\n\");\n"
            "    else print(\"fib(10) != 55: FAIL\\n\");\n"
            "    exit(0);\n"
            "}\n";
        fs::create_file("/home/ojin/Documents/hello.c");
        int fd = fs::open("/home/ojin/Documents/hello.c", false);
        if (fd >= 0) { fs::write(fd, sample_c, sizeof(sample_c) - 1); fs::close(fd); }
    }
    if (!fs::exists("/home/ojin/pptest.c")) {
        static const char pp_test[] =
            "#include <stdio.h>\n"
            "#define GREETING \"macro expansion works\"\n"
            "#define SQUARE(x) ((x) * (x))\n"
            "#define DEBUG_MODE\n"
            "int main() {\n"
            "    printf(\"stdio.h printf: %s\\n\", GREETING);\n"
            "    printf(\"printf with numbers: %d + %d = %d\\n\", 2, 3, 2 + 3);\n"
            "    printf(\"SQUARE(7) = %d\\n\", SQUARE(7));\n"
            "#ifdef DEBUG_MODE\n"
            "    printf(\"conditional compilation: DEBUG_MODE is active\\n\");\n"
            "#else\n"
            "    printf(\"this should not print\\n\");\n"
            "#endif\n"
            "#ifndef NOT_DEFINED\n"
            "    printf(\"ifndef branch correctly taken\\n\");\n"
            "#endif\n"
            "    putchar('O'); putchar('K'); putchar('\\n');\n"
            "    exit(0);\n"
            "}\n";
        fs::create_file("/home/ojin/pptest.c");
        int fd = fs::open("/home/ojin/pptest.c", false);
        if (fd >= 0) { fs::write(fd, pp_test, sizeof(pp_test) - 1); fs::close(fd); }
    }
    if (!fs::exists("/home/ojin/libtest.c")) {
        static const char lib_test[] =
            "#include <stdlib.h>\n"
            "#include <string.h>\n"
            "#include <stdio.h>\n"
            "int main() {\n"
            "    char buf[64];\n"
            "    strcpy(buf, \"Hello\");\n"
            "    strcat(buf, \", \");\n"
            "    strcat(buf, \"Ojin!\");\n"
            "    printf(\"strcpy/strcat: %s (len=%d)\\n\", buf, strlen(buf));\n"
            "    if (strcmp(buf, \"Hello, Ojin!\") == 0) printf(\"strcmp: PASS\\n\");\n"
            "    else printf(\"strcmp: FAIL\\n\");\n"
            "    int n = atoi(\"12345\");\n"
            "    printf(\"atoi(\\\"12345\\\") = %d\\n\", n);\n"
            "    printf(\"abs(-42) = %d\\n\", abs(-42));\n"
            "    int* nums = malloc(5 * 4);\n"
            "    int i = 0;\n"
            "    while (i < 5) { nums[i] = i * i; i = i + 1; }\n"
            "    i = 0;\n"
            "    while (i < 5) { printf(\"nums[%d] = %d\\n\", i, nums[i]); i = i + 1; }\n"
            "    char* copy = malloc(20);\n"
            "    memcpy(copy, buf, 13);\n"
            "    printf(\"memcpy copy: %s\\n\", copy);\n"
            "    exit(0);\n"
            "}\n";
        fs::create_file("/home/ojin/libtest.c");
        int fd = fs::open("/home/ojin/libtest.c", false);
        if (fd >= 0) { fs::write(fd, lib_test, sizeof(lib_test) - 1); fs::close(fd); }
    }

    u32 initrd_size = (u32)(_binary_initrd_bin_end - _binary_initrd_bin_start);
    initrd::extract_to_fs(_binary_initrd_bin_start, initrd_size);

    process::init();
    spawn_from_fs("/bin/terminal.elf", "terminal");
    spawn_from_fs("/bin/filemanager.elf", "filemanager");

    serial::printf("[ojin] STARTING\n");
    process::start();
}
