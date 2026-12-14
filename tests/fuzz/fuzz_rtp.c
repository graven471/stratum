#include <assert.h>
#include <stddef.h>
#include <stdint.h>

#include "rtp/parser.h"
#include "sz/span.h"

int LLVMFuzzerTestOneInput(const u8* data, usize size);

int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
  sz_span span = sz_span_make(data, size);

  struct rtp_packet packet = {0};

  rtp_parse_result result = rtp_parse(span, &packet);

  if(result != RTP_PARSE_OK)
    return 0;

  assert(size >= 12);

  return 0;
}
