#include "sz/arena.h"
#include "sz/sz_types.h"

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#define FUZZ_CHECK(c)                                                                                                  \
  do                                                                                                                   \
  {                                                                                                                    \
    if(!(c))                                                                                                           \
      abort();                                                                                                         \
  } while(0) /* survives NDEBUG */

#define LIVE_MAX 2048

struct live
{
  u8*   p;
  usize n;
  u8    fill;
};

static const usize caps[] = {0, 1, 7, 64, 256, 4096};

static usize pick_size(u8 sel, usize cap)
{
  if(sel < 128)
    return sel; /* small sizes */

  const usize big[] = {cap / 2, cap ? cap - 1 : 0, cap, cap + 1, SIZE_MAX - 7, SIZE_MAX, 0, 1};
  return big[sel & 7]; /* near-capacity and overflow bait */
}

int LLVMFuzzerTestOneInput(const u8* data, usize size);

int LLVMFuzzerTestOneInput(const u8* data, usize size)
{
  if(size < 1)
    return 0;

  const usize cap = caps[data[0] % (sizeof caps / sizeof *caps)];

  struct sz_arena              arena = {0};
  const struct sz_arena_config cfg   = {.capacity = cap};
  if(sz_arena_init(&cfg, &arena) != 0)
    return 0;

  u8* const   base = (u8*)arena.storage;
  struct live live[LIVE_MAX];
  usize       nlive = 0;

  for(usize i = 1; i + 2 < size; i += 3)
  {
    const u8    op    = data[i] & 7;
    const usize n     = pick_size(data[i + 1], cap);
    const usize align = (usize)1 << (data[i + 2] % 13); /* up to 4096 */
    const usize pos   = sz_arena_pos(&arena);

    if(op == 7) /* reset, ~1 in 8 ops */
    {
      if(base && cap)
        memset(base, 0xAA, cap); /* dirty it so zeroed has to earn it */
      sz_arena_reset(&arena);
      nlive = 0;
      FUZZ_CHECK(sz_arena_pos(&arena) == 0);
      continue;
    }

    u8* p;

    if(op <= 4) /* aligned alloc */
    {
      p = sz_arena_alloc_aligned(&arena, n, align);

      /* reference model: does it fit, given the real address? */
      const uintptr_t start = ((uintptr_t)base + pos + align - 1) & ~(uintptr_t)(align - 1);
      const usize     off   = (usize)(start - (uintptr_t)base);
      const int       fits  = (off >= pos) && (off <= cap) && (n <= cap - off);

      if(n != 0) /* n==0 behaviour is API-defined */
        FUZZ_CHECK((p != NULL) == fits);

      if(p)
        FUZZ_CHECK(((uintptr_t)p & (align - 1)) == 0);
    }
    else /* zeroed alloc */
    {
      p = sz_arena_alloc_zeroed(&arena, n);

      if(n > cap - pos) /* definitely can't fit */
        FUZZ_CHECK(p == NULL);

      if(p)
        for(usize k = 0; k < n; k++)
          FUZZ_CHECK(p[k] == 0);
    }

    if(p && n)
    {
      FUZZ_CHECK(p >= base && n <= cap && (usize)(p - base) <= cap - n); /* in bounds, no wrap */

      FUZZ_CHECK(nlive < LIVE_MAX);
      live[nlive] = (struct live){p, n, (u8)(nlive + 1)};
      memset(p, live[nlive].fill, n); /* touch every byte: ASan sees overruns */
      nlive++;
    }

    /* overlap check: every earlier allocation must still hold its own fill */
    for(usize a = 0; a < nlive; a++)
      for(usize k = 0; k < live[a].n; k++)
        FUZZ_CHECK(live[a].p[k] == live[a].fill);

    FUZZ_CHECK(sz_arena_pos(&arena) <= cap);
    FUZZ_CHECK(sz_arena_pos(&arena) >= pos); /* monotonic between resets */
  }

  sz_arena_release(&arena);
  return 0;
}
