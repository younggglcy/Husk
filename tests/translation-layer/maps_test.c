/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "husk-tl-ld.c"
#include <assert.h>

void tl_log_line(const char *fmt, ...) { (void)fmt; }
long tl_linux_syscall(long a0, long a1, long a2, long a3, long a4, long a5, long nr) { abort(); }

int main(void)
{
    static tl_lib app = { .name = "libgame.so", .soname = "libinternal.so", .state = 2, .npages = 1, .from_apk = true };
    static tl_lib runtime = { .name = "libicu.so", .state = 2, .npages = 1, .system = true };
    static tl_lib pending = { .name = "libpending.so", .state = 1, .from_apk = true };
    static tl_lib plugin = { .state = 2, .npages = 1 };
    snprintf(plugin.name, sizeof(plugin.name), "/private/var/mobile/%0150d/modules/libexample.so", 1);
    publish_lib(&app);
    publish_lib(&runtime);
    publish_lib(&pending);
    publish_lib(&plugin);
    assert(find_loaded("libexample.so") == &plugin);
    char buf[512];
    const char *alias = "/data/data/org.example.game";
    size_t len = tl_ld_maps(buf, sizeof(buf), "/var/mobile/lib/arm64", "/var/mobile", alias);
    assert(len == strlen(buf));
    assert(strstr(buf, " /data/data/org.example.game/lib/arm64/libgame.so\n"));
    assert(strstr(buf, " /var/mobile/lib/arm64/libicu.so\n"));
    assert(strstr(buf, " /data/data/org.example.game/000000"));
    assert(strstr(buf, "/modules/libexample.so\n"));
    assert(!strstr(buf, "libpending.so"));
    assert(!tl_ld_maps(buf, 10, "/host/lib", "/host", alias) && !buf[0]);
    assert(tl_ld_maps(buf, sizeof(buf), "/host/lib", "/host", ""));
    assert(strstr(buf, " /host/lib/libinternal.so\n"));
}
