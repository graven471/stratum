#include "sz/arena.h"
#include "sz/sz_types.h"

int LLVMFuzzerTestOneInput(const u8* data, usize size)
{
  struct sz_arena arena = {0};

  const struct sz_arena_config cfg = {
      .capacity = 4096,
  };

  if(sz_arena_init(&cfg, &arena) != 0)
    return 0;

  for(usize i = 0; i + 2 < size; i += 3)
  {
    usize n         = data[i + 1];
    usize alignment = (usize)1 << (data[i + 2] % 8);

    switch(data[i] % 3)
    {
      case 0:
        sz_arena_alloc_aligned(&arena, n, alignment);
        break;

      case 1:
        sz_arena_alloc_zeroed(&arena, n);
        break;

      case 2:
        sz_arena_reset(&arena);
        break;
    }

    assert(sz_arena_pos(&arena) <= arena.capacity);
  }

  sz_arena_release(&arena);
  return 0;
}
