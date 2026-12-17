/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "husk-tl-bionic-io.c"
#include <assert.h>

static int guest_errno;
int *tl_guest_errno_ptr(void) { return &guest_errno; }
void tl_set_guest_errno(int e) { guest_errno = e; }
int tl_errno_to_guest(int e) { return e; }

static tl_zip linker_zip;
const char *tl_ld_main_apk(void) { return NULL; }
bool tl_bionic_is_system_lib(const char *name) { (void)name; return false; }
const char *husk_aosp_package(void) { return "org.example.game"; }
void tl_log_line(const char *fmt, ...) { (void)fmt; }
const tl_zip *tl_ld_apk_for_path(const char *p) { return !strcmp(p, "/linked.apk") ? &linker_zip : NULL; }
const char *tl_ld_lib_apk(const char *name, const char **dir)
{
    if (strcmp(name, "libgame.so")) return NULL;
    *dir = "lib/arm64-v8a/";
    return "/linked.apk";
}

static void check_stdio_library(void)
{
    const tl_zip_entry *e = tl_zip_find(&linker_zip, "lib/arm64-v8a/libgame.so");
    if (!e) return;
    char root[] = "/tmp/husk-stdio.XXXXXX", buf[1024], stub[1024];
    assert(mkdtemp(root));
    tl_set_data_dir(root);
    tl_prepare_native_lib_dir("arm64");
    snprintf(stub, sizeof(stub), "%s/libgame.so", tl_native_lib_dir());
    const char *name = "/data/data/org.example.game/lib/arm64/libgame.so";
    int fd = open(stub, O_WRONLY | O_CREAT | O_EXCL, 0600);
    assert(fd >= 0 && close(fd) == 0);
    assert(!strcmp(tl_stdio_path(name, "wb", buf, sizeof(buf)), stub));
    const char *path = tl_stdio_path(name, "rb", buf, sizeof(buf));
    assert(path && strcmp(path, stub));
    FILE *f = fopen(path, "rb");
    char magic[4];
    assert(f && fread(magic, 1, 4, f) == 4 && !memcmp(magic, "\177ELF", 4));
    assert(!fseek(f, 0, SEEK_END) && (uint64_t)ftell(f) == e->usize);
    assert(!fclose(f));
    assert(!unlink(path) && !unlink(stub) && !rmdir(tl_native_lib_dir()));
    snprintf(buf, sizeof(buf), "%s/lib", root);
    assert(!rmdir(buf));
    snprintf(buf, sizeof(buf), "%s/.jar-cache", root);
    assert(!rmdir(buf) && !rmdir(root));
    tl_set_data_dir(NULL);
}

static void check_jar(const char *path)
{
    assert(tl_zip_open(&linker_zip, path, NULL, 0));
    tl_zip_unmap(&linker_zip);
    assert(linker_zip.count);
    check_stdio_library();
    const tl_zip_entry *e = &linker_zip.entries[0];
    uint64_t offset;
    assert(tl_zip_data_offset(&linker_zip, e, &offset));
    char url[2048];
    jar_entry j;
    snprintf(url, sizeof(url), "jar:file:///linked.apk!/%s", e->name);
    assert(jar_lookup(url, &j) && j.found && j.off == offset && j.size == e->usize);
    assert(!g_jar_apk[0] && !linker_zip.map);
    snprintf(url, sizeof(url), "jar:file:%s!/%s", path, e->name);
    assert(jar_lookup(url, &j) && j.found && j.off == offset && j.size == e->usize);
    assert(!g_jar_zip.map && g_jar_zip.fd >= 0);
    assert(jar_index_locked("/linked.apk") == &linker_zip);
    tl_zip_close(&g_jar_zip);
    g_jar_apk[0] = 0;
    tl_zip_close(&linker_zip);
}

static void check_relocated_paths(void)
{
    const char *old = "/var/mobile/Containers/Data/Application/11111111-1111-1111-1111-111111111111";
    const char *data = "/private/var/mobile/Containers/Data/Application/22222222-2222-2222-2222-222222222222/Documents/TranslationLayer/game/java-data";
    char buf[512], path[512], expected[512];
    snprintf(path, sizeof(path), "%s/Documents/TranslationLayer/game/java-data/icons/icon.png", old);
    snprintf(expected, sizeof(expected), "%s/icons/icon.png", data);
    assert(relocated_path(path, data, buf, sizeof(buf)) && !strcmp(buf, expected));
    assert(!relocated_path(path, data, buf, 8));
    assert(!relocated_path(expected, data, buf, sizeof(buf)));
    const char *other[] = {"other/java-data/test", "game/java-data2/test", "game/java-data/../test", "game/java-data/sub/.."};
    for (int i = 0; i < 4; i++) {
        snprintf(path, sizeof(path), "%s/Documents/TranslationLayer/%s", old, other[i]);
        assert(!relocated_path(path, data, buf, sizeof(buf)));
    }
}

static void check_lib_alias(void)
{
    char root[] = "/tmp/husk-libs.XXXXXX", buf[1024], expected[1024];
    assert(mkdtemp(root));
    const char *abis[] = {"arm64", "arm", NULL};
    for (int i = 0; i < 3; i++) {
        tl_set_data_dir(root);
        assert(!g_data_alias[0]);
        tl_prepare_native_lib_dir(abis[i]);
        snprintf(expected, sizeof(expected), "/data/data/org.example.game/lib%s%s", abis[i] ? "/" : "", abis[i] ?: "");
        assert(!strcmp(g_data_alias, "/data/data/org.example.game"));
        strcat(expected, "/libgame.so");
        assert(tl_path_resolve(expected, buf, sizeof(buf)) == buf);
        assert(!strcmp(lib_leaf(buf, root), "libgame.so"));
        assert(!rmdir(tl_native_lib_dir()));
    }
    assert(!rmdir(root));
    tl_set_data_dir(NULL);
}

int main(int argc, char **argv)
{
    check_lib_alias();
    check_relocated_paths();
    assert(!strcmp(lib_leaf("/app/lib/arm64/liba.so", "/app"), "liba.so"));
    assert(!strcmp(lib_leaf("/app/lib/arm/libb.so", "/app"), "libb.so"));
    assert(!strcmp(lib_leaf("/app/lib/libc.so", "/app"), "libc.so"));
    assert(!lib_leaf("/app/lib/arm64/subdir/liba.so", "/app"));
    assert(!lib_leaf("/app/lib/../liba.so", "/app"));
    assert(!lib_leaf("/app2/lib/liba.so", "/app"));
    for (int i = 1; i < argc; ++i) check_jar(argv[i]);
    char *names[] = { "one", "two" };
    uint8_t types[] = { DT_DIR, DT_REG };
    guest_dir dir = { .lock = PTHREAD_MUTEX_INITIALIZER, .names = names, .types = types, .n = 2 };
    guest_dirent a, b, *result;
    guest_errno = 5;
    assert(!b_readdir_r(&dir, &a, &result) && result == &a);
    assert(!b_readdir_r(&dir, &b, &result) && result == &b);
    assert(!strcmp(a.d_name, "one") && a.d_type == DT_DIR);
    assert(!strcmp(b.d_name, "two") && b.d_type == DT_REG);
    assert(!b_readdir_r(&dir, &b, &result) && !result && guest_errno == 5);
    dir.dir = opendir(".");
    assert(dir.dir);
    int n = 0;
    do {
        assert(!b_readdir_r(&dir, &a, &result));
        if (result) assert(result == &a && ++n < 100000);
    } while (result);
    assert(n > 0 && guest_errno == 5);
    closedir(dir.dir);
    pthread_mutex_destroy(&dir.lock);
}
