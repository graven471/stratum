#include "parser.h"

#include <assert.h>
#include <endian.h>
#include <stdint.h>

#include "sz/common.h"
#include "sz/span.h"
#include "sz/sz_byte_reader.h"
#include "sz/sz_result.h"
#include "sz/sz_types.h"

rtp_parse_result rtp_parse(sz_span rtp, struct rtp_packet* _Nonnull out)
{
  if(unlikely(rtp.len < RTP_HDR_LEN))
    return RTP_PARSE_TRUNCATED;

  sz_reader br = sz_reader_init(rtp);
  assert(br.pos == 0);

  /* we can use unchecked version here since we already validated len >= 12 so reading 1-byte is fine */
  const u8   first      = sz_reader_read_u8_unchecked(&br);
  const u8   version    = (first >> 6) & 0x03;
  const bool padding    = (first >> 5) & 1u;
  const bool extension  = (first >> 4) & 1u;
  const u8   csrc_count = first & 0x0F;

  if(unlikely(version != RTP_VERSION))
    return RTP_PARSE_INVALID_VERSION;

  const u8   second       = sz_reader_read_u8_unchecked(&br);
  const bool marker       = (second >> 7) & 0x1;
  const u8   payload_type = second & 0x7F;

  const u16 seq_number = sz_reader_read_u16_be_unchecked(&br);
  const u32 timestamp  = sz_reader_read_u32_be_unchecked(&br);
  const u32 ssrc       = sz_reader_read_u32_be_unchecked(&br);
  assert(br.pos == RTP_HDR_LEN);

  usize offset = RTP_HDR_LEN + (csrc_count * 4);

  if(unlikely(extension))
  {
    if(unlikely(offset + 4 > rtp.len))
      return RTP_PARSE_TRUNCATED;

    sz_reader_u16_result ext_len = sz_reader_read_u16_be(&br);

    if(unlikely(sz_is_err(ext_len)))
      return RTP_PARSE_TRUNCATED;

    const usize ext_size = 4 + (usize)ext_len.data * 4;

    if(ext_size > rtp.len - offset)
      return RTP_PARSE_TRUNCATED;

    offset += ext_size;
  }

  // nal starts from RTP_HDR_LEN + csrc_size
  if(unlikely(rtp.len < offset))
    return RTP_PARSE_TRUNCATED;

  usize payload_len = rtp.len - offset;

  if(padding)
  {
    if(payload_len == 0)
      return RTP_PARSE_INVALID_PADDING;

    const u8 padding_len = *sz_span_last(rtp);

    if(padding_len == 0 || padding_len > payload_len)
      return RTP_PARSE_INVALID_PADDING;

    payload_len -= padding_len;
  }

  out->cc              = csrc_count;
  out->marker          = marker;
  out->payload_type    = payload_type;
  out->ssrc            = ssrc;
  out->sequence_number = seq_number;
  out->timestamp       = timestamp;
  out->payload         = sz_span_subspan(rtp, offset, payload_len);

  if(unlikely(sz_span_is_null(out->payload)))
    return RTP_PARSE_TRUNCATED; /* (todo): change error code */

  return RTP_PARSE_OK;
}
