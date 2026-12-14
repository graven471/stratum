#include <stddef.h>
#include <stdint.h>

#include "h264/h264.h"
#include "sz/span.h"

int LLVMFuzzerTestOneInput(const u8* data, usize size);

int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
  const sz_span span = sz_span_make(data, size);

  const h264_sps_result result = h264_parse_sps(span);
  (void)result;

  return 0;
}
