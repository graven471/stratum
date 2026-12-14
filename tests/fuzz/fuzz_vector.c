#include <assert.h>
#include <stdint.h>
#include <stddef.h>

#include "sz/sz_vector.h"

int LLVMFuzzerTestOneInput(const u8* data, usize size)
{
  sz_vector vec = {0};

  if(sz_vector_init(sizeof(u32), &vec) != SZ_VECTOR_OK)
    return 0;

  u32   model[4096];
  usize len = 0;

  for(usize i = 0; i + 1 < size; i += 2)
  {
    u32 value = data[i + 1];

    switch(data[i] % 3)
    {
      case 0:  // Push
      {
        if(len == 4096)
          break;

        if(sz_vector_push(&vec, value))
          model[len++] = value;

        break;
      }

      case 1:  // Pop
      {
        u32* p = sz_vector_pop(&vec);

        if(len == 0)
        {
          assert(p == nullptr);
        }
        else
        {
          assert(p != nullptr);
          assert(*p == model[--len]);
        }

        break;
      }

      case 2:  // Get
      {
        usize index = value;
        u32*  p     = sz_vector_get(&vec, index);

        if(index >= len)
        {
          assert(p == nullptr);
        }
        else
        {
          assert(p != nullptr);
          assert(*p == model[index]);
        }

        break;
      }
    }

    assert(sz_vector_len(&vec) == len);
    assert(sz_vector_len(&vec) <= sz_vector_capacity(&vec));
    assert(sz_vector_is_empty(&vec) == (len == 0));
    assert(sz_vector_elem_size(&vec) == sizeof(u32));
  }

  // Verify all surviving elements.
  for(usize i = 0; i < len; ++i)
  {
    u32* p = sz_vector_get(&vec, i);
    assert(p != nullptr);
    assert(*p == model[i]);
  }

  sz_vector_deinit(&vec);
  return 0;
}
