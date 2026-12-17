/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "husk-tl-bionic-io.c"
#include <assert.h>

static int guest_errno;
int *tl_guest_errno_ptr(void) { return &guest_errno; }
void tl_set_guest_errno(int e) { guest_errno = e; }
int tl_errno_to_guest(int e) { return e; }

static tl_zip linker_zip;
const tl_zip *tl_ld_apk_for_path(const char *p) { return !strcmp(p, "/linked.apk") ? &linker_zip : NULL; }
const char *tl_ld_lib_apk(const char *name, const char **dir) { (void)name; (void)dir; return NULL; }

static void check_jar(const char *path)
{
    assert(tl_zip_open(&linker_zip, path, NULL, 0));
    tl_zip_unmap(&linker_zip);
    assert(linker_zip.count);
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

int main(int argc, char **argv)
{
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
