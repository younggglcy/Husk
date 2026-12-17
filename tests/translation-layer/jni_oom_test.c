/* SPDX-License-Identifier: GPL-2.0-or-later */
#include <assert.h>
#include <stdlib.h>
static int fail_at;
static void *test_calloc(size_t n, size_t size)
{
    if (fail_at > 0 && --fail_at == 0) return NULL;
    return calloc(n, size);
}
#define calloc test_calloc
#include "husk-tl-jni.c"
#undef calloc

static uint32_t slots(tl_jclass *c) { (void)c; return 3; }

int main(void)
{
    const tl_dvm_hooks hooks = { .instance_slots = slots };
    tl_jclass cls = { .dvm = &cls };
    jobj error = {0}, prior = {0};
    g_oom = &error;
    tl_dvm = &hooks;
    for (int i = 1; i <= 2; ++i) {
        fail_at = i;
        assert(!tl_jni_new_object(&cls));
        assert(tl_jni_pending_object() == &error);
        tl_jni_clear();
    }
    tl_jni_set_pending(&prior);
    fail_at = 1;
    assert(!tl_jni_new_object(&cls));
    assert(tl_jni_pending_object() == &prior);
    tl_jni_clear();
    jobj *o = tl_jni_new_object(&cls);
    assert(o && o->fields && o->nfields == 3 && !tl_jni_pending());
    free(o->fields);
    free(o);
}
