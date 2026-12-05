// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2019-2021 Stefan Schmidt
// Adapted from XbFoundry/xbdk xboxrt stdlib_ext_.c (0185ae2b7dc5).
#include <errno.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
/* PDCLib uses dlmalloc for both malloc and aligned_alloc. */
size_t dlmalloc_usable_size(void *mem);

void *_aligned_realloc(void *memblock, size_t size, size_t alignment)
{
    if (!alignment || (alignment & (alignment - 1)) || (memblock && ((uintptr_t)memblock & (alignment - 1)))) {
        errno = EINVAL;
        return NULL;
    }
    if (!size && memblock) {
        _aligned_free(memblock);
        return NULL;
    }

    void *replacement = _aligned_malloc(size, alignment);
    if (!replacement) {
        errno = ENOMEM;
        return NULL;
    }
    if (memblock) {
        size_t old_size = dlmalloc_usable_size(memblock);
        memcpy(replacement, memblock, old_size < size ? old_size : size);
        _aligned_free(memblock);
    }
    return replacement;
}
