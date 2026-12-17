/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "husk-tl-xmem.h"
#include "husk-tl-codewrite.h"
#include <assert.h>
#include <string.h>

void tl_log_line(const char *fmt, ...) { (void)fmt; }
void *tl_ld_aot_exec(const void *p) { (void)p; return NULL; }
void *tl_ld_aot_writable(const void *p, size_t n) { (void)p; (void)n; return NULL; }

int main(void)
{
    char err[160];
    uint8_t *rx, *rw;
    assert(tl_xmem_open(2 * TL_XMEM_PAGE, err, sizeof(err)));
    assert(tl_xmem_alloc(TL_XMEM_PAGE, &rx, &rw));
    assert(!tl_xmem_set_guest_exec(rx, 4096, true));
    assert(!tl_xmem_set_guest_exec(rw, SIZE_MAX, true));
    assert(!tl_xmem_set_guest_exec(rw + 1, 4096, true));
    assert(!tl_xmem_set_guest_exec(rw + TL_XMEM_PAGE, 4096, true));
    assert(!tl_xmem_guest_exec(rw + 4096));
    const uint32_t answer[] = { 0x52800540, 0xd65f03c0 }; /* mov w0, #42; ret */
    memcpy(rw + 4096, answer, sizeof(answer));
    assert(tl_xmem_set_guest_exec(rw + 4096, 8192, true));
    assert(tl_xmem_guest_exec(rw + 4100) == rx + 4100);
    assert(!tl_xmem_guest_exec(rw + 4097));
    assert(!tl_xmem_guest_exec(rx + 4096));
    assert(!tl_xmem_guest_exec(rw + 4092));
    assert(!tl_xmem_guest_exec(rw + 12288));
    tl_codewrite_enable();
    int (*call)(void) = (void *)(rw + 4096);
    assert(call() == 42);
    assert(tl_codewrite_count() == 1);
    assert(tl_xmem_set_guest_exec(rw + 4096, 4096, false));
    assert(!tl_xmem_guest_exec(rw + 4096));
    assert(tl_xmem_guest_exec(rw + 8192) == rx + 8192);
    return 0;
}
