/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "husk-tl-bionic-io.c"
#include <assert.h>
#include <math.h>

static int module, game;
static const char *module_path = "/game/app_ghplugin/modules/com.gh.plugin.main/1.6.25/lib/libacc.so";
void tl_log_line(const char *fmt, ...) { (void)fmt; }
const char *husk_aosp_package(void) { return "com.shanghailvbing.hhw.azsy"; }
tl_lib *tl_ld_lib_of(const void *addr) { return addr == &module ? (void *)&module : NULL; }
const char *tl_ld_lib_name(const tl_lib *lib) { return lib == (void *)&module ? module_path : NULL; }
tl_lib *tl_ld_find_lib(const char *name) { return !strcmp(name, "libgame.so") ? (void *)&game : NULL; }
void *tl_ld_function(tl_lib *lib, const char *name, size_t *size)
{
    assert(lib == (void *)&game && strstr(name, "gettimeofdayCocos2d"));
    *size = 36;
    return (void *)100;
}

static void check_module_exit(void)
{
    const char *game = husk_aosp_package();
    const char *path = module_path;
    int ids[2];
    const tl_lib *plugin = (const void *)&ids[0], *other = (const void *)&ids[1];
    assert(finishes_plugin_worker(0, plugin, plugin, path, "/game", game));
    assert(!finishes_plugin_worker(1, plugin, plugin, path, "/game", game));
    assert(!finishes_plugin_worker(0, NULL, plugin, path, "/game", game));
    assert(!finishes_plugin_worker(0, other, plugin, path, "/game", game));
    assert(!finishes_plugin_worker(0, plugin, plugin, path, "/game", "another.game"));
    assert(!finishes_plugin_worker(0, plugin, plugin, path, "/other", game));
    assert(!finishes_plugin_worker(0, plugin, plugin, "/game/lib/libacc.so", "/game", game));
}

static void check_scene_time(void)
{
    scene_clock c = { .start = 100, .size = 36, .rate = 1 };
    int64_t now = 1700000000000000LL;
    assert(scene_time(&c, 120, now) == now);
    assert(scene_time(&c, 120, now + 10000) == now + 10000);
    c.rate = 7.6786f;
    assert(scene_time(&c, 120, now + 20000) == now + 86786);
    assert(scene_time(&c, 99, now + 23000) == now + 23000);
    assert(scene_time(&c, 136, now + 25000) == now + 25000);
    assert(scene_time(&c, 120, now + 30000) == now + 163572);
    c.rate = 1;
    assert(scene_time(&c, 120, now + 40000) == now + 173572);
    c.rate = 12;
    assert(scene_time(&c, 120, now + 70000) == now + 373571);
    assert(scene_time(&c, 120, now + 1070000) == now + 1373571);
    assert(scene_time(&c, 120, now + 1080000) == now + 1493571);
}

static void *other_thread(void *arg)
{
    assert(!t_scene.size);
    return arg;
}

static void check_binding(void)
{
    strcpy(g_data_dir, "/game");
    tl_set_scene_rate(&game, 5);
    tl_set_scene_rate(&module, NAN);
    tl_set_scene_rate(&module, INFINITY);
    tl_set_scene_rate(&module, 0);
    tl_set_scene_rate(&module, -1);
    tl_begin_gl_frame();
    assert(!t_scene.size);
    tl_set_scene_rate(&module, 5);
    tl_begin_gl_frame();
    assert(t_scene.size == 36 && t_scene.rate == 5);
    pthread_t worker;
    assert(!pthread_create(&worker, NULL, other_thread, NULL));
    assert(!pthread_join(worker, NULL));
    tl_set_scene_rate(&module, 1);
    tl_begin_gl_frame();
    assert(t_scene.rate == 1);
    tl_set_data_dir(NULL);
    tl_begin_gl_frame();
    assert(!t_scene.size);
}

static void check_heap_hint(void)
{
    static unsigned char pages[5 * 4096];
    void *next = pages + 4 * 4096;
    anon_add(pages, 4 * 4096, &game);
    assert(anon_continuation(next, &game));
    assert(!anon_continuation(next, &module));
    assert(!anon_continuation(next, NULL));
    assert(!anon_continuation(pages + 4096, &game));
    anon_remove((uintptr_t)pages + 4096, 4096);
    assert(anon_continuation(next, &game));
    assert(!anon_continuation(pages + 2 * 4096, &game));
    anon_remove((uintptr_t)pages, sizeof(pages));
    assert(!anon_continuation(next, &game));
    anon_add(pages, 4 * 4096, NULL);
    assert(!anon_continuation(next, &game));
    anon_remove((uintptr_t)pages, sizeof(pages));
}

int main(void)
{
    check_heap_hint();
    check_module_exit();
    check_binding();
    check_scene_time();
    return 0;
}
