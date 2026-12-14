#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "sz/sz_byte_reader.h"

#define FUZZ_CHECK(c)                                                                                                  \
  do                                                                                                                   \
  {                                                                                                                    \
    if(!(c))                                                                                                           \
      abort();                                                                                                         \
  } while(0) /* survives NDEBUG */

#define RES_OK(r) sz_is_ok(r)

static volatile u8 sink;

static u64 read_reference(const u8* ptr, usize n, bool be)
{
  u64 value = 0;
  for(usize i = 0; i < n; ++i)
    value = (value << 8) | ptr[be ? i : n - i - 1];
  return value;
}

/* sizes that live on the edges, including ones where pos + n wraps */
static usize pick_n(u8 sel, usize pos, usize len)
{
  const usize rem   = len - pos;
  const usize t[16] = {
      0,
      1,
      2,
      3,
      7,
      8,
      9,
      15,
      16,
      rem,     /* exactly the rest */
      rem + 1, /* one too many */
      rem ? rem - 1 : 0,
      SIZE_MAX,
      pos ? ~pos + 1 : 0,           /* pos + n wraps to 0 */
      pos > 1 ? ~pos + 2 : 1 - pos, /* pos + n wraps to 1 */
      SIZE_MAX - pos,               /* pos + n == SIZE_MAX, no wrap */
  };
  return t[sel & 15];
}

#define CHECK_READ(call, width, be)                                                                                    \
  do                                                                                                                   \
  {                                                                                                                    \
    auto r = (call);                                                                                                   \
    if(rem >= (width))                                                                                                 \
    {                                                                                                                  \
      FUZZ_CHECK(sz_is_ok(r));                                                                                         \
      FUZZ_CHECK(sz_value(r) == read_reference(bytes + pos, (width), (be)));                                           \
      pos += (width);                                                                                                  \
    }                                                                                                                  \
    else                                                                                                               \
      FUZZ_CHECK(sz_is_err(r));                                                                                        \
  } while(0)

int LLVMFuzzerTestOneInput(const u8* data, usize size);

int LLVMFuzzerTestOneInput(const u8* data, usize size)
{
  if(size < 1)
    return 0;

  /* byte 0 = payload length, then payload, then 2-byte ops (op, arg) */
  const usize want = data[0];
  const usize len  = want < size - 1 ? want : size - 1;

  /* exact-size heap copy: ASan guards BOTH ends, so an under-read can't
     quietly land in the op bytes like it would in the original layout */
  u8* bytes = malloc(len ? len : 1);
  FUZZ_CHECK(bytes != NULL);
  memcpy(bytes, data + 1, len);

  sz_reader reader = sz_reader_init_from_bytes(bytes, len);
  usize     pos    = 0;

  for(usize i = 1 + len; i + 1 < size; i += 2)
  {
    const u8    op  = data[i] % 12;
    const usize rem = len - pos;
    const usize n   = pick_n(data[i + 1], pos, len);

    switch(op)
    {
      case 0: /* reset */
        sz_reader_reset(&reader);
        pos = 0;
        break;

      case 1: /* seek: must succeed iff it fits, never wrap */
      {
        const bool ok = sz_reader_seek(&reader, n);
        FUZZ_CHECK(ok == (n <= rem));
        if(ok)
          pos += n;
        break;
      }

      case 2:
        CHECK_READ(sz_reader_read_u8(&reader), 1, false);
        break;
      case 3:
        CHECK_READ(sz_reader_read_u16_le(&reader), 2, false);
        break;
      case 4:
        CHECK_READ(sz_reader_read_u16_be(&reader), 2, true);
        break;
      case 5:
        CHECK_READ(sz_reader_read_u32_le(&reader), 4, false);
        break;
      case 6:
        CHECK_READ(sz_reader_read_u32_be(&reader), 4, true);
        break;
      case 7:
        CHECK_READ(sz_reader_read_u64_le(&reader), 8, false);
        break;
      case 8:
        CHECK_READ(sz_reader_read_u64_be(&reader), 8, true);
        break;


      case 9: /* peek: never advances, span must be real memory */
      {

        auto r = sz_reader_peek(&reader, n);
        if(n != 0)
        {
          if(n <= rem)
          {
            FUZZ_CHECK(sz_is_ok(r));
            const auto span = sz_value(r);
            FUZZ_CHECK(span.len == n);
            FUZZ_CHECK(span.ptr == bytes + pos);
            for(usize k = 0; k < n; k++)
              sink ^= span.ptr[k];
          }
          else
            FUZZ_CHECK(sz_is_err(r));
        }
        break;
      }

      case 10: /* read_bytes: like peek, but advances */
      {
        auto r = sz_reader_read_bytes(&reader, n);
        if(n != 0)
        {
          if(n <= rem)
          {
            FUZZ_CHECK(RES_OK(r));
            FUZZ_CHECK(r.data.len == n);
            FUZZ_CHECK(r.data.ptr == bytes + pos);
            for(usize k = 0; k < n; k++)
              sink ^= r.data.ptr[k];
            pos += n;
          }
          else
            FUZZ_CHECK(!RES_OK(r));
        }
        break;
      }

      case 11: /* can_read: wrap bait is already in pick_n */
        FUZZ_CHECK(sz_reader_can_read(&reader, n) == (n <= rem));
        FUZZ_CHECK(!sz_reader_can_read(&reader, SIZE_MAX));
        break;
    }

    FUZZ_CHECK(pos <= len);
    FUZZ_CHECK(sz_reader_tell(&reader) == pos);
    FUZZ_CHECK(sz_reader_remaining(&reader) == len - pos);
    FUZZ_CHECK(sz_reader_eof(&reader) == (pos == len));
  }

  /* final sweep: the whole payload must come back intact in one read */
  sz_reader_reset(&reader);
  if(len)
  {
    auto r = sz_reader_read_bytes(&reader, len);
    FUZZ_CHECK(RES_OK(r));
    FUZZ_CHECK(r.data.len == len);
    FUZZ_CHECK(memcmp(r.data.ptr, bytes, len) == 0);
  }
  FUZZ_CHECK(sz_reader_eof(&reader));

  free(bytes);
  return 0;
}
