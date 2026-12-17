/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "husk-tl-internal.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int main(int argc, char **argv)
{
    assert(argc == 2);
    tl_zip mapped, indexed;
    char err[256];
    assert(tl_zip_open(&mapped, argv[1], err, sizeof(err)));
    assert(tl_zip_open(&indexed, argv[1], err, sizeof(err)));
    tl_zip_unmap(&indexed);
    assert(!indexed.map && mapped.count == indexed.count);
    size_t stored = 0, deflated = 0;
    for (size_t i = 0; i < indexed.count; i++) {
        const tl_zip_entry *e = &indexed.entries[i];
        const uint8_t *a, *b;
        size_t na, nb;
        bool own_a, own_b;
        uint64_t oa, ob;
        assert(tl_zip_data_offset(&mapped, &mapped.entries[i], &oa));
        assert(tl_zip_data_offset(&indexed, e, &ob) && oa == ob);
        if (e->usize)
            assert(!tl_zip_data(&indexed, e, e->usize - 1, &b, &nb, &own_b, err, sizeof(err)));
        assert(tl_zip_data(&mapped, &mapped.entries[i], SIZE_MAX, &a, &na, &own_a, err, sizeof(err)));
        assert(tl_zip_data(&indexed, e, SIZE_MAX, &b, &nb, &own_b, err, sizeof(err)));
        assert(own_b && own_a == (e->method != 0));
        assert(na == nb && !memcmp(a, b, na));
        if (own_a) free((void *)a);
        free((void *)b);
        if (e->method == 0) stored++; else deflated++;
    }
    tl_zip_entry bad = { .local_offset = UINT64_MAX };
    uint64_t off;
    assert(!tl_zip_data_offset(&indexed, &bad, &off));
    tl_zip_close(&indexed);
    tl_zip_close(&mapped);
    printf("matched %zu stored and %zu compressed entries\n", stored, deflated);
}
