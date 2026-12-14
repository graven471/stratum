
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

#include "h264/h264.h"
#include "sz/span.h"

#include <stdlib.h>

int LLVMFuzzerTestOneInput(const u8* data, usize size);

int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
  static const uint8_t sps_data[] = {0x42, 0x00, 0x1e, 0xf4, 0xf2};

  struct h264_sequence_parameter_set sps_table[H264_MAX_SPS_COUNT] = {};

  const h264_sps_result sps = h264_parse_sps(sz_span_make(sps_data, sizeof(sps_data)));

  if(!sps.ok)
    abort();

  for(u32 i = 0; i < H264_MAX_SPS_COUNT; ++i)
  {
    sps_table[i]                      = sps.data;
    sps_table[i].seq_parameter_set_id = i;
  }

  const h264_pps_result result = h264_parse_pps(sz_span_make(data, size), sps_table);

  (void)result;
  return 0;
}
