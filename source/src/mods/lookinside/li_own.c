/* li_own.c -- ExtendRR: how much memory is ours for sure (see li_size.h). It only asks, nothing is changed or kept.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#define _GNU_SOURCE
#include <link.h>
#include <stdint.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>
#include "li_size.h"

static const char g_here = 1;                    /* the library with this in it is ours */

static unsigned used_kb(uintptr_t from, uintptr_t to, uintptr_t page)
{
    unsigned char in[256]; unsigned n = 0;
    from &= ~(page - 1);
    while (from < to) {
        size_t k = (to - from + page - 1) / page;
        if (k > sizeof in) k = sizeof in;
        if (!mincore((void *)from, k * page, in)) for (size_t i = 0; i < k; i++) n += in[i] & 1;
        from += k * page;
    }
    return n * (unsigned)(page / 1024);
}
static int one(struct dl_phdr_info *in, size_t size, void *arg)
{
    struct li_own *o = arg; uintptr_t me = (uintptr_t)&g_here, page = (uintptr_t)sysconf(_SC_PAGESIZE); int mine = 0;
    (void)size;
    for (int i = 0; i < in->dlpi_phnum; i++) { const ElfW(Phdr) *h = &in->dlpi_phdr[i]; uintptr_t a = in->dlpi_addr + h->p_vaddr; mine |= h->p_type == PT_LOAD && me >= a && me < a + h->p_memsz; }
    if (!mine) return 0;
    for (int i = 0; i < in->dlpi_phnum; i++) {
        const ElfW(Phdr) *h = &in->dlpi_phdr[i]; uintptr_t a = in->dlpi_addr + h->p_vaddr, end = a + h->p_memsz, file = a;
        if (h->p_type != PT_LOAD) continue;
        if (h->p_filesz) { file = (a + h->p_filesz + page - 1) & ~(page - 1); o->program_kb += used_kb(a, a + h->p_filesz, page); }      /* the page where both meet belongs to the program */
        if (end > file) o->fixed_kb += used_kb(file, end, page);
    }
    return 1;
}
int li_own(struct li_own *o)
{
    memset(o, 0, sizeof *o);
    return dl_iterate_phdr(one, o) == 1 ? (int)(o->program_kb + o->fixed_kb) : 0;
}
