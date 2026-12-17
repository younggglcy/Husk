/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "husk-tl-dvm-graphics.c"
#include <assert.h>

static int exceptions;
bool dvm_throw(const char *cls, const char *fmt, ...)
{
    (void)fmt;
    assert(!strcmp(cls, "java/lang/IllegalArgumentException"));
    ++exceptions;
    return false;
}

int main(void)
{
    uint8_t rgba[] = { 16, 32, 64, 128, 0, 0, 0, 0 };
    gbitmap bm = { .w = 1, .h = 2, .stride = 4, .px = rgba };
    uint8_t buf[12];
    memset(buf, 0xff, sizeof(buf));
    jobj dst = { .kind = TL_K_PRIM_ARRAY };
    dst.arr.data = buf;
    dst.arr.len = sizeof(buf);
    jvalue args[] = { { .j = (int64_t)(uintptr_t)&bm }, { .l = &dst }, { .i = 2 }, { .i = 8 } };
    assert(G_bmCopyToArray(NULL, args, NULL));
    assert(!memcmp(buf + 2, rgba, sizeof(rgba)) && buf[1] == 255 && buf[10] == 255);
    args[2].i = 5;
    assert(!G_bmCopyToArray(NULL, args, NULL));
    args[2].i = -1;
    assert(!G_bmCopyToArray(NULL, args, NULL));
    args[2].i = 0;
    args[3].i = 7;
    assert(!G_bmCopyToArray(NULL, args, NULL));
    assert(exceptions == 3 && buf[0] == 255 && buf[11] == 255);
}
