#include <stdint.h>
#include <stdlib.h>

#include "sz/sz_vector.h"

#define FUZZ_CHECK(c)                                                                                                  \
  do                                                                                                                   \
  {                                                                                                                    \
    if(!(c))                                                                                                           \
      abort();                                                                                                         \
  } while(0) /* survives NDEBUG */

#define MODEL_MAX (1u << 14)

static u32   model[MODEL_MAX];
static usize len;

static inline u32 xorshift32(u32 s)
{
  u64 x = s;
  x ^= (x << 13) & 0xFFFFFFFFu;
  x ^= x >> 17;
  x ^= (x << 5) & 0xFFFFFFFFu;
  return (u32)x;
}

static const usize bursts[] = {1, 1, 2, 3, 15, 16, 17, 63, 64, 65, 255, 1000};

int LLVMFuzzerTestOneInput(const u8* data, usize size);

int LLVMFuzzerTestOneInput(const u8* data, usize size)
{
  if(size < 1)
    return 0;

  /* init contract: hostile element sizes must not crash (overflow in init math) */
  if(data[0] & 0x80)
  {
    static const usize bad[] = {0, SIZE_MAX, SIZE_MAX / 2 + 1, SIZE_MAX / 4};
    sz_vector          v     = {0};
    if(sz_vector_init(bad[data[0] & 3], &v) == SZ_VECTOR_OK)
      sz_vector_deinit(&v);
    return 0;
  }

  sz_vector vec = {0};
  if(sz_vector_init(sizeof(u32), &vec) != SZ_VECTOR_OK)
    return 0;

  len            = 0;
  u32   rng      = 2463534242u;
  usize prev_cap = sz_vector_capacity(&vec);

  for(usize i = 1; i + 2 < size; i += 3)
  {
    const u8 op = data[i] % 7;
    const u8 a  = data[i + 1];
    const u8 b  = data[i + 2];

    switch(op)
    {
      case 0:
      case 1:
      case 2: /* push burst: crosses growth boundaries */
      {
        usize k = bursts[a % (sizeof bursts / sizeof *bursts)];
        if(k > MODEL_MAX - len)
          k = MODEL_MAX - len;

        for(usize j = 0; j < k; j++)
        {
          rng             = xorshift32(rng);
          const u32 value = rng ^ b; /* full 32-bit, mostly unique */

          FUZZ_CHECK(sz_vector_push(&vec, value)); /* no OOM here, so push must work */
          model[len++] = value;
        }
        break;
      }

      case 3:
      case 4: /* pop burst, including popping past empty */
      {
        usize k = bursts[a % (sizeof bursts / sizeof *bursts)];
        for(usize j = 0; j < k; j++)
        {
          u32* p = sz_vector_pop(&vec);
          if(len == 0)
          {
            FUZZ_CHECK(p == nullptr);
          }
          else
          {
            FUZZ_CHECK(p != nullptr);
            FUZZ_CHECK(*p == model[--len]);
          }
        }
        break;
      }

      case 5: /* get probe: edges, slack region, and absurd indices */
      {
        const usize cap      = sz_vector_capacity(&vec);
        const usize probes[] = {0, len ? len - 1 : 0, len, len + 1, cap, cap + 1, a, (usize)a << 8 | b, SIZE_MAX,
            SIZE_MAX - 1, (usize)1 << 32};

        const usize index = probes[b % (sizeof probes / sizeof *probes)];
        u32*        p     = sz_vector_get(&vec, index);

        if(index >= len)
          FUZZ_CHECK(p == nullptr); /* includes len..cap slack: ASan can't see this */
        else
        {
          FUZZ_CHECK(p != nullptr);
          FUZZ_CHECK(*p == model[index]);
        }
        break;
      }

      case 6: /* full verify: catches corruption from realloc/memmove bugs */
        for(usize k = 0; k < len; k++)
        {
          u32* p = sz_vector_get(&vec, k);
          FUZZ_CHECK(p != nullptr && *p == model[k]);
        }
        break;
    }

    const usize cap = sz_vector_capacity(&vec);
    FUZZ_CHECK(sz_vector_len(&vec) == len);
    FUZZ_CHECK(len <= cap);
    FUZZ_CHECK(cap >= prev_cap); /* drop this if your vector shrinks on pop */
    FUZZ_CHECK(sz_vector_is_empty(&vec) == (len == 0));
    FUZZ_CHECK(sz_vector_elem_size(&vec) == sizeof(u32));
    prev_cap = cap;
  }

  /* drain in LIFO order, then confirm empty really means empty */
  while(len)
  {
    u32* p = sz_vector_pop(&vec);
    FUZZ_CHECK(p != nullptr && *p == model[--len]);
  }
  FUZZ_CHECK(sz_vector_pop(&vec) == nullptr);
  FUZZ_CHECK(sz_vector_is_empty(&vec));

  sz_vector_deinit(&vec);
  return 0;
}
