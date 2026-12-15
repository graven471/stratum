#pragma once

#include <assert.h>
#include <errno.h>
#include <stddef.h>
#include <stdint.h>

#include <asm-generic/errno-base.h>
#include <sys/mman.h>
#include <sys/types.h>

#include "sz/common.h"
#include "sz/sz_types.h"

enum
{
  ARENA_FLAG_NONE       = 0,
  ARENA_FLAG_HUGE_PAGES = 1 << 1
};

struct sz_arena_config
{
  u8    flags;
  usize capacity;
  bool  pre_fault;
};

struct sz_arena
{
  u8*   base;
  usize capacity;
  usize offset;
};

static inline int sz_arena_init(const struct sz_arena_config* cfg, struct sz_arena* out)
{
  if(cfg == nullptr || out == nullptr || cfg->capacity == 0)
    return -EINVAL;

  void* base = mmap(nullptr, cfg->capacity, PROT_READ | PROT_WRITE,
      MAP_PRIVATE | MAP_ANONYMOUS | ((cfg->flags & ARENA_FLAG_HUGE_PAGES) ? MAP_HUGETLB : 0), -1, 0);

  if(base == MAP_FAILED)
    return -errno;

  if(cfg->pre_fault)
  {
    int retval = madvise(base, cfg->capacity, MADV_POPULATE_WRITE);

    if(retval != 0)
    {
      const int err = errno;
      munmap(base, cfg->capacity);
      return -err;
    }
  }

  out->base     = (u8*)base;
  out->offset   = 0;
  out->capacity = cfg->capacity;

  return 0;
}

// todo: sz_arena_set_alignment
[[_Clang::__no_sanitize__("unsigned-integer-overflow")]] static inline void* sz_arena_alloc_aligned(struct sz_arena* self,
    usize n,
    usize alignment)
{
  assert(alignment != 0 && (alignment & (alignment - 1)) == 0);

  const uptr address        = (uptr)(self->base + self->offset);
  const uptr padding        = (-address) & (alignment - 1);
  const uptr aligned_offset = self->offset + padding;

  /* thank you libfuzzer :p */
  if(unlikely(aligned_offset + n > self->capacity))
    return nullptr;

  self->offset = aligned_offset + n;
  return self->base + aligned_offset;
}

static __always_inline void* sz_arena_alloc(struct sz_arena* self, usize n, usize align)
{
  return sz_arena_alloc_aligned(self, n, align);
}

static __always_inline void* sz_arena_alloc_zeroed(struct sz_arena* self, usize n, usize align)
{
  u8* addr = sz_arena_alloc(self, n, align);

  if(unlikely(addr == nullptr))
    return nullptr;

  __builtin_memset(addr, 0, n);
  return addr;
}

static __always_inline void sz_arena_reset(struct sz_arena* self)
{
  self->offset = 0;
}

static __always_inline usize sz_arena_pos(struct sz_arena* self)
{
  return self->offset;
}

static __always_inline void sz_arena_release(struct sz_arena* self)
{
  if(self == nullptr || self->base == nullptr)
    return;

  munmap(self->base, self->capacity);
}
