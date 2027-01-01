#include "h264.h"

#include <asm-generic/errno-base.h>
#include <assert.h>
#include <bits/posix1_lim.h>
#include <endian.h>
#include <immintrin.h>
#include <mmintrin.h>
#include <rte_branch_prediction.h>
#include <rte_memcpy.h>
#include <stdbit.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

#include <sys/cdefs.h>
#include <sys/types.h>

#include "rtp/parser.h"
#include "sz/arena.h"
#include "sz/common.h"
#include "sz/log.h"
#include "sz/span.h"
#include "sz/sz_result.h"
#include "sz/sz_types.h"

typedef enum : u8
{
  NAL_TYPE_UNKNOWN = 0,
  NAL_TYPE_SINGLE,
  NAL_TYPE_STAP_A,
  NAL_TYPE_FU_A,
  NAL_UNDEFINED
} nal_packet_type_t;

static const nal_packet_type_t nal_type_table[32] = {
    [1 ... 23]  = NAL_TYPE_SINGLE,
    [24]        = NAL_TYPE_STAP_A,
    [25 ... 27] = NAL_TYPE_UNKNOWN,  // we don't support these
    [28]        = NAL_TYPE_FU_A,
    [29]        = NAL_UNDEFINED,
    [30 ... 31] = NAL_UNDEFINED,
};

typedef enum
{
  H264_NAL_UNSPECIFIED = 0,
  H264_NAL_SLICE       = 1,
  H264_NAL_IDR         = 5,
  H264_NAL_SEI         = 6,
  H264_NAL_SPS         = 7,
  H264_NAL_PPS         = 8,
  H264_NAL_AUD         = 9,
} h264_nal_content_type_t;

static inline nal_packet_type_t get_nal_packet_type(u8 nal)
{
  return nal_type_table[nal & 0x1F];
}

sz_no_discard h264_decoder_result h264_decoder_init(struct h264_decoder_config* cfg)
{
  if(cfg->bitstream_cfg.capacity == 0 || cfg->metadata_cfg.capacity == 0)
    return sz_err(h264_decoder_result, SZ_H264_ERR_INVALID_ARGUMENT);

  /* (fixme): use internal arena to allocate this */
  struct h264_decoder decoder = {};

  cfg->metadata_cfg.capacity =
      sz_max((1U << 15) * sizeof *decoder.current_picture.slice_offsets, cfg->metadata_cfg.capacity);
  cfg->bitstream_cfg.capacity = sz_max((1U << 22), cfg->bitstream_cfg.capacity);

  if(sz_arena_init(&cfg->bitstream_cfg, &decoder.bitstream_arena) != 0)
    return sz_err(h264_decoder_result, SZ_H264_MEMORY_ERROR);

  if(sz_arena_init(&cfg->metadata_cfg, &decoder.metadata_arena) != 0)
  {
    sz_arena_release(&decoder.bitstream_arena);
    return sz_err(h264_decoder_result, SZ_H264_MEMORY_ERROR);
  }

  decoder.current_picture.slice_offsets = sz_arena_alloc(&decoder.metadata_arena,
      (1U << 15) * sizeof *decoder.current_picture.slice_offsets, sizeof *decoder.current_picture.slice_offsets);

  decoder.current_picture.bitstream = sz_arena_alloc(
      &decoder.bitstream_arena, (1U << 22) - 256, sizeof *decoder.current_picture.bitstream);

  /* (fixme): remove this -256 after fixing vulkan host allocation */
  decoder.current_picture.bitstream_capacity = (1U << 22) - 256;  // 4 MiB
  decoder.current_picture.slice_capacity     = 1U << 15;          // 32,768 entries

  return sz_ok(h264_decoder_result, decoder);
}

sz_no_discard static __always_inline h264_result h264_append_annexb_slice(sz_span rtp_payload,
    struct h264_decoder*                                                          decoder)
{
  /* (todo): we want to get rid of this copy instead of receiving frame in rte_pkt and having rtp_payload
   * just receive directly in bitstream arena if possible
   * before processing [ETH][IP][UDP][RTP][NAL Header][Slice Data]
   * after processing  [00000000000000001][NAL Header][Slice Data]
   */
  const usize          annex_b_len = 4;
  struct h264_picture* picture     = &decoder->current_picture;

  if(unlikely(picture->bitstream_size + rtp_payload.len + annex_b_len > picture->bitstream_capacity))
    return SZ_H264_ERR_OUT_OF_MEMORY;

  if(unlikely(picture->slice_count >= picture->slice_capacity))
    return SZ_H264_ERR_OUT_OF_MEMORY;

  picture->slice_offsets[picture->slice_count++] = (u32)picture->bitstream_size;
  u8* ptr                                        = &picture->bitstream[picture->bitstream_size];

  /*  00 00 00 01 | nal_header | rest */
  ptr[0] = 0;
  ptr[1] = 0;
  ptr[2] = 0;
  ptr[3] = 1;
  rte_memcpy(ptr + annex_b_len, rtp_payload.ptr, rtp_payload.len);
  picture->bitstream_size += rtp_payload.len + annex_b_len;

  return SZ_H264_OK;
}

static void handle_nal_fu_a(sz_span rtp_payload)
{
  /*
     this payload type allows fragmenting a NAL unit into several RTP packets.
     Fragmentation is defined only for a single NAL unit and not for any
     aggregation packets
     Fragments of the same NAL unit MUST be sent in consecutive order with
     ascending RTP sequence numbers (with no other RTP packets within the
     same RTP packet stream being sent between the first and last fragment).

     NAL unit MUST be reassembled in RTP sequence number order.

     0                   1                   2                   3
     0 1 2 3 4 5 6 7 8 9 0 1 2 3 4 5 6 7 8 9 0 1 2 3 4 5 6 7 8 9 0 1
    +-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
    | FU indicator  |   FU header   |                               |
    +-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+                               |
    |                                                               |
    |                         FU payload                            |
    |                                                               |
    |                               +-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
    |                               :...OPTIONAL RTP padding        |
    +-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+

    Figure 14.  RTP payload format for FU-A
    FU indicator layout is same as regualar NAL header

    FU header is defined like this:
    +---------------+
    |S|E|R|  Type   |
    +---------------+

    S: 1 bit
     when set to one, the start bit indicates the start of a fragmented NAL unit basically the first
     packet of FU-A will have S = 1

    E: 1 bit
      when set to one, the End bit indicates the end of a fragmented NAL unit i.e., the last byte of
      the payload is also the last byte of the fragmented NAL unit.

    R: 1 bit
      Reserved bit MUST be equal to 0 and MUST be ignored by the receiver.

    Type 5 bits
      The NAL unit payload type
    */

  const u8* fu_header = sz_span_at(rtp_payload, 1);
  if(fu_header == nullptr)
    return;

  // const u8 pt = *fu_header & 0x1F;
  // const u8 start = (*fu_header >> 7) & 0x01;
  // const u8 end = (*fu_header >> 6) & 0x01;

  // start = 1, end = 0 -> start of fragmented packet
  // start = 0, end = 0 -> middle of fragmented packet
  // start = 0, end = 1 -> end of fragment packet
}

typedef struct
{
  const u8* data;
  u64       size_bits;
  u64       pos;  // current bit position
  bool      err;
} bitreader;

static __always_inline void br_init(bitreader* br, const u8* data, usize size_bytes)
{
  br->data      = data;
  br->size_bits = (u64)size_bytes * 8;
  br->pos       = 0;
  br->err       = false;
}

static __always_inline unsigned get_bit(const u8* data, u64 pos)
{
  return (data[pos >> 3] >> (7 - (pos & 7))) & 1u;
}

static bool read_ue_slow(bitreader* br, u32* out)
{
  u64      pos = br->pos;
  unsigned z   = 0;

  for(;;)
  {
    if(pos >= br->size_bits)
      return false;
    if(get_bit(br->data, pos++))
      break;
    if(++z > 31)
      return false;
  }
  if(pos + z > br->size_bits)
    return false;

  u64 suffix = 0;
  for(unsigned i = 0; i < z; i++)
    suffix = (suffix << 1) | get_bit(br->data, pos++);

  *out    = (u32)(((1ull << z) - 1) + suffix);
  br->pos = pos;
  return true;
}

[[_Clang::__no_sanitize__("unsigned-shift-base")]] static __always_inline bool read_ue(bitreader* br, u32* out)
{
  // Exp-Golomb
  // [ leading zeros ][ 1 ][ information bits ]
  const u64 pos = br->pos;
  if(unlikely(pos >= br->size_bits))
    return false;

  u64 word;
  __builtin_memcpy(&word, br->data + (pos >> 3), sizeof word);
  word = __builtin_bswap64(word) << (pos & 7);  // >= 57 valid bits

  if(likely(word != 0))
  {  // clz(0) is UB
    const unsigned z = (unsigned)__builtin_clzll(word);
    if(z <= 28)
    {  // 2z+1 <= 57
      const unsigned len = 2 * z + 1;
      if(pos + len > br->size_bits)
        return false;

      // The 2z+1 bits read as one integer are (1<<z) | suffix,
      // and ue value = (1<<z) - 1 + suffix = that integer - 1.
      const u64 code = word >> (64 - len);
      *out           = (u32)(code - 1);
      br->pos        = pos + len;
      return true;
    }
  }
  return read_ue_slow(br, out);
}

static inline u32 read_ue_s(bitreader* br)
{
  u32 v = 0;
  if(br->err || !read_ue(br, &v))
  {
    br->err = true;
    return 0;
  }
  return v;
}

// se(v): 0, 1, -1, 2, -2, ... mapped from ue
static __always_inline bool read_se(bitreader* br, i32* out)
{
  u32 k;
  if(!read_ue(br, &k))
    return false;
  *out = (k & 1) ? (i32)((k >> 1) + 1) : -(i32)(k >> 1);
  return true;
}

static __always_inline i32 read_se_s(bitreader* br)
{
  i32 v = 0;
  if(unlikely(br->err || !read_se(br, &v)))
  {
    br->err = true;
    return 0;
  }
  return v;
}

[[_Clang::__no_sanitize__("unsigned-shift-base")]] static __always_inline u32 read_u(bitreader* br, unsigned n)
{
  if(unlikely(br->err || br->pos > br->size_bits || n > br->size_bits - br->pos))
  {
    br->err = true;
    return 0;
  }

  u64 word;
  memcpy(&word, br->data + (br->pos >> 3), sizeof word);
  word = be64toh(word) << (br->pos & 7);
  br->pos += n;
  return (u32)(word >> (64 - n));
}

static __always_inline void skip_bits(bitreader* br, uint64_t n)
{
  if(br->err || br->pos + n > br->size_bits)
  {
    br->err = true;
    return;
  }
  br->pos += n;
}

static __always_inline bool scaling_list(bitreader* br, u8* scaling_list, unsigned size_of_scaling_list)
{
  unsigned last_scale                      = 8;
  unsigned next_scale                      = 8;
  bool     use_default_scaling_matrix_flag = false;

  for(unsigned j = 0; j < size_of_scaling_list; ++j)
  {
    if(next_scale != 0)
    {
      u8 delta_scale                  = read_u(br, 1);
      next_scale                      = (last_scale + delta_scale + 256) % 256;
      use_default_scaling_matrix_flag = (j == 0 && next_scale == 0);
    }
    scaling_list[j] = (next_scale == 0) ? last_scale : next_scale;
    last_scale      = scaling_list[j];
  }
  return use_default_scaling_matrix_flag;
}

sz_define_result(h264_hrd_parameters_result, struct h264_hrd_parameters, h264_result);
static inline h264_hrd_parameters_result h264_hrd_parameters(bitreader* br)
{
  struct h264_hrd_parameters out = {};
  out.cpb_cnt_minus1             = read_ue_s(br);
  SZ_CHECK(out.cpb_cnt_minus1 > 31, h264_hrd_parameters_result, SZ_H264_ERR_OUT_OF_RANGE);

  skip_bits(br, 8);  // // bit_rate_scale u(4) + cpb_size_scale u(4)

  /* (todo): When the bit_rate_value_minus1[ SchedSelIdx ] syntax element is not present, the value of BitRate[
   SchedSelIdx ] shall be inferred as follows: Read Annex E E.2.2 HRD parameters semantics
  */
  for(u32 sched_sel_idx = 0; sched_sel_idx <= out.cpb_cnt_minus1; sched_sel_idx++)
  {
    out.bit_rate_value_minus1[sched_sel_idx] = read_ue_s(br);
    out.cpb_size_value_minus1[sched_sel_idx] = read_ue_s(br);

    SZ_CHECK(out.bit_rate_value_minus1[sched_sel_idx] > UINT32_MAX - 1
                 || out.cpb_size_value_minus1[sched_sel_idx] > UINT32_MAX - 1,
        h264_hrd_parameters_result, SZ_H264_ERR_OUT_OF_RANGE);

    if(likely(sched_sel_idx > 0))
      SZ_CHECK(out.bit_rate_value_minus1[sched_sel_idx] <= out.bit_rate_value_minus1[sched_sel_idx - 1]
                   || out.cpb_size_value_minus1[sched_sel_idx] <= out.cpb_size_value_minus1[sched_sel_idx - 1],
          h264_hrd_parameters_result, SZ_H264_ERR_OUT_OF_RANGE);

    out.cbr_flag[sched_sel_idx] = read_u(br, 1);
  }

  out.initial_cpb_removal_delay_length_minus1 = read_u(br, 5);
  out.cpb_removal_delay_length_minus1         = read_u(br, 5);
  out.dpb_output_delay_length_minus1          = read_u(br, 5);
  out.time_offset_length                      = read_u(br, 5);

  return sz_ok(h264_hrd_parameters_result, out);
}

sz_define_result(h264_vui_result, struct h264_vui, h264_result);
static inline h264_vui_result h264_vui_parameters(bitreader* br)
{
  struct h264_vui vui = {};

  if(read_u(br, 1))
  {
#define Extended_SAR 255
    if(read_u(br, 1) == Extended_SAR)
    {
      (void)read_u(br, 16);
      (void)read_u(br, 16);
    }
#undef Extended_SAR
  }

  if(read_u(br, 1))
    skip_bits(br, 1);

  if(read_u(br, 1))
  {
    skip_bits(br, 3);  // video format

    vui.video_full_range_flag = read_u(br, 1);
    if(read_u(br, 1))
    {  // colour_description_present_flag
      vui.colour_primaries         = read_u(br, 1);
      vui.transfer_characteristics = read_u(br, 1);
      vui.matrix_coefficients      = read_u(br, 1);
    }
    else
    {
      vui.colour_primaries         = 2;
      vui.transfer_characteristics = 2;
      vui.matrix_coefficients      = 2;
    }
  }

  if(read_u(br, 1))
  {  // chroma_loc_info_present_flag
    // skip chroma_sample_loc_type_top_field and chroma_sample_loc_type_bottom_field
    (void)read_ue_s(br);
    (void)read_ue_s(br);
  }

  if(read_u(br, 1))
  {  // timing_info_present_flag
    (void)read_u(br, 32);
    (void)read_u(br, 32);
    (void)read_u(br, 1);
  }

  u8 nal_hrd_parameters_present_flag = read_u(br, 1);
  u8 vcl_hrd_parameters_present_flag = read_u(br, 1);

  if(nal_hrd_parameters_present_flag)
  {
    const h264_hrd_parameters_result result = h264_hrd_parameters(br);
    SZ_CHECK(sz_is_err(result), h264_vui_result, result.error);
  }

  if(vcl_hrd_parameters_present_flag)
  {
    const h264_hrd_parameters_result result = h264_hrd_parameters(br);
    SZ_CHECK(sz_is_err(result), h264_vui_result, result.error);
  }

  if(nal_hrd_parameters_present_flag || vcl_hrd_parameters_present_flag)
    skip_bits(br, 1);  // low_delay_hrd_flag

  skip_bits(br, 1);  // pic_struct_present_flag

  if(read_u(br, 1))
  {                    // bitstream_restriction_flag
    skip_bits(br, 1);  // motion_vectors_over_pic_boundaries_flag
    read_ue_s(br);     // max_bytes_per_pic_denom
    read_ue_s(br);     // max_bits_per_mb_denom
    read_ue_s(br);     // log2_max_mv_length_horizontal
    read_ue_s(br);     // log2_max_mv_length_vertical
    read_ue_s(br);     // max_num_reorder_frames
    read_ue_s(br);     // max_dec_frame_buffering
  }
  return sz_ok(h264_vui_result, vui);
}

// returns zero when failed otherwise returns number of bytes copied into dst
static inline usize nal_to_rbsp_scalar(u8* dst, const u8* src, usize len)
{
  if(unlikely(len == 0 || dst == nullptr || src == nullptr))
    return 0;
  /*
      0  1  2  3  4  5  6  7  8  9  10  11  12  13  14  15  16
      0h 0h 33 4d 5A 00 00 03 01 0h 0h  0f  00  00  03  02  0H
      |__________________|  n |__________________|   n  |____|
          copy these          ^  copy these             ^ copy these
                               src after 1 run           src after sec run

     [0............6] [7] [8............13] [14] [15.............16]
        COPY         SKIP      COPY         SKIP       COPY
     */
  usize zeros         = 0;
  usize bytes_written = 0;

  for(usize i = 0; i < len; ++i)
  {
    if(zeros == 0x02 && src[i] == 0x03 && i < (len - 1) && src[i + 1] <= 0x03)
    {
      rte_memcpy(dst, src, i);
      dst += i;
      bytes_written += i;
      src += (i + 1);
      len -= (i + 1);
      zeros = 0;
      i     = 0;
    }

    if(src[i] == 0)
      ++zeros;
    else
      zeros = 0;
  }

  // copy the remaining bytes when loop finishes without encountering another EBP
  if(len > 0)
  {
    rte_memcpy(dst, src, len);
    bytes_written += len;
  }

  return bytes_written;
}

sz_no_discard h264_sps_result h264_parse_sps(sz_span data)
{
  // (note): all fields inside sps is Inferred to 0 when not present.
  struct h264_sequence_parameter_set sps = {};

  u8    rbsp_data[data.len + 7] = {};
  usize rbsp_len                = nal_to_rbsp_scalar(rbsp_data, data.ptr, data.len);

  SZ_CHECK(rbsp_len == 0, h264_sps_result, SZ_H264_INTERNAL_ERROR); /* (todo): add nal_to_rbsp error */

  bitreader bit_reader;
  br_init(&bit_reader, rbsp_data, rbsp_len);

#define ue_s() read_ue_s(&bit_reader)
#define se_s() read_se_s(&bit_reader)
#define u_s(n) read_u(&bit_reader, n)

  sps.profile_idc          = u_s(8);
  sps.constraint_set_flags = u_s(8);
  sps.level_idc            = u_s(8);
  sps.seq_parameter_set_id = ue_s();

  SZ_CHECK(sps.seq_parameter_set_id >= H264_MAX_SPS_COUNT, h264_sps_result, SZ_H264_INVALID_SYNTAX);

  switch(sps.profile_idc)
  {
    // (todo): use lookup table for clarity
    case H264_PROFILE_HIGH:
    case H264_PROFILE_HIGH_10:
    case H264_PROFILE_HIGH_422:
    case H264_PROFILE_HIGH_444_PREDICTIVE:
    case H264_PROFILE_CAVLC_444_INTRA:
    case H264_PROFILE_SCALABLE_BASELINE:
    case H264_PROFILE_SCALABLE_HIGH:
    case H264_PROFILE_MULTIVIEW_HIGH:
    case H264_PROFILE_STEREO_HIGH:
    case H264_PROFILE_MULTIVIEW_DEPTH_HIGH:
    case H264_PROFILE_ENHANCED_MULTIVIEW_DEPTH_HIGH:
    case H264_PROFILE_MFC_HIGH:
    case H264_PROFILE_MFC_DEPTH_HIGH:
      /* 0 is monochrome 1 is 4:2:0, 2 is 4:2:2, 3 is 4:4:4 */
      sps.chroma_format_idc = ue_s();

      SZ_CHECK(sps.chroma_format_idc > 3, h264_sps_result, SZ_H264_INVALID_SYNTAX);

      /* Inferred to be 0 when not present. */
      if(sps.chroma_format_idc == 3)
        sps.separate_colour_plane_flag = u_s(1);

      /* Inferred to be 0 when not present. */
      sps.bit_depth_luma_minus8   = ue_s();
      sps.bit_depth_chroma_minus8 = ue_s();

      SZ_CHECK(sps.bit_depth_luma_minus8 > 6 || sps.bit_depth_chroma_minus8 > 6, h264_sps_result,
          SZ_H264_INVALID_SYNTAX);

      sps.qpprime_y_zero_transform_bypass_flag = u_s(1);
      sps.seq_scaling_matrix_present_flag      = u_s(1);

      if(sps.seq_scaling_matrix_present_flag)
      {
        for(int i = 0; i < ((sps.chroma_format_idc != 3) ? 8 : 12); ++i)
        {
          sps.seq_scaling_list_present_flag[i] = u_s(1);

          /* equal to 1 specifies that the syntax structure for scaling list i is present in the sequence
        parameter set. */
          if(sps.seq_scaling_list_present_flag[i])
          {
            if(i < 6)
              sps.use_default_scaling_matrix_flag[i] =
                  scaling_list(&bit_reader, sps.scaling_list_4x4[i], 16);
            else
              sps.use_default_scaling_matrix_flag[i] =
                  scaling_list(&bit_reader, sps.scaling_list_8x8[i - 6], 64);
          }  // <- if sps.seq_scaling_list_present_flag[i]
        }  // <- for loop
      }  // <- if sps.seq_scaling_matrix_present_flag
      break;

    default:
      /* default value of chroma_format_idc must needs to be 1 if it does not exists */
      sps.chroma_format_idc = 1;
      break;
  }

  /* (todo): do we have to validate this */
  sps.log2_max_frame_num_minus4 = ue_s();
  sps.pic_order_cnt_type        = ue_s();

  /* The value of pic_order_cnt_type shall be in the range of 0 to 2, inclusive. */
  SZ_CHECK(sps.pic_order_cnt_type > 2, h264_sps_result, SZ_H264_INVALID_SYNTAX);

  if(sps.pic_order_cnt_type == 0)
  {
    /* spec says: The value of log2_max_pic_order_cnt_lsb_minus4 shall be in the range of 0 to 12, inclusive. */
    sps.log2_max_pic_order_cnt_lsb_minus4 = ue_s();
    SZ_CHECK(sps.log2_max_pic_order_cnt_lsb_minus4 > 12, h264_sps_result, SZ_H264_INVALID_SYNTAX);

    sps.max_pic_order_cnt_lsb = (u32)1 << (sps.log2_max_pic_order_cnt_lsb_minus4 + 4);
  }
  else if(sps.pic_order_cnt_type == 1)
  {
    sps.delta_pic_order_always_zero_flag = u_s(1);
    sps.offset_for_non_ref_pic           = se_s();
    sps.offset_for_top_to_bottom_field   = se_s();

    SZ_CHECK(sps.offset_for_non_ref_pic == INT32_MIN || sps.offset_for_top_to_bottom_field == INT32_MIN,
        h264_sps_result, SZ_H264_ERR_OUT_OF_RANGE);

    sps.num_ref_frames_in_pic_order_cnt_cycle = ue_s();

    SZ_CHECK(sps.num_ref_frames_in_pic_order_cnt_cycle > 255, h264_sps_result, SZ_H264_ERR_BAD_REF_FRAMES);

    for(u32 i = 0; i < sps.num_ref_frames_in_pic_order_cnt_cycle; ++i)
    {
      sps.offset_for_ref_frame[i] = se_s();

      SZ_CHECK(sps.offset_for_ref_frame[i] == INT32_MIN, h264_sps_result, SZ_H264_ERR_OUT_OF_RANGE);
    }
  }

  sps.max_num_ref_frames                   = ue_s();
  sps.gaps_in_frame_num_value_allowed_flag = u_s(1);
  sps.pic_width_in_mbs_minus1              = ue_s();
  sps.pic_height_in_map_units_minus1       = ue_s();
  sps.frame_mbs_only_flag                  = u_s(1);

  /* we don't support interlace video */
  SZ_CHECK(!sps.frame_mbs_only_flag, h264_sps_result, SZ_H264_UNSUPPORTED_FEATURE);

  SZ_CHECK(sps.pic_width_in_mbs_minus1 >= H264_MAX_MB_WIDTH, h264_sps_result, SZ_H264_ERR_OUT_OF_RANGE);
  SZ_CHECK(sps.pic_height_in_map_units_minus1 >= H264_MAX_MB_HEIGHT, h264_sps_result, SZ_H264_ERR_OUT_OF_RANGE);

  if(!sps.frame_mbs_only_flag)
    sps.mb_adaptive_frame_field_flag = u_s(1);

  sps.direct_8x8_inference_flag = u_s(1);

  SZ_CHECK(sps.frame_mbs_only_flag == 0 && sps.direct_8x8_inference_flag != 1, h264_sps_result,
      SZ_H264_INVALID_SYNTAX);

  sps.frame_cropping_flag = u_s(1);

  if(sps.frame_cropping_flag)
  {
    sps.frame_crop_left_offset   = ue_s();
    sps.frame_crop_right_offset  = ue_s();
    sps.frame_crop_top_offset    = ue_s();
    sps.frame_crop_bottom_offset = ue_s();
  }

  sps.vui_parameters_present_flag = u_s(1);

  if(sps.vui_parameters_present_flag)
  {
    const h264_vui_result result = h264_vui_parameters(&bit_reader);
    SZ_CHECK(sz_is_err(result), h264_sps_result, result.error);
    sps.vui         = result.data;
    sps.vui_present = true;
  }

  SZ_CHECK(bit_reader.err, h264_sps_result, SZ_H264_ERR_TRUNCATED);

  /* derived variables */
  sps.qp_bd_offset_y = 6 * (i32)sps.bit_depth_luma_minus8;
  sps.qp_bd_offset_c = 6 * (i32)sps.bit_depth_chroma_minus8;
  sps.max_frame_num  = (1U << (sps.log2_max_frame_num_minus4 + 4));

  for(u32 i = 0; i < sps.num_ref_frames_in_pic_order_cnt_cycle; i++)
    sps.expected_delta_per_pic_order_cnt_cycle += sps.offset_for_ref_frame[i];

  /* refer to A.3 levels in Annex A */
  const bool constraint_set_flag_3 = (sps.constraint_set_flags >> 4) & 1u;
  const bool b_is_level_1b = sps.level_idc == 11 && constraint_set_flag_3
                             && (sps.profile_idc == H264_PROFILE_BASELINE || sps.profile_idc == H264_PROFILE_MAIN
                                 || sps.profile_idc == H264_PROFILE_EXTENDED);

  /* validate before indexing either table */
  const u32 level_idx = b_is_level_1b ? 9 : sps.level_idc;
  SZ_CHECK(level_idx >= sz_array_size(max_fs_table), h264_sps_result, SZ_H264_INVALID_SYNTAX);

  const u32 max_fs      = max_fs_table[level_idx];
  const u32 max_dpb_mbs = max_dpb_mbs_table[level_idx];
  SZ_CHECK(max_fs == 0 || max_dpb_mbs == 0, h264_sps_result, SZ_H264_INVALID_SYNTAX);

  const u32 pic_width_in_mbs        = sps.pic_width_in_mbs_minus1 + 1;
  const u32 pic_height_in_map_units = sps.pic_height_in_map_units_minus1 + 1;
  /* we already validated pic_height_in_map_units_minus1 */
  const u32 frame_height_in_mbs = (2 - sps.frame_mbs_only_flag) * pic_height_in_map_units;
  const u32 pic_size_in_mbs     = pic_width_in_mbs * frame_height_in_mbs;

  /* Annex A: picture dimension constraints */
  SZ_CHECK((u64)pic_width_in_mbs * pic_width_in_mbs > (u64)(8u * max_fs), h264_sps_result, SZ_H264_ERR_OUT_OF_RANGE);
  SZ_CHECK((u64)frame_height_in_mbs * frame_height_in_mbs > (u64)(8u * max_fs), h264_sps_result,
      SZ_H264_ERR_OUT_OF_RANGE);
  SZ_CHECK(pic_size_in_mbs > max_fs, h264_sps_result, SZ_H264_ERR_OUT_OF_RANGE);

  /* Annex A: DPB constraints */
  sps.max_dpb_frames = sz_min(max_dpb_mbs / pic_size_in_mbs, 16u);
  SZ_CHECK(sps.max_num_ref_frames > sps.max_dpb_frames, h264_sps_result, SZ_H264_ERR_OUT_OF_RANGE);

#undef ue_s
#undef se_s
#undef u_s

  return sz_ok(h264_sps_result, sps);
}

/* A.2 profiles in Annex A */
h264_void_result static inline h264_validate_profile(const struct h264_sequence_parameter_set* sps,
    const struct h264_picture_parameter_set*                                                   pps,
    const struct h264_slice_header* slice_hdr,
    const u8                        nal_unit_type)
{
  const u8 slice_type = slice_hdr->slice_type % 5;
  switch(sps->profile_idc)
  {
    case H264_PROFILE_BASELINE:
      SZ_CHECK(nal_unit_type != H264_NAL_SLICE && nal_unit_type != H264_NAL_IDR, h264_void_result,
          SZ_H264_ERR_BAD_NAL);

      SZ_CHECK((slice_type != H264_SLICE_I && slice_type != H264_SLICE_P) || sps->frame_mbs_only_flag != 1,
          h264_void_result, SZ_H264_INVALID_SYNTAX);

      SZ_CHECK((pps->weighted_pred_flag != 0 && pps->weighted_bipred_idc != 0)
                   || pps->entropy_coding_mode_flag != 0 || pps->num_slice_groups_minus1 > 7,
          h264_void_result, SZ_H264_INVALID_SYNTAX);

      /* (todo): The syntax elements transform_8x8_mode_flag, pic_scaling_matrix_present_flag, and
    second_chroma_qp_index_offset shall not be present in picture parameter sets. */

      /* (note): I am skipping The syntax element level_prefix shall not be greater than 15 (when present). check */

      break;

    case H264_PROFILE_MAIN:
      SZ_CHECK(slice_type != H264_SLICE_I && slice_type != H264_SLICE_P && slice_type != H264_SLICE_B,
          h264_void_result, SZ_H264_INVALID_SYNTAX);

      SZ_CHECK(nal_unit_type != H264_NAL_SLICE && nal_unit_type != H264_NAL_IDR, h264_void_result,
          SZ_H264_ERR_BAD_NAL);

      /* (todo): Arbitrary slice order is not allowed. */

      /* (todo): The syntax elements chroma_format_idc, bit_depth_luma_minus8, bit_depth_chroma_minus8,
    qpprime_y_zero_transform_bypass_flag, and seq_scaling_matrix_present_flag shall not be present in sequence
    parameter sets. */

      SZ_CHECK(pps->num_slice_groups_minus1 != 0 || pps->redundant_pic_cnt_present_flag != 0,
          h264_void_result, SZ_H264_INVALID_SYNTAX);

      /* (todo): The syntax elements transform_8x8_mode_flag, pic_scaling_matrix_present_flag, and
    second_chroma_qp_index_offset shall not be present in picture parameter sets. */

      /* (todo): The syntax element level_prefix shall not be greater than 15 (when present). */

      break;

    case H264_PROFILE_HIGH:
      SZ_CHECK(slice_type != H264_SLICE_I && slice_type != H264_SLICE_P && slice_type != H264_SLICE_B,
          h264_void_result, SZ_H264_INVALID_SYNTAX);

      SZ_CHECK(nal_unit_type != H264_NAL_SLICE && nal_unit_type != H264_NAL_IDR, h264_void_result,
          SZ_H264_ERR_BAD_NAL);

      SZ_CHECK(pps->num_slice_groups_minus1 != 0 || pps->redundant_pic_cnt_present_flag != 0,
          h264_void_result, SZ_H264_INVALID_SYNTAX);

      SZ_CHECK(sps->chroma_format_idc > 1 || sps->bit_depth_luma_minus8 != 0
                   || sps->bit_depth_chroma_minus8 != 0 || sps->qpprime_y_zero_transform_bypass_flag != 0,
          h264_void_result, SZ_H264_INVALID_SYNTAX);

      break;

    case H264_PROFILE_EXTENDED:
      SZ_CHECK(sps->direct_8x8_inference_flag != 1, h264_void_result, SZ_H264_INVALID_SYNTAX);

      /* (todo): The syntax elements chroma_format_idc, bit_depth_luma_minus8, bit_depth_chroma_minus8,
    qpprime_y_zero_transform_bypass_flag, and seq_scaling_matrix_present_flag shall not be present in sequence
    parameter sets */

      SZ_CHECK(pps->entropy_coding_mode_flag != 0 || pps->num_slice_groups_minus1 > 7,
          h264_void_result, SZ_H264_INVALID_SYNTAX);

      break;

    default:
      break;
  }

  return sz_ok(h264_void_result, {});
}

static void h264_vui_dump(const struct h264_vui* vui)
{
  printf("========== H264 VUI ==========\n");

  printf("video_full_range_flag: %u\n", vui->video_full_range_flag);
  printf("colour_primaries: %u\n", vui->colour_primaries);
  printf("transfer_characteristics: %u\n", vui->transfer_characteristics);
  printf("matrix_coefficients: %u\n", vui->matrix_coefficients);

  printf("max_num_reorder_frames: %u\n", vui->max_num_reorder_frames);
  printf("max_dec_frame_buffering: %u\n", vui->max_dec_frame_buffering);
}

static void h264_sps_dump(const struct h264_sequence_parameter_set* sps)
{
  printf("========== H264 SPS ==========\n");

  printf("profile_idc: %u\n", sps->profile_idc);
  printf("constraint_set_flags: 0x%02X\n", sps->constraint_set_flags);
  printf("level_idc: %u\n", sps->level_idc);

  printf("seq_parameter_set_id: %u\n", sps->seq_parameter_set_id);

  printf("chroma_format_idc: %u\n", sps->chroma_format_idc);
  printf("separate_colour_plane_flag: %u\n", sps->separate_colour_plane_flag);

  printf("bit_depth_luma_minus8: %u\n", sps->bit_depth_luma_minus8);
  printf("bit_depth_chroma_minus8: %u\n", sps->bit_depth_chroma_minus8);

  printf("qpprime_y_zero_transform_bypass_flag: %u\n", sps->qpprime_y_zero_transform_bypass_flag);

  printf("seq_scaling_matrix_present_flag: %u\n", sps->seq_scaling_matrix_present_flag);

  for(int i = 0; i < 12; ++i)
  {
    printf("seq_scaling_list_present_flag[%d]: %u\n", i, sps->seq_scaling_list_present_flag[i]);
  }

  printf("log2_max_frame_num_minus4: %u\n", sps->log2_max_frame_num_minus4);
  printf("pic_order_cnt_type: %u\n", sps->pic_order_cnt_type);
  printf("log2_max_pic_order_cnt_lsb_minus4: %u\n", sps->log2_max_pic_order_cnt_lsb_minus4);

  printf("delta_pic_order_always_zero_flag: %u\n", sps->delta_pic_order_always_zero_flag);

  printf("offset_for_non_ref_pic: %d\n", sps->offset_for_non_ref_pic);
  printf("offset_for_top_to_bottom_field: %d\n", sps->offset_for_top_to_bottom_field);

  printf("num_ref_frames_in_pic_order_cnt_cycle: %u\n", sps->num_ref_frames_in_pic_order_cnt_cycle);

  for(u32 i = 0; i < sps->num_ref_frames_in_pic_order_cnt_cycle && i < 256; ++i)
  {
    printf("offset_for_ref_frame[%u]: %d\n", i, sps->offset_for_ref_frame[i]);
  }

  printf("max_num_ref_frames: %u\n", sps->max_num_ref_frames);
  printf("gaps_in_frame_num_value_allowed_flag: %u\n", sps->gaps_in_frame_num_value_allowed_flag);

  printf("pic_width_in_mbs_minus1: %u\n", sps->pic_width_in_mbs_minus1);
  printf("pic_height_in_map_units_minus1: %u\n", sps->pic_height_in_map_units_minus1);

  printf("frame_mbs_only_flag: %u\n", sps->frame_mbs_only_flag);
  printf("mb_adaptive_frame_field_flag: %u\n", sps->mb_adaptive_frame_field_flag);
  printf("direct_8x8_inference_flag: %u\n", sps->direct_8x8_inference_flag);

  printf("frame_cropping_flag: %u\n", sps->frame_cropping_flag);
  printf("frame_crop_left_offset: %u\n", sps->frame_crop_left_offset);
  printf("frame_crop_right_offset: %u\n", sps->frame_crop_right_offset);
  printf("frame_crop_top_offset: %u\n", sps->frame_crop_top_offset);
  printf("frame_crop_bottom_offset: %u\n", sps->frame_crop_bottom_offset);

  printf("vui_parameters_present_flag: %u\n", sps->vui_parameters_present_flag);
  printf("vui_present: %u\n", sps->vui_present);

  if(sps->vui_present)
    h264_vui_dump(&sps->vui);

  printf("==============================\n");
}

static inline void h264_pps_dump(const struct h264_picture_parameter_set* pps)
{
  printf("========== H264 PPS ==========\n");

  printf("pic_parameter_set_id: %u\n", pps->pic_parameter_set_id);
  printf("seq_parameter_set_id: %u\n", pps->seq_parameter_set_id);

  printf("entropy_coding_mode_flag: %u\n", pps->entropy_coding_mode_flag);
  printf("bottom_field_pic_order_in_frame_present_flag: %u\n", pps->bottom_field_pic_order_in_frame_present_flag);

  printf("num_slice_groups_minus1: %u\n", pps->num_slice_groups_minus1);
  printf("pic_size_in_map_units_minus1: %u\n", pps->pic_size_in_map_units_minus1);

  printf("num_ref_idx_l0_default_active_minus1: %u\n", pps->num_ref_idx_l0_default_active_minus1);
  printf("num_ref_idx_l1_default_active_minus1: %u\n", pps->num_ref_idx_l1_default_active_minus1);

  printf("weighted_pred_flag: %u\n", pps->weighted_pred_flag);
  printf("weighted_bipred_idc: %u\n", pps->weighted_bipred_idc);

  printf("pic_init_qp_minus26: %d\n", pps->pic_init_qp_minus26);
  printf("pic_init_qs_minus26: %d\n", pps->pic_init_qs_minus26);
  printf("chroma_qp_index_offset: %d\n", pps->chroma_qp_index_offset);

  printf("deblocking_filter_control_present_flag: %u\n", pps->deblocking_filter_control_present_flag);

  printf("constrained_intra_pred_flag: %u\n", pps->constrained_intra_pred_flag);
  printf("redundant_pic_cnt_present_flag: %u\n", pps->redundant_pic_cnt_present_flag);

  printf("transform_8x8_mode_flag: %u\n", pps->transform_8x8_mode_flag);
  printf("second_chroma_qp_index_offset: %d\n", pps->second_chroma_qp_index_offset);

  for(int i = 0; i < 12; ++i)
  {
    printf("pic_scaling_list_present_flag[%d]: %u\n", i, pps->pic_scaling_list_present_flag[i]);
  }

  for(int i = 0; i < 6; ++i)
  {
    if(!pps->pic_scaling_list_present_flag[i])
      continue;

    printf("use_default_scaling_matrix_4x4_flag[%d]: %u\n", i, pps->use_default_scaling_matrix_4x4_flag[i]);

    printf("scaling_list4x4[%d]:\n", i);

    for(int j = 0; j < 16; ++j)
    {
      printf("%3u ", pps->scaling_list4x4[i][j]);

      if((j + 1) % 4 == 0)
        printf("\n");
    }
  }

  for(int i = 0; i < 6; ++i)
  {
    if(!pps->pic_scaling_list_present_flag[i + 6])
      continue;

    printf("use_default_scaling_matrix_8x8_flag[%d]: %u\n", i, pps->use_default_scaling_matrix_8x8_flag[i]);

    printf("scaling_list8x8[%d]:\n", i);

    for(int j = 0; j < 64; ++j)
    {
      printf("%3u ", pps->scaling_list8x8[i][j]);

      if((j + 1) % 8 == 0)
        printf("\n");
    }
  }

  printf("==============================\n");
}

static inline void h264_slice_header_dump(const struct h264_slice_header* slice_hdr)
{
  printf("\n========== H264 Slice Header ==========\n");

#define DUMP_U(field) printf("  %-40s : %u\n", #field, (unsigned)slice_hdr->field)
#define DUMP_I(field) printf("  %-40s : %d\n", #field, (int)slice_hdr->field)

  DUMP_U(first_mb_in_slice);
  DUMP_U(slice_type);
  DUMP_U(pic_parameter_set_id);
  DUMP_U(color_plane_id);
  DUMP_U(frame_num);
  DUMP_U(field_pic_flag);
  DUMP_U(bottom_field_flag);
  DUMP_U(idr_pic_id);
  DUMP_U(pic_order_cnt_lsb);
  DUMP_I(delta_pic_order_cnt_bottom);

  printf("  %-40s : [%d, %d]\n", "delta_pic_order_cnt", slice_hdr->delta_pic_order_cnt[0],
      slice_hdr->delta_pic_order_cnt[1]);

  DUMP_U(redundant_pic_cnt);
  DUMP_U(direct_spatial_mv_pred_flag);
  DUMP_U(num_ref_idx_active_override_flag);
  DUMP_U(num_ref_idx_l0_active_minus1);
  DUMP_U(num_ref_idx_l1_active_minus1);
  DUMP_U(cabac_init_idc);
  DUMP_I(slice_qp_delta);
  DUMP_U(sp_for_switch_flag);
  DUMP_I(slice_qs_delta);
  DUMP_U(disable_deblocking_filter_idc);
  DUMP_I(slice_alpha_c0_offset_div2);
  DUMP_I(slice_beta_offset_div2);
  DUMP_U(slice_group_change_cycle);
  DUMP_U(ref_pic_list_modification_flag_l0);
  DUMP_U(ref_pic_list_modification_flag_l1);
  DUMP_U(modification_of_pic_nums_idc);

#undef DUMP_U
#undef DUMP_I

  /* Prediction weight table */
  const struct h264_pred_weight_table* const wt = &slice_hdr->pred_weight_table;

  printf("\n---------- Prediction Weight Table ----------\n");

  printf("  %-40s : %u\n", "luma_log2_weight_denom", wt->luma_log2_weight_denom);

  printf("  %-40s : %u\n", "chroma_log2_weight_denom", wt->chroma_log2_weight_denom);

#define DUMP_WEIGHT_LIST(list)                                                                     \
  do                                                                                               \
  {                                                                                                \
    printf("\n  Reference picture list " #list "\n");                                              \
    for(u32 i = 0; i <= slice_hdr->num_ref_idx_##list##_active_minus1; ++i)                        \
    {                                                                                              \
      printf("    Reference [%u]\n", i);                                                           \
      printf("      luma_weight_flag   : %u\n", wt->luma_weight_##list##_flag[i]);                 \
      printf("      luma_weight        : %d\n", wt->luma_weight_##list[i]);                        \
      printf("      luma_offset        : %d\n", wt->luma_offset_##list[i]);                        \
      printf("      chroma_weight_flag : %u\n", wt->chroma_weight_##list##_flag[i]);               \
      printf("      chroma_weight      : [%d, %d]\n", wt->chroma_weight_##list[i][0],              \
          wt->chroma_weight_##list[i][1]);                                                         \
      printf("      chroma_offset      : [%d, %d]\n", wt->chroma_offset_##list[i][0],              \
          wt->chroma_offset_##list[i][1]);                                                         \
    }                                                                                              \
  } while(0)

  const u32 slice_type = slice_hdr->slice_type % 5;

  if(slice_type == 0 || slice_type == 1 || slice_type == 3)
    DUMP_WEIGHT_LIST(l0);

  if(slice_type == 1)
    DUMP_WEIGHT_LIST(l1);

#undef DUMP_WEIGHT_LIST

  /* Decoded reference picture marking */
  const struct h264_dec_ref_pic_marking* const marking = &slice_hdr->dec_ref_pic_marking;

  printf("\n---------- Decoded Reference Picture Marking ----------\n");

  printf("  %-40s : %u\n", "mmco_count", marking->mmco_count);

  for(u32 i = 0; i < marking->mmco_count; ++i)
  {
    const h264_mmco* const mmco = &marking->mmco[i];
    const u32              op   = mmco->memory_management_control_operation;

    printf("\n  MMCO [%u]\n", i);
    printf("    %-38s : %u\n", "memory_management_control_operation", op);

    if(op == 1 || op == 3)
      printf("    %-38s : %u\n", "difference_of_pic_nums_minus1", mmco->difference_of_pic_nums_minus1);

    if(op == 2)
      printf("    %-38s : %u\n", "long_term_pic_num", mmco->long_term_pic_num);

    if(op == 3 || op == 6)
      printf("    %-38s : %u\n", "long_term_frame_idx", mmco->long_term_frame_idx);

    if(op == 4)
      printf("    %-38s : %u\n", "max_long_term_frame_idx_plus1", mmco->max_long_term_frame_idx_plus1);
  }

  printf("\n===============================================\n");
}


[[clang::unavailable("WIP")]] static inline void nal_to_rbsp_avx2(u8* dst, const u8* src, usize len)
{
  // somewhere in the src there is a pattern 00 00 03 0x
  // i have to find that and remove it, it follows after two zeros as you can see
  // examples:
  // RBSP:  00 00 01
  // EBSP:  00 00 03 01
  // RBSP:  00 00 00
  // EBSP:  00 00 03 00
  // condition curr = 0x03, prev_1 = 0x00, prev_2 = 0x00, curr+1 <= 0x03
  // what is my job ?
  // find the pattern 00 00 and if there is 03 after that strip that
  // and copy it to src and return
  // but i wanna do it using avx2
  // so its like this
  // compare current against 0x03   -> mask a
  // compare prev_1 against 0x00    -> mask b
  // compare prev_2 against 0x00    -> mask c

  // (todo): what if src len < 32
  // loads src into 256-bits ymm register unaligned
  // (todo): see if we can use aligned by first checking src % 32 == 0 since avx2 needs 32-byte
  // alignment
  __m256i src_v = _mm256_loadu_si256((const __m256i*)src);
  // Broadcast 8-bit integer 0x03 to all elements of output
  // compares src_v and 0x03 for equality
  __m256i cmp = _mm256_cmpeq_epi8(src_v, _mm256_set1_epi8(0x03));
  // 0xFF corresponding byte matched, 0x00 corresponding byte didn't matched
  u32 m03 = (u32)_mm256_movemask_epi8(cmp);
  // set all bits in ymm register to 0
  // compares src_v and 0x00 for equality
  // _mm256_movemask_epi8 extracts the MSB bit 7 of each byte in 256-bit vector and
  // pack the bits into u32 are we not lossing the info ? no becpicturese when compare success
  // it stores FF which is 0b11111111 in binary and if compare fails it stores 0b00000000
  // so every success byte MSB will be 1
  u32 mz = (u32)_mm256_movemask_epi8(_mm256_cmpeq_epi8(src_v, _mm256_setzero_si256()));
  // src[i] == 00 AND src[i + 1] == 00 AND src[i + 2] == 03
  u32 candidates = mz & (mz >> 1) & (m03 >> 2);

  // why 0xFC becpicturese we wanna compare our src_v with <= 0x03 and there is one pattern
  // for byte 00 to 03 upper 6-bits are set to 0 for 04 bit 6 is set to 1
  // and 0xFC in binary is 11111100 so if we AND a byte with 0xFC this will happen
  // 0x00 & 0xFC = 00, 0x01 & 0xFC = 00, 0x02 & 0xFC = 0x00, 0x03 & 0xFC = 00, 0x04 & 0xFC = 0x04
  // becpicturese as we know AND needs 1, 1 in both value to produce 1
  // gt3 contains 0x00 if original byte was <= 0x03
  // A nonzero value if origninal byte was > 0x03
  __m256i gt3 = _mm256_and_si256(src_v, _mm256_set1_epi8(0xFC));
  // compare each byte in in gt3 against zero the result will be
  // if original byte <= 0x03 => 0xFF
  // if original byte > 0x03  => 0x00
  __m256i gt3_cmp = _mm256_cmpeq_epi8(gt3, _mm256_setzero_si256());
  // 1 if src[i] <= 0x03, 0 if src[i] > 0x03
  u32 mle3 = (u32)_mm256_movemask_epi8(gt3_cmp);

  u32 valid = candidates & (mle3 >> 3);
  // actual bytes to remove
  u32 remove_mask = valid << 2;

  u32 keep_mask = ~remove_mask;
  // casting u32 to u16 discards upper 16 bits so we don't need mask
  u16 keep_lo = (u16)keep_mask;
  // same here we shift by 16 so bit 31 becomes bit 16 and cast to u16 to keep lower 16-bits
  u16 keep_hi = (u16)(keep_mask >> 16);

  u8 arr[32];
  // why 0x80 becpicturese when VPSHUFB encounters a control byte with bit 7 set, it writes
  // ox00 into corresponding destination byte we need this for remaining uninitialized
  // elements of arr
  __builtin_memset(arr, 0x80, sizeof arr);

  u32 n_lo = 0;
  u32 n_hi = 0;

  while(keep_lo != 0)
  {
    u32 i       = stdc_trailing_zeros(keep_lo);
    arr[n_lo++] = (u8)i;
    // clears the lowest set bit
    keep_lo &= (keep_lo - 1);
  }

  while(keep_hi != 0)
  {
    u32 i            = stdc_trailing_zeros(keep_hi);
    arr[16 + n_hi++] = (u8)i;
    // clears the lowest set bit
    keep_hi &= (keep_hi - 1);
  }

  __m256i control_v   = _mm256_loadu_si256((const __m256i*)arr);
  __m256i compacted_v = _mm256_shuffle_epi8(src_v, control_v);

  __m128i lo = _mm256_castsi256_si128(compacted_v);
  __m128i hi = _mm256_extracti128_si256(compacted_v, 1);

  _mm_storeu_si128((__m128i_u*)dst, lo);
  _mm_storeu_si128((__m128i_u*)((dst + n_lo)), hi);

  src += 32;
  dst += n_lo + n_hi;
}

static inline bool more_rbsp_data(const bitreader* br)
{
  /*
     - If there is no more data in the RBSP, the return value of more_rbsp_data( ) is equal to
       FALSE.
     - Otherwise, the RBSP data is searched for the last (least significant, right-most) bit equal
     to 1 that is present in the RBSP. Given the position of this bit, which is the first bit
     (rbsp_stop_one_bit) of the rbsp_trailing_bits( ) syntax structure, the following applies:

     - If there is more data in an RBSP before the rbsp_trailing_bits( ) syntax structure, the
     return value of more_rbsp_data( ) is equal to TRUE.

     - Otherwise, the return value of more_rbsp_data( ) is equal to FALSE.
     */

  if(unlikely(br->size_bits < 8 || (br->size_bits & 7) != 0))
    return false;

  const usize    last = (br->size_bits >> 3) - 1;
  const unsigned byte = br->data[last];

  if(unlikely(byte == 0))
    return false;

  unsigned zeros = __builtin_ctz(byte);
  return br->pos < br->size_bits - zeros - 1;
}

sz_no_discard h264_pps_result h264_parse_pps(sz_span data,
    const struct h264_sequence_parameter_set         sps_table[H264_MAX_SPS_COUNT])
{
  struct h264_picture_parameter_set pps = {};

  u8 rbsp_data[data.len + 7] = {};

  usize rbsp_len = nal_to_rbsp_scalar(rbsp_data, data.ptr, data.len);

  SZ_CHECK(rbsp_len == 0, h264_pps_result, SZ_H264_INTERNAL_ERROR); /* (todo): add nal_to_rbsp error */

  bitreader br;
  br_init(&br, rbsp_data, rbsp_len);

#define ue_s() read_ue_s(&br)
#define se_s() read_se_s(&br)
#define u_s(n) read_u(&br, n)

  pps.pic_parameter_set_id = ue_s();
  pps.seq_parameter_set_id = ue_s();

  SZ_CHECK(pps.pic_parameter_set_id > 255 || pps.seq_parameter_set_id > 31, h264_pps_result, SZ_H264_INVALID_SYNTAX);

  pps.entropy_coding_mode_flag                     = u_s(1);
  pps.bottom_field_pic_order_in_frame_present_flag = u_s(1);
  pps.num_slice_groups_minus1                      = ue_s();

  // we don't support FMO
  SZ_CHECK(pps.num_slice_groups_minus1 != 0, h264_pps_result, SZ_H264_UNSUPPORTED_FMO);

  const struct h264_sequence_parameter_set* sps = &sps_table[pps.seq_parameter_set_id];

  pps.num_ref_idx_l0_default_active_minus1 = ue_s();
  pps.num_ref_idx_l1_default_active_minus1 = ue_s();

  SZ_CHECK(pps.num_ref_idx_l0_default_active_minus1 > 31 || pps.num_ref_idx_l1_default_active_minus1 > 31,
      h264_pps_result, SZ_H264_INVALID_SYNTAX);

  pps.weighted_pred_flag = u_s(1);

  pps.weighted_bipred_idc = u_s(2);
  SZ_CHECK(pps.weighted_bipred_idc > 2, h264_pps_result, SZ_H264_INVALID_SYNTAX);

  pps.pic_init_qp_minus26 = se_s();

  SZ_CHECK(pps.pic_init_qp_minus26 < -(26 + sps->qp_bd_offset_y) || pps.pic_init_qp_minus26 > 25,
      h264_pps_result, SZ_H264_ERR_OUT_OF_RANGE);

  pps.pic_init_qs_minus26 = se_s();

  SZ_CHECK(pps.pic_init_qs_minus26 < -26 || pps.pic_init_qs_minus26 > 25, h264_pps_result, SZ_H264_ERR_OUT_OF_RANGE);

  pps.chroma_qp_index_offset = se_s();

  SZ_CHECK(pps.chroma_qp_index_offset < -12 || pps.chroma_qp_index_offset > 12, h264_pps_result,
      SZ_H264_ERR_OUT_OF_RANGE);

  pps.deblocking_filter_control_present_flag = u_s(1);
  pps.constrained_intra_pred_flag            = u_s(1);
  pps.redundant_pic_cnt_present_flag         = u_s(1);

  if(more_rbsp_data(&br))
  {
    pps.transform_8x8_mode_flag         = u_s(1);
    pps.pic_scaling_matrix_present_flag = u_s(1);

    if(pps.pic_scaling_matrix_present_flag)
    {
      for(usize i = 0; i < 6 + ((sps->chroma_format_idc != 3) ? 2 : 6) * pps.transform_8x8_mode_flag; i++)
      {
        pps.pic_scaling_list_present_flag[i] = u_s(1);

        if(pps.pic_scaling_list_present_flag[i])
        {
          if(i < 6)
            pps.use_default_scaling_matrix_4x4_flag[i] = scaling_list(&br, pps.scaling_list4x4[i], 16);
          else
            pps.use_default_scaling_matrix_8x8_flag[i - 6] =
                scaling_list(&br, pps.scaling_list8x8[i - 6], 64);
        }  // <- if pps.pic_scaling_list_present_flag[i]
      }  // <- for loop
    }  // <- if pps.pic_scaling_matrix_present_flag

    pps.second_chroma_qp_index_offset = se_s();

    SZ_CHECK(pps.second_chroma_qp_index_offset < -12 || pps.second_chroma_qp_index_offset > 12,
        h264_pps_result, SZ_H264_ERR_OUT_OF_RANGE);

    pps.second_chroma_qp_index_offset = pps.chroma_qp_index_offset;
  }  // <- more_rbsp_data(&br)

  //(todo): rbsp_trailing_bits()

  SZ_CHECK(br.err, h264_pps_result, SZ_H264_ERR_TRUNCATED);

#undef ue_s
#undef se_s
#undef u_s

  return sz_ok(h264_pps_result, pps);
}

static inline h264_void_result ref_pic_list_mvc_modification(bitreader* br, struct h264_slice_header* slice_hdr)
{
#define ue_s() read_ue_s(br)
#define u_s(n) read_u(br, n)

  if(slice_hdr->slice_type % 5 != 2 && slice_hdr->slice_type % 5 != 4)
  {
    slice_hdr->ref_pic_list_modification_flag_l0 = u_s(1);
    if(slice_hdr->ref_pic_list_modification_flag_l0)
    {
      while((slice_hdr->modification_of_pic_nums_idc = ue_s()) != 3)
      {
        /* just advancing the cursor I do not need this for vulkan video
           (notes): refer to ref_pic_list_mvc_modification in Annex G when I need this
        */
        switch(slice_hdr->modification_of_pic_nums_idc)
        {
          case 0:
          case 1:
          case 2:
          case 4:
          case 5:
            /* (todo): store abs_diff_view_idx_minus1 if we support MVC in future */
            (void)ue_s();
            break;

          default:
            return sz_err(h264_void_result, SZ_H264_INVALID_SYNTAX);
        }
      } /* <- while loop */
    } /* <- if (ref_pic_list_modification_flag_l0) */
  } /* <- if slice_type... */

  if(slice_hdr->slice_type % 5 == 1)
  {
    slice_hdr->ref_pic_list_modification_flag_l1 = u_s(1);

    if(slice_hdr->ref_pic_list_modification_flag_l1)
    {
      while((slice_hdr->modification_of_pic_nums_idc = ue_s()) != 3)
      {
        switch(slice_hdr->modification_of_pic_nums_idc)
        {
          case 0:
          case 1:
          case 2:
          case 4:
          case 5:
            (void)ue_s();
            break;

          default:
            return sz_err(h264_void_result, SZ_H264_INVALID_SYNTAX);
        }
      }
    }
  }

#undef ue_s
#undef u_s

  return sz_ok(h264_void_result, {});
}

static inline h264_void_result ref_pic_list_modification(bitreader* br, struct h264_slice_header* slice_hdr)
{
#define ue_s() read_ue_s(br)
#define u_s(n) read_u(br, n)

  if(slice_hdr->slice_type % 5 != 2 && slice_hdr->slice_type % 5 != 4)
  {
    slice_hdr->ref_pic_list_modification_flag_l0 = u_s(1);
    SZ_CHECK(br->err, h264_void_result, SZ_H264_ERR_TRUNCATED);

    if(slice_hdr->ref_pic_list_modification_flag_l0)
    {
      for(u32 n = 0;; n++)
      {
        slice_hdr->modification_of_pic_nums_idc = ue_s();
        SZ_CHECK(br->err, h264_void_result, SZ_H264_ERR_TRUNCATED);

        if(slice_hdr->modification_of_pic_nums_idc == 3)
          break;

        /* each entry is one more ref index; the spec caps it at 32 */
        SZ_CHECK(n >= 32, h264_void_result, SZ_H264_INVALID_SYNTAX);

        switch(slice_hdr->modification_of_pic_nums_idc)
        {
          case 0:
          case 1:
          case 2:
            (void)ue_s();
            SZ_CHECK(br->err, h264_void_result, SZ_H264_ERR_TRUNCATED);
            break;

          default:
            return sz_err(h264_void_result, SZ_H264_INVALID_SYNTAX);
        }
      }
    }
  }

  if(slice_hdr->slice_type % 5 == 1)
  {
    slice_hdr->ref_pic_list_modification_flag_l1 = u_s(1);
    SZ_CHECK(br->err, h264_void_result, SZ_H264_ERR_TRUNCATED);

    if(slice_hdr->ref_pic_list_modification_flag_l1)
    {
      for(u32 n = 0;; n++)
      {
        slice_hdr->modification_of_pic_nums_idc = ue_s();
        SZ_CHECK(br->err, h264_void_result, SZ_H264_ERR_TRUNCATED);

        if(slice_hdr->modification_of_pic_nums_idc == 3)
          break;

        SZ_CHECK(n >= 32, h264_void_result, SZ_H264_INVALID_SYNTAX);

        switch(slice_hdr->modification_of_pic_nums_idc)
        {
          case 0:
          case 1:
          case 2:
            (void)ue_s();
            SZ_CHECK(br->err, h264_void_result, SZ_H264_ERR_TRUNCATED);
            break;

          default:
            return sz_err(h264_void_result, SZ_H264_INVALID_SYNTAX);
        }
      }
    }
  }

#undef ue_s
#undef u_s

  return sz_ok(h264_void_result, {});
}

sz_no_discard static inline h264_void_result pred_weight_table(bitreader* br,
    const struct h264_sequence_parameter_set*                             sps,
    struct h264_slice_header*                                             slice_hdr)
{
#define ue_s() read_ue_s(br)
#define se_s() read_se_s(br)
#define u_s(n) read_u(br, n)

  struct h264_pred_weight_table* const weight_table = &slice_hdr->pred_weight_table;
  weight_table->luma_log2_weight_denom              = ue_s();

  SZ_CHECK(weight_table->luma_log2_weight_denom < 0 || weight_table->luma_log2_weight_denom > 7,
      h264_void_result, SZ_H264_ERR_OUT_OF_RANGE);

  const u8 chroma_array_type = sps->separate_colour_plane_flag ? 0 : sps->chroma_format_idc;

  if(chroma_array_type != 0)
  {
    weight_table->chroma_log2_weight_denom = ue_s();

    SZ_CHECK(weight_table->chroma_log2_weight_denom < 0 || weight_table->chroma_log2_weight_denom > 7,
        h264_void_result, SZ_H264_ERR_OUT_OF_RANGE);
  }

  for(u32 i = 0; i <= slice_hdr->num_ref_idx_l0_active_minus1; ++i)
  {
    weight_table->luma_weight_l0_flag[i] = u_s(1);
    if(weight_table->luma_weight_l0_flag[i])
    {
      weight_table->luma_weight_l0[i] = se_s();
      weight_table->luma_offset_l0[i] = se_s();

      SZ_CHECK(weight_table->luma_weight_l0[i] < -128 || weight_table->luma_weight_l0[i] > 127
                   || weight_table->luma_offset_l0[i] < -128 || weight_table->luma_offset_l0[i] > 127,
          h264_void_result, SZ_H264_ERR_OUT_OF_RANGE);
    }
    else
    {
      weight_table->luma_weight_l0[i] = (1 << weight_table->luma_log2_weight_denom);
      weight_table->luma_offset_l0[i] = 0;
    }

    if(chroma_array_type != 0)
    {
      weight_table->chroma_weight_l0_flag[i] = u_s(1);
      if(weight_table->chroma_weight_l0_flag[i])
      {
        for(u8 j = 0; j < 2; ++j)
        {
          weight_table->chroma_weight_l0[i][j] = se_s();
          weight_table->chroma_offset_l0[i][j] = se_s();

          SZ_CHECK(weight_table->chroma_weight_l0[i][j] < -128 || weight_table->chroma_weight_l0[i][j] > 127
                       || weight_table->chroma_offset_l0[i][j] < -128
                       || weight_table->chroma_offset_l0[i][j] > 127,
              h264_void_result, SZ_H264_ERR_OUT_OF_RANGE);
        }
      }
      else
      {
        for(u8 j = 0; j < 2; ++j)
        {
          weight_table->chroma_weight_l0[i][j] = 1 << weight_table->chroma_log2_weight_denom;

          weight_table->chroma_offset_l0[i][j] = 0;
        } /* <- for (u8 j = 0) */
      } /* else */
    } /* <- if chroma_array_type */
  } /* <- for loop */

  if(slice_hdr->slice_type % 5 == 1)
  {
    for(u32 i = 0; i <= slice_hdr->num_ref_idx_l1_active_minus1; ++i)
    {
      weight_table->luma_weight_l1_flag[i] = u_s(1);

      if(weight_table->luma_weight_l1_flag[i])
      {
        weight_table->luma_weight_l1[i] = se_s();
        weight_table->luma_offset_l1[i] = se_s();

        SZ_CHECK(weight_table->luma_weight_l1[i] < -128 || weight_table->luma_weight_l1[i] > 127
                     || weight_table->luma_offset_l1[i] < -128 || weight_table->luma_offset_l1[i] > 127,
            h264_void_result, SZ_H264_ERR_OUT_OF_RANGE);
      }
      else
      {
        weight_table->luma_weight_l1[i] = 1 << weight_table->luma_log2_weight_denom;

        weight_table->luma_offset_l1[i] = 0;
      }

      if(chroma_array_type != 0)
      {
        weight_table->chroma_weight_l1_flag[i] = u_s(1);

        if(weight_table->chroma_weight_l1_flag[i])
        {
          for(u8 j = 0; j < 2; ++j)
          {
            weight_table->chroma_weight_l1[i][j] = se_s();
            weight_table->chroma_offset_l1[i][j] = se_s();

            SZ_CHECK(weight_table->chroma_weight_l1[i][j] < -128 || weight_table->chroma_weight_l1[i][j] > 127
                         || weight_table->chroma_offset_l1[i][j] < -128
                         || weight_table->chroma_offset_l1[i][j] > 127,
                h264_void_result, SZ_H264_ERR_OUT_OF_RANGE);
          }
        }
        else
        {
          for(u8 j = 0; j < 2; ++j)
          {
            weight_table->chroma_weight_l1[i][j] = 1 << weight_table->chroma_log2_weight_denom;

            weight_table->chroma_offset_l1[i][j] = 0;
          }
        }
      }
    }
  }

#undef ue_s
#undef se_s
#undef u_s

  return sz_ok(h264_void_result, {});
}

sz_no_discard static inline h264_void_result dec_ref_pic_marking(bitreader* br,
    const u8                                                                idr_pic_flag,
    const struct h264_sequence_parameter_set*                               sps,
    struct h264_slice_header*                                               slice_hdr)
{
#define ue_s() read_ue_s(br)
#define u_s(n) read_u(br, n)

  struct h264_dec_ref_pic_marking* const pic_marking = &slice_hdr->dec_ref_pic_marking;

  if(idr_pic_flag)
  {
    pic_marking->no_output_of_prior_pics_flag = u_s(1);
    pic_marking->long_term_reference_flag     = u_s(1);

    SZ_CHECK(sps->max_num_ref_frames == 0 && pic_marking->long_term_reference_flag != 0,
        h264_void_result, SZ_H264_INVALID_SYNTAX);
  }
  else
  {
    pic_marking->adaptive_ref_pic_marking_mode_flag = u_s(1);

    if(pic_marking->adaptive_ref_pic_marking_mode_flag)
    {
      pic_marking->mmco_count = 0;
      u32 op;

      constexpr usize H264_MMCO_CURRENT_TO_LONG = 6;

      while((op = ue_s()) != 0)
      {
        SZ_CHECK(op > H264_MMCO_CURRENT_TO_LONG, h264_void_result, SZ_H264_INVALID_SYNTAX);
        SZ_CHECK(pic_marking->mmco_count >= H264_MAX_MMCO_COUNT, h264_void_result, SZ_H264_ERR_OUT_OF_RANGE);

        h264_mmco* const mmco = &pic_marking->mmco[pic_marking->mmco_count];

        mmco->memory_management_control_operation = op;

        if(mmco->memory_management_control_operation == 1 || mmco->memory_management_control_operation == 3)
          mmco->difference_of_pic_nums_minus1 = ue_s();

        if(mmco->memory_management_control_operation == 5)
          slice_hdr->has_mmco5 = true;

        if(mmco->memory_management_control_operation == 2)
          mmco->long_term_pic_num = ue_s();

        /* (todo): When the associated memory_management_control_operation is processed by the decoding
        process, the value of long_term_frame_idx shall be in the range of 0 to MaxLongTermFrameIdx, inclusive. */
        if(mmco->memory_management_control_operation == 3 || mmco->memory_management_control_operation == 6)
          mmco->long_term_frame_idx = ue_s();

        if(mmco->memory_management_control_operation == 4)
        {
          mmco->max_long_term_frame_idx_plus1 = ue_s();

          SZ_CHECK(mmco->max_long_term_frame_idx_plus1 < 0
                       || mmco->max_long_term_frame_idx_plus1 > sps->max_num_ref_frames,
              h264_void_result, SZ_H264_ERR_OUT_OF_RANGE);
        }

        ++pic_marking->mmco_count;
      }
    }
  }

#undef ue_s
#undef u_s

  return sz_ok(h264_void_result, {});
}

sz_no_discard h264_void_result h264_parse_slice_header(sz_span data,
    struct h264_decoder*                                       decoder,
    const u8                                                   nal_unit_type,
    const u8                                                   nal_ref_idc,
    struct h264_slice_header*                                  out)
{
  /* (todo): stop doing this find what is maximum length can a header have
   and convert only that portion
*/
  u8          rbsp_data[data.len + 7] = {};
  const usize rbsp_len                = nal_to_rbsp_scalar(rbsp_data, data.ptr, data.len);

  SZ_CHECK(rbsp_len == 0, h264_void_result, SZ_H264_INTERNAL_ERROR);

  sz_span rbsp = sz_span_make(rbsp_data, rbsp_len);


  bitreader br;
  br_init(&br, rbsp.ptr, rbsp.len);

#define ue_s() read_ue_s(&br)
#define se_s() read_se_s(&br)
#define u_s(n) read_u(&br, n)

  *out = (struct h264_slice_header){0};

  const u8 idr_pic_flag = nal_unit_type == 5;

  /*
   * (todo):
   * If separate_colour_plane_flag is equal to 0, the value of first_mb_in_slice shall not be less than the value of
   first_mb_in_slice for any other slice of the current picture that precedes the current slice in decoding order.

   – Otherwise (separate_colour_plane_flag is equal to 1), the value of first_mb_in_slice shall not be less than the
   value of first_mb_in_slice for any other slice of the current picture that precedes the current slice in decoding
   order and has the same value of colour_plane_id.
   */
  out->first_mb_in_slice    = ue_s();
  out->slice_type           = ue_s();
  out->pic_parameter_set_id = ue_s();

  SZ_CHECK(out->pic_parameter_set_id >= H264_MAX_PPS_COUNT, h264_void_result, SZ_H264_ERR_OUT_OF_RANGE);
  SZ_CHECK(out->slice_type > 9, h264_void_result, SZ_H264_INVALID_SYNTAX);

  /*
    7.4.1.2.1 Order of sequence and picture parameter set RBSPs and their activation

    When a picture parameter set RBSP (with a particular value of pic_parameter_set_id) is not active
    and it is referred to by a coded slice NAL unit or coded slice data partition
    A NAL unit (using that value of pic_parameter_set_id), it is activated.

    This picture parameter set RBSP is called the active picture parameter set RBSP
    until it is deactivated by the activation of another picture parameter set RBSP.
  */

  decoder->active_pps = &decoder->pps[out->pic_parameter_set_id];
  decoder->active_sps = &decoder->sps[decoder->active_pps->seq_parameter_set_id];

  const struct h264_picture_parameter_set*  pps = decoder->active_pps;
  const struct h264_sequence_parameter_set* sps = decoder->active_sps;

  const u32 slice_type = out->slice_type % 5;

  SZ_CHECK((nal_unit_type == 5 || sps->max_num_ref_frames == 0)
               && (slice_type != H264_SLICE_I && slice_type != H264_SLICE_SI),
      h264_void_result, SZ_H264_INVALID_SYNTAX);

  if(sps->separate_colour_plane_flag == 1)
  {
    out->color_plane_id = u_s(2);
    SZ_CHECK(out->color_plane_id > 2, h264_void_result, SZ_H264_ERR_OUT_OF_RANGE);
  }

  out->frame_num = u_s(sps->log2_max_frame_num_minus4 + 4);

  SZ_CHECK(idr_pic_flag && out->frame_num != 0, h264_void_result, SZ_H264_INVALID_SYNTAX);

  if(!sps->frame_mbs_only_flag)
  {
    out->field_pic_flag = u_s(1);
    if(out->field_pic_flag)
      out->bottom_field_flag = u_s(1);
  }

  if(idr_pic_flag)
  {
    /* (note): The values of idr_pic_id in all the slices of an IDR picture shall remain unchanged.
      When two consecutive access units in decoding order are both IDR access units,
      the value of idr_pic_id in the slices of the first such IDR access unit shall differ from
      the idr_pic_id in the second such IDR access unit */
    out->idr_pic_id = ue_s();
    SZ_CHECK(out->idr_pic_id > UINT16_MAX, h264_void_result, SZ_H264_ERR_OUT_OF_RANGE);
  }

  if(sps->pic_order_cnt_type == 0)
  {
    out->pic_order_cnt_lsb = u_s(sps->log2_max_pic_order_cnt_lsb_minus4 + 4);

    SZ_CHECK(out->pic_order_cnt_lsb >= sps->max_pic_order_cnt_lsb, h264_void_result, SZ_H264_ERR_OUT_OF_RANGE);

    if(pps->bottom_field_pic_order_in_frame_present_flag && !out->field_pic_flag)
    {
      /* (todo): If the current picture includes a memory_management_control_operation equal to 5, the value of
        delta_pic_order_cnt_bottom shall be in the range of ( 1 − MaxPicOrderCntLsb ) to 2^31 − 1, inclusive.

        – Otherwise (the current picture does not include a memory_management_control_operation equal to 5), the value
        of delta_pic_order_cnt_bottom shall be in the range of −2^31 + 1 to 2^31 − 1, inclusive */
      out->delta_pic_order_cnt_bottom = se_s();
    }
  }

  if(sps->pic_order_cnt_type == 1 && !sps->delta_pic_order_always_zero_flag)
  {
    out->delta_pic_order_cnt[0] = se_s();
    SZ_CHECK(out->delta_pic_order_cnt[0] == INT32_MIN, h264_void_result, SZ_H264_ERR_OUT_OF_RANGE);

    if(pps->bottom_field_pic_order_in_frame_present_flag && !out->field_pic_flag)
    {
      out->delta_pic_order_cnt[1] = se_s();
      SZ_CHECK(out->delta_pic_order_cnt[1] == INT32_MIN, h264_void_result, SZ_H264_ERR_OUT_OF_RANGE);
    }
  }

  if(pps->redundant_pic_cnt_present_flag)
  {
    /* we don't support redundant coded pictures. */
    out->redundant_pic_cnt = ue_s();
    SZ_CHECK(out->redundant_pic_cnt != 0, h264_void_result, SZ_H264_UNSUPPORTED_FEATURE);
  }

  if(slice_type == H264_SLICE_B)
    out->direct_spatial_mv_pred_flag = u_s(1);

  if(slice_type == H264_SLICE_P || slice_type == H264_SLICE_SP || slice_type == H264_SLICE_B)
  {
    out->num_ref_idx_l0_active_minus1 = pps->num_ref_idx_l0_default_active_minus1;

    if(slice_type == H264_SLICE_B)
      out->num_ref_idx_l1_active_minus1 = pps->num_ref_idx_l1_default_active_minus1;

    out->num_ref_idx_active_override_flag = u_s(1);

    if(out->num_ref_idx_active_override_flag)
    {
      out->num_ref_idx_l0_active_minus1 = ue_s();

      if(slice_type == H264_SLICE_B)
        out->num_ref_idx_l1_active_minus1 = ue_s();
    }

    const u32 max_idx = out->field_pic_flag ? 31 : 15;

    SZ_CHECK(out->num_ref_idx_l0_active_minus1 > max_idx
                 || (slice_type == H264_SLICE_B && out->num_ref_idx_l1_active_minus1 > max_idx),
        h264_void_result, SZ_H264_INVALID_SYNTAX);
  }

  if(nal_unit_type == 20 || nal_unit_type == 21)
    SZ_CHECK(sz_is_err(ref_pic_list_mvc_modification(&br, out)), h264_void_result, SZ_H264_INVALID_SYNTAX);
  else
    SZ_CHECK(sz_is_err(ref_pic_list_modification(&br, out)), h264_void_result, SZ_H264_INVALID_SYNTAX);

  if((pps->weighted_pred_flag && (slice_type == H264_SLICE_P || slice_type == H264_SLICE_SP))
      || (pps->weighted_bipred_idc == 1 && slice_type == H264_SLICE_B))
  {
    const h264_void_result result = pred_weight_table(&br, sps, out);
    SZ_CHECK(sz_is_err(result), h264_void_result, sz_error(result));
  }

  if(nal_ref_idc != 0)
  {
    const h264_void_result result = dec_ref_pic_marking(&br, idr_pic_flag, sps, out);
    SZ_CHECK(sz_is_err(result), h264_void_result, sz_error(result));
  }

  if(pps->entropy_coding_mode_flag && slice_type != H264_SLICE_I && slice_type != H264_SLICE_SI)
  {
    out->cabac_init_idc = ue_s();
    SZ_CHECK(out->cabac_init_idc > 2, h264_void_result, SZ_H264_ERR_OUT_OF_RANGE);
  }

  out->slice_qp_delta  = se_s();
  const i64 slice_qp_y = (i64)26 + pps->pic_init_qp_minus26 + (i64)out->slice_qp_delta;

  SZ_CHECK(slice_qp_y < -sps->qp_bd_offset_y || slice_qp_y > 51, h264_void_result, SZ_H264_ERR_OUT_OF_RANGE);

  if(slice_type == H264_SLICE_SP || slice_type == H264_SLICE_SI)
  {
    if(slice_type == H264_SLICE_SP)
      out->sp_for_switch_flag = u_s(1);

    out->slice_qs_delta = se_s();
    const i64 qs_y      = (i64)26 + pps->pic_init_qs_minus26 + out->slice_qs_delta;

    SZ_CHECK(qs_y < 0 || qs_y > 51, h264_void_result, SZ_H264_ERR_OUT_OF_RANGE);
  }

  if(pps->deblocking_filter_control_present_flag)
  {
    out->disable_deblocking_filter_idc = ue_s();
    SZ_CHECK(out->disable_deblocking_filter_idc > 2, h264_void_result, SZ_H264_ERR_OUT_OF_RANGE);

    if(out->disable_deblocking_filter_idc != 1)
    {
      out->slice_alpha_c0_offset_div2 = se_s();
      out->slice_beta_offset_div2     = se_s();

      SZ_CHECK(out->slice_alpha_c0_offset_div2 < -6 || out->slice_alpha_c0_offset_div2 > 6
                   || out->slice_beta_offset_div2 < -6 || out->slice_beta_offset_div2 > 6,
          h264_void_result, SZ_H264_ERR_OUT_OF_RANGE);
    }
  }

  /* slice_group_change_cycle omitted:
   * FMO is rejected during PPS parsing.
   * if( num_slice_groups_minus1 > 0 &&
   *  slice_group_map_type >= 3 && slice_group_map_type <= 5)
   *  is unreachable since I  have r.data.num_slice_groups_minus1 != 0 check in pps parsing
   */

  SZ_CHECK(br.err, h264_void_result, SZ_H264_ERR_OUT_OF_RANGE);

#undef ue_s
#undef se_s
#undef u_s

  return sz_ok(h264_void_result, {});
}

static inline bool is_new_picture(const struct h264_decoder* decoder,
    const struct h264_slice_header* const                    curr_slice_hdr,
    const u8                                                 nal_ref_idc,
    const u8                                                 idr_pic_flag)
{
  const bool bottom_field_flag_present =
      decoder->prev_slice_info.field_pic_flag == 1 && curr_slice_hdr->field_pic_flag == 1;

  return (decoder->prev_slice_info.frame_num != curr_slice_hdr->frame_num)
         || (decoder->prev_slice_info.pic_parameter_set_id != curr_slice_hdr->pic_parameter_set_id)
         || (decoder->prev_slice_info.field_pic_flag != curr_slice_hdr->field_pic_flag)
         || (bottom_field_flag_present
             && decoder->prev_slice_info.bottom_field_flag != curr_slice_hdr->bottom_field_flag)
         || (decoder->prev_slice_info.nal_ref_idc == 0 ? nal_ref_idc != 0 : nal_ref_idc == 0)

         || (decoder->prev_slice_info.pic_order_cnt_type == 0 && decoder->active_sps->pic_order_cnt_type == 0
             && (decoder->prev_slice_info.pic_order_cnt_lsb != curr_slice_hdr->pic_order_cnt_lsb
                 || decoder->prev_slice_info.delta_pic_order_cnt_bottom != curr_slice_hdr->delta_pic_order_cnt_bottom))

         || (decoder->prev_slice_info.pic_order_cnt_type == 1 && decoder->active_sps->pic_order_cnt_type == 1
             && (decoder->prev_slice_info.delta_pic_order_cnt[0] != curr_slice_hdr->delta_pic_order_cnt[0]
                 || decoder->prev_slice_info.delta_pic_order_cnt[1] != curr_slice_hdr->delta_pic_order_cnt[1]))

         || (decoder->prev_slice_info.idr_pic_flag != idr_pic_flag)
         || (idr_pic_flag == 1 && decoder->prev_slice_info.idr_pic_flag == 1
             && (decoder->prev_slice_info.idr_pic_id != curr_slice_hdr->idr_pic_id));
}

static __always_inline void h264_finalize_access_unit(struct h264_decoder* decoder)
{
  struct h264_picture* picture       = &decoder->current_picture;
  picture->frame_num                 = 0;
  picture->is_intra                  = 0;
  picture->idr_pic_flag              = 0;
  picture->is_reference              = 0;
  picture->idr_pic_id                = 0;
  picture->rtp_timestamp             = 0;
  picture->picture_parameter_set_id  = 0;
  picture->sequence_parameter_set_id = 0;
  picture->complementary_field_pair  = 0;
  picture->bottom_field_flag         = 0;
  picture->poc                       = (struct h264_poc){0};
  picture->slice_count               = 0;
  picture->bitstream_size            = 0;
}

struct h264_poc_result
{
  /* [0] is TopFieldOrderCnt and [1] is BottomFieldOrderCnt */
  i32 pic_order_cnt[2];
  i32 frame_num_offset;
  i32 pic_order_cnt_msb;
};

static inline bool h264_derive_poc_type0(const struct h264_slice_header* slice,
    struct h264_decoder*                                                 decoder,
    const bool                                                           idr_pic_flag)
{
  assert(decoder != nullptr);
  const struct h264_poc_state* poc                   = &decoder->h264_poc_state;
  struct h264_picture*         curr_pic              = &decoder->current_picture;
  const u32                    max_pic_order_cnt_lsb = decoder->active_sps->max_pic_order_cnt_lsb;
  assert(slice != nullptr);
  assert(decoder->active_sps != nullptr);

  i64 pic_order_cnt_msb      = 0;
  i64 prev_pic_order_cnt_msb = 0;
  i64 prev_pic_order_cnt_lsb = 0;

  if(!idr_pic_flag)
  {
    if(poc->prev_ref_has_mmco5)
    {
      if(!poc->prev_ref_bottom_field_flag)
        prev_pic_order_cnt_lsb = poc->prev_ref_top_poc;
    }
    else
    {
      prev_pic_order_cnt_msb = poc->prev_pic_order_cnt_msb;
      prev_pic_order_cnt_lsb = poc->prev_pic_order_cnt_lsb;
    }
  }

  /* (8-3) */
  if((slice->pic_order_cnt_lsb < prev_pic_order_cnt_lsb)
      && ((prev_pic_order_cnt_lsb - slice->pic_order_cnt_lsb) >= (max_pic_order_cnt_lsb / 2U)))
    pic_order_cnt_msb = prev_pic_order_cnt_msb + max_pic_order_cnt_lsb;

  else if((slice->pic_order_cnt_lsb > prev_pic_order_cnt_lsb)
          && ((slice->pic_order_cnt_lsb - prev_pic_order_cnt_lsb) > (max_pic_order_cnt_lsb / 2U)))
    pic_order_cnt_msb = prev_pic_order_cnt_msb - max_pic_order_cnt_lsb;

  else
    pic_order_cnt_msb = prev_pic_order_cnt_msb;

  i64 top_field_order_cnt    = 0;
  i64 bottom_field_order_cnt = 0;

  /* (8-4) */
  if(!slice->bottom_field_flag)
    top_field_order_cnt = pic_order_cnt_msb + slice->pic_order_cnt_lsb;

  /* (8-5) */
  if(!slice->field_pic_flag)
    bottom_field_order_cnt = top_field_order_cnt + slice->delta_pic_order_cnt_bottom;
  else if(slice->bottom_field_flag)
    bottom_field_order_cnt = pic_order_cnt_msb + slice->pic_order_cnt_lsb;

  /* Validate before narrowing */
  if(unlikely(pic_order_cnt_msb < INT32_MIN || pic_order_cnt_msb > INT32_MAX
              || top_field_order_cnt < INT32_MIN || top_field_order_cnt > INT32_MAX
              || bottom_field_order_cnt < INT32_MIN || bottom_field_order_cnt > INT32_MAX))
    return false;

  curr_pic->poc.top           = (i32)top_field_order_cnt;
  curr_pic->poc.bottom        = (i32)bottom_field_order_cnt;
  curr_pic->pic_order_cnt_msb = (i32)pic_order_cnt_msb;
  curr_pic->pic_order_cnt_lsb = slice->pic_order_cnt_lsb;

  return true;
}

sz_no_discard static inline i64 h264_derive_frame_num_offset(const u32 max_frame_num,
    const u32                                                          prev_frame_num,
    const u32                                                          frame_num,
    const i32                                                          prev_frame_num_offset,
    const bool                                                         prev_has_mmco5,
    const bool                                                         idr_pic_flag)
{
  i64 frame_num_offset = 0;

  /* (8-6) */
  if(!idr_pic_flag && !prev_has_mmco5)
  {
    frame_num_offset = prev_frame_num_offset;

    if(prev_frame_num > frame_num)
      frame_num_offset += max_frame_num;
  }

  return frame_num_offset;
}

/* 8.2.1.2 Decoding process for picture order count type 1 */
sz_no_discard static inline bool h264_derive_poc_type1(const struct h264_slice_header* slice,
    struct h264_decoder*                                                               decoder,
    const u8                                                                           nal_ref_idc,
    const bool                                                                         idr_pic_flag)
{ /*
     Input to this process is FrameNumOffset of the previous picture in decoding order as specified in this clpicturese.
     Outputs of this process are either or both TopFieldOrderCnt or BottomFieldOrderCnt.

     The values of TopFieldOrderCnt and BottomFieldOrderCnt are derived as specified in this clpicturese. Let prevFrameNum
      be equal to the frame_num of the previous picture in decoding order

      Let prevFrameNum be equal to the frame_num of the previous picture in decoding order
  */

  assert(decoder != nullptr);
  assert(slice != nullptr);
  assert(decoder->active_sps != nullptr);

  const struct h264_sequence_parameter_set* sps      = decoder->active_sps;
  const struct h264_poc_state*              poc      = &decoder->h264_poc_state;
  struct h264_picture*                      curr_pic = &decoder->current_picture;

  const i64 frame_num_offset = h264_derive_frame_num_offset(sps->max_frame_num, poc->prev_frame_num,
      slice->frame_num, poc->prev_frame_num_offset, poc->prev_has_mmco5, idr_pic_flag);

  i64 abs_frame_num = 0;

  /* absFrameNum (8-7) */
  if(decoder->active_sps->num_ref_frames_in_pic_order_cnt_cycle != 0)
    abs_frame_num = frame_num_offset + (i64)slice->frame_num;

  if(nal_ref_idc == 0 && abs_frame_num > 0)
    abs_frame_num -= 1;

  i64 pic_order_cnt_cycle_cnt          = 0;
  i64 frame_num_in_pic_order_cnt_cycle = 0;

  /* (8-8) */
  if(abs_frame_num > 0)
  {
    const u32 num_ref_frames_in_pic_order_cnt_cycle = decoder->active_sps->num_ref_frames_in_pic_order_cnt_cycle;
    pic_order_cnt_cycle_cnt          = (abs_frame_num - 1) / num_ref_frames_in_pic_order_cnt_cycle;
    frame_num_in_pic_order_cnt_cycle = (abs_frame_num - 1) % num_ref_frames_in_pic_order_cnt_cycle;
  }

  i64 expected_pic_order_cnt = 0;

  if(abs_frame_num > 0)
  {
    expected_pic_order_cnt = pic_order_cnt_cycle_cnt * decoder->active_sps->expected_delta_per_pic_order_cnt_cycle;
    for(u32 i = 0; i <= (u32)frame_num_in_pic_order_cnt_cycle; i++)
      expected_pic_order_cnt += decoder->active_sps->offset_for_ref_frame[i];
  }
  else
  {
    expected_pic_order_cnt = 0;
  }

  if(nal_ref_idc == 0)
    expected_pic_order_cnt += decoder->active_sps->offset_for_non_ref_pic;

  i64 top_field_order_cnt    = 0;
  i64 bottom_field_order_cnt = 0;

  /* The variables TopFieldOrderCnt or BottomFieldOrderCnt are derived as specified by the following pseudo-code: */
  if(!slice->field_pic_flag)
  {
    top_field_order_cnt = expected_pic_order_cnt + (i64)slice->delta_pic_order_cnt[0];
    bottom_field_order_cnt = top_field_order_cnt + (i64)decoder->active_sps->offset_for_top_to_bottom_field
                             + (i64)slice->delta_pic_order_cnt[1];
  }
  else if(!slice->bottom_field_flag)
    top_field_order_cnt = expected_pic_order_cnt + (i64)slice->delta_pic_order_cnt[0];
  else
    bottom_field_order_cnt = expected_pic_order_cnt + (i64)decoder->active_sps->offset_for_top_to_bottom_field
                             + (i64)slice->delta_pic_order_cnt[0];

  /* Validate before narrowing */
  if(unlikely(top_field_order_cnt < INT32_MIN || top_field_order_cnt > INT32_MAX
              || bottom_field_order_cnt < INT32_MIN || bottom_field_order_cnt > INT32_MAX
              || frame_num_offset < INT32_MIN || frame_num_offset > INT32_MAX))
    return false;

  curr_pic->frame_num_offset = (i32)frame_num_offset;
  curr_pic->poc.top          = (i32)top_field_order_cnt;
  curr_pic->poc.bottom       = (i32)bottom_field_order_cnt;

  return true;
}

/* 8.2.1.3 Decoding process for picture order count type 2 */
sz_no_discard static inline bool h264_derive_poc_type2(const struct h264_slice_header* slice,
    struct h264_decoder*                                                               decoder,
    const u8                                                                           nal_ref_idc,
    const bool                                                                         idr_pic_flag)
{
  /*
     Outputs of this process are either or both TopFieldOrderCnt or BottomFieldOrderCnt.
     Let prevFrameNum be equal to the frame_num of the previous picture in decoding order.
  */

  assert(decoder != nullptr);
  assert(slice != nullptr);
  assert(decoder->active_sps != nullptr);

  const struct h264_sequence_parameter_set* sps      = decoder->active_sps;
  const struct h264_poc_state*              poc      = &decoder->h264_poc_state;
  struct h264_picture*                      curr_pic = &decoder->current_picture;

  const i64 frame_num_offset = h264_derive_frame_num_offset(sps->max_frame_num, poc->prev_frame_num,
      slice->frame_num, poc->prev_frame_num_offset, poc->prev_has_mmco5, idr_pic_flag);

  i64 temp_pic_order_cnt = 0;

  if(!idr_pic_flag)
  {
    temp_pic_order_cnt = 2 * (frame_num_offset + (i64)slice->frame_num);

    if(nal_ref_idc == 0)
      temp_pic_order_cnt -= 1;
  }

  i64 top_field_order_cnt    = 0;
  i64 bottom_field_order_cnt = 0;

  if(!slice->field_pic_flag)
  {
    top_field_order_cnt    = temp_pic_order_cnt;
    bottom_field_order_cnt = temp_pic_order_cnt;
  }
  else if(slice->bottom_field_flag)
    bottom_field_order_cnt = temp_pic_order_cnt;
  else
    top_field_order_cnt = temp_pic_order_cnt;

  /* Validate before narrowing */
  if(unlikely(top_field_order_cnt < INT32_MIN || top_field_order_cnt > INT32_MAX
              || bottom_field_order_cnt < INT32_MIN || bottom_field_order_cnt > INT32_MAX
              || frame_num_offset < INT32_MIN || frame_num_offset > INT32_MAX))
    return false;

  curr_pic->poc.top          = (i32)top_field_order_cnt;
  curr_pic->poc.bottom       = (i32)bottom_field_order_cnt;
  curr_pic->frame_num_offset = (i32)frame_num_offset;

  return true;
}

sz_no_discard static inline bool h264_derive_poc(struct h264_decoder* decoder,
    const struct h264_slice_header*                                   slice,
    const u32                                                         pic_order_cnt_type,
    const u8                                                          nal_ref_idc,
    const bool                                                        idr_pic_flag)
{
  switch(pic_order_cnt_type)
  {
    case 0:
      return h264_derive_poc_type0(slice, decoder, idr_pic_flag);

    case 1:
      return h264_derive_poc_type1(slice, decoder, nal_ref_idc, idr_pic_flag);

    case 2:
      return h264_derive_poc_type2(slice, decoder, nal_ref_idc, idr_pic_flag);

    default:
      SZ_DEBUG_LOG("Invalid pic_order_cnt_type %u handle this instead error", pic_order_cnt_type);
      return false;
  }
}

static inline void h264_commit_poc_state(struct h264_decoder* decoder)
{
  assert(decoder != nullptr);

  struct h264_poc_state*     poc       = &decoder->h264_poc_state;
  const struct h264_picture* pic       = &decoder->current_picture;
  const bool                 has_mmco5 = decoder->current_has_mmco5;

  /* Previous picture in decoding order */
  poc->prev_has_mmco5        = has_mmco5;
  poc->prev_frame_num        = has_mmco5 ? 0 : pic->frame_num;
  poc->prev_frame_num_offset = has_mmco5 ? 0 : pic->frame_num_offset;

  /* Previous reference picture in decoding order */
  if(pic->is_reference)
  {
    poc->prev_ref_has_mmco5         = has_mmco5;
    poc->prev_ref_bottom_field_flag = pic->field_pic_flag && pic->bottom_field_flag;

    if(decoder->active_sps->pic_order_cnt_type == 0)
    {
      poc->prev_pic_order_cnt_msb = pic->pic_order_cnt_msb;
      poc->prev_pic_order_cnt_lsb = pic->pic_order_cnt_lsb;
      poc->prev_ref_top_poc       = pic->poc.top;
    }
  }
}

sz_no_discard static inline i32 h264_dpb_frame_num_wrap(const struct h264_decoder* decoder, const u32 slot_id)
{
  assert(decoder != nullptr);
  assert(slot_id < H264_DPB_MAX_SLOTS);

  const struct h264_picture*  pic  = &decoder->current_picture;
  const struct h264_dpb_slot* slot = &decoder->dpb.slots[slot_id];

  /* (8-27) */
  if(slot->frame_num > pic->frame_num)
    return (i32)slot->frame_num - (i32)decoder->active_sps->max_frame_num;

  return (i32)slot->frame_num;
}

/* 8.2.5.3 Sliding window decoded reference picture marking process */
static inline bool h264_sliding_window_picture_marking(struct h264_decoder* decoder)
{
  struct h264_dpb*                          dpb = &decoder->dpb;
  const struct h264_sequence_parameter_set* sps = decoder->active_sps;

  /* numShortTerm + numLongTerm */
  const u32 num_ref_pics   = h264_dpb_count_ref_pics(dpb);
  const u32 max_num_frames = sz_max(sps->max_num_ref_frames, 1U);

  if(num_ref_pics == max_num_frames)
  {
    struct h264_dpb_slot* victim = h264_dpb_get_lowest_frame_num_wrap_short_ref_pic(dpb);
    if(unlikely(victim == nullptr))
    {
      SZ_DEBUG_LOG("couldn't find short ref picture to unmark\n");
      return false;
    }

    /* will see you soon :( goodbye */
    victim->reference = H264_REFERENCE_NONE;
  }
  else if(num_ref_pics > max_num_frames)
  {
    SZ_DEBUG_LOG("too many reference picture in DPB oops\n");
    return false;
  }

  return true;
}

/* 8.2.5.4 Adaptive memory control decoded reference picture marking process */
static inline bool h264_handle_memory_management_control_operation(struct h264_decoder* decoder, const u32 curr_slot)
{
  if(unlikely(curr_slot >= H264_DPB_MAX_SLOTS))
  {
    SZ_DEBUG_LOG("Invalid slot %d", curr_slot);
    return false;
  }

  const struct h264_dec_ref_pic_marking* curr_marking = &decoder->current_marking;
  const struct h264_picture*             curr_picture = &decoder->current_picture;
  struct h264_dpb*                       dpb          = &decoder->dpb;
  struct h264_dpb_slot*                  slot         = nullptr;

  /* (note): since we reject interlaced video at sps parsing field_pic_flag is always 0 for us */
  assert(!curr_picture->idr_pic_flag);
  assert(curr_marking->adaptive_ref_pic_marking_mode_flag);

  const i32 curr_pic_num = (i32)decoder->current_picture.frame_num;

  for(usize i = 0; i < curr_marking->mmco_count; ++i)
  {
    const struct h264_mmco* mmco = &curr_marking->mmco[i];
    switch(mmco->memory_management_control_operation)
    {
      case 0:
        return true;

      case 1: {
        const i64 pic_num_x = curr_pic_num - ((i64)mmco->difference_of_pic_nums_minus1 + 1);
        /* 8.2.5.4.1 Marking process of a short-term reference picture as "unused for reference" */

        /* a valid stream never asks for more than one lap back */
        if(mmco->difference_of_pic_nums_minus1 >= decoder->active_sps->max_frame_num)
          return false;

        slot = h264_dpb_get_short_ref_by_pic_num(dpb, (i32)pic_num_x);

        if(unlikely(slot == nullptr))
          return false;

        /* farvel */
        slot->reference = H264_REFERENCE_NONE;

        break;
      }

      case 2: {
        /* 8.2.5.4.2 Marking process of a long-term reference picture as "unused for reference" */
        if(unlikely(mmco->long_term_pic_num >= H264_DPB_MAX_FRAMES))
        {
          SZ_DEBUG_LOG("bad long_term_pic_num=%u", mmco->long_term_pic_num);
          return false;
        }

        slot = h264_dpb_get_long_ref_by_pic_num(dpb, (i32)mmco->long_term_pic_num);

        if(unlikely(slot == nullptr))
          return false;

        /* Tschüss, Ciao */
        slot->reference = H264_REFERENCE_NONE;

        break;
      }

      case 3: {
        /* 8.2.5.4.3 Assignment process of a LongTermFrameIdx to a short-term reference picture */
        const i64 pic_num_x = curr_pic_num - ((i64)mmco->difference_of_pic_nums_minus1 + 1);

        if(unlikely((i64)mmco->long_term_frame_idx > dpb->max_long_term_frame_idx))
          return false;

        slot = h264_dpb_get_short_ref_by_pic_num(dpb, (i32)pic_num_x);
        if(unlikely(slot == nullptr))
          return false;

        struct h264_dpb_slot* old = h264_dpb_get_long_ref_by_pic_num(dpb, (i32)mmco->long_term_frame_idx);
        if(old)
          old->reference = H264_REFERENCE_NONE;

        slot->reference           = H264_REFERENCE_LONG;
        slot->long_term_frame_idx = (u8)mmco->long_term_frame_idx;
        break;
      }

      case 4: {
        /* 8.2.5.4.4 Decoding process for MaxLongTermFrameIdx */
        if(unlikely(mmco->max_long_term_frame_idx_plus1 > decoder->active_sps->max_num_ref_frames))
        {
          SZ_DEBUG_LOG("invalid max_long_term_frame_idx_plus1 %d max_num_ref_frames is %d",
              mmco->max_long_term_frame_idx_plus1, decoder->active_sps->max_num_ref_frames);
          return false;
        }

        dpb->max_long_term_frame_idx = (i32)((i64)mmco->max_long_term_frame_idx_plus1 - 1);

        for(u32 k = 0; k < H264_DPB_MAX_SLOTS; ++k)
        {
          struct h264_dpb_slot* s = &dpb->slots[k];
          /* au revoir, adiós, hei, doei */
          if((i32)s->long_term_frame_idx > dpb->max_long_term_frame_idx && s->reference == H264_REFERENCE_LONG)
            s->reference = H264_REFERENCE_NONE;
        }

        break;
      }

      case 5: {
        /* 8.2.5.4.5 Marking process of all reference pictures as "unused for reference"
          and setting MaxLongTermFrameIdx to "no long-term frame indices */

        /* Arrivederci, Tot we elkaar weer ontmoeten */
        h264_dpb_mark_all_unused_for_ref(dpb);
        /* -1 = no long-term frame indices */
        dpb->max_long_term_frame_idx = -1;
        decoder->current_has_mmco5   = true;
        break;
      }

      case 6: {
        if(unlikely((i64)mmco->long_term_frame_idx > dpb->max_long_term_frame_idx))
          return false;
        /* 8.2.5.4.6 Process for assigning a long-term frame index to the current picture */
        for(usize k = 0; k < H264_DPB_MAX_SLOTS; ++k)
        {
          if(dpb->slots[k].reference == H264_REFERENCE_LONG)
          {
            struct h264_dpb_slot* s = &dpb->slots[k];

            if((u32)s->long_term_frame_idx == mmco->long_term_frame_idx)
              /* adjö, Verabschiedung, Tot straks  */
              s->reference = H264_REFERENCE_NONE;
          } /* <- if reference == ..._LONG */
        } /* <- for loop */

        /* mark curr picture as long term reference */
        struct h264_dpb_slot* cur = &dpb->slots[curr_slot];
        cur->reference            = H264_REFERENCE_LONG;
        cur->long_term_frame_idx  = (u8)mmco->long_term_frame_idx;
        break;
      }

      default:
        SZ_DEBUG_LOG("invalid memory_management_control_operation value %u",
            mmco->memory_management_control_operation);
        return false;
    }
  }

  return true;
}

/* 8.2.5.1 Sequence of operations for decoded reference picture marking process */
static inline bool h264_reference_picture_marking(struct h264_decoder* decoder, u32 curr_slot)
{
  assert(curr_slot < H264_DPB_MAX_SLOTS);

  const struct h264_picture*             pic          = &decoder->current_picture;
  struct h264_dpb*                       dpb          = &decoder->dpb;
  const struct h264_dec_ref_pic_marking* curr_marking = &decoder->current_marking;

  assert(dpb->slots[curr_slot].reference == H264_REFERENCE_NONE);

  if(pic->idr_pic_flag)
  {
    h264_dpb_mark_all_unused_for_ref(dpb);

    /* long_term_ref flag is equal to 1 */
    if(curr_marking->long_term_reference_flag)
    {
      dpb->slots[curr_slot].reference           = H264_REFERENCE_LONG;
      dpb->slots[curr_slot].long_term_frame_idx = 0;
      dpb->max_long_term_frame_idx              = 0;
    }
    else
    {
      dpb->slots[curr_slot].reference = H264_REFERENCE_SHORT;
      /* -1 = "no long-term frame indices" */
      dpb->max_long_term_frame_idx = -1;
    }

    return true;
  }

  bool success;

  /* current picture is not an IDR picture */
  if(curr_marking->adaptive_ref_pic_marking_mode_flag)
    success = h264_handle_memory_management_control_operation(decoder, curr_slot);
  else
    success = h264_sliding_window_picture_marking(decoder);

  if(unlikely(!success))
    return false;

  if(dpb->slots[curr_slot].reference == H264_REFERENCE_NONE)
    dpb->slots[curr_slot].reference = H264_REFERENCE_SHORT;

  return true;
}

static inline void h264_dpb_update_frame_num_wrap(struct h264_decoder* decoder)
{
  struct h264_dpb* dpb = &decoder->dpb;

  for(u32 i = 0; i < H264_DPB_MAX_SLOTS; i++)
  {
    struct h264_dpb_slot* slot = &dpb->slots[i];

    if(slot->reference != H264_REFERENCE_SHORT)
      continue;

    slot->frame_num_wrap = h264_dpb_frame_num_wrap(decoder, i);
  }
}

static inline bool h264_finish_picture(struct h264_decoder* decoder)
{
  assert(decoder != nullptr);

  const struct h264_sequence_parameter_set* sps       = decoder->active_sps;
  const struct h264_picture_parameter_set*  pps       = decoder->active_pps;
  struct h264_picture*                      prev_pic  = &decoder->current_picture;
  struct h264_dpb*                          dpb       = &decoder->dpb;
  struct h264_poc_state*                    poc_state = &decoder->h264_poc_state;
  assert(sps != nullptr && pps != nullptr && dpb != nullptr && poc_state != nullptr);

  SZ_DEBUG_LOG(
      "[FINISH] frame=%u slices=%u bytes=%zu "
      "ref=%u idr=%u top=%d bottom=%d mmco5=%u",
      prev_pic->frame_num, prev_pic->slice_count, prev_pic->bitstream_size, prev_pic->is_reference,
      prev_pic->idr_pic_flag, prev_pic->poc.top, prev_pic->poc.bottom, decoder->current_has_mmco5);

  const i32 slot_id = h264_dpb_find_free(dpb);

  if(unlikely(slot_id == -1))
    return false;

  struct h264_dpb_slot* slot = &dpb->slots[slot_id];

  /* Initialize current slot */
  slot->poc                 = prev_pic->poc;
  slot->frame_num           = prev_pic->frame_num;
  slot->reference           = H264_REFERENCE_NONE;
  slot->long_term_frame_idx = 0;
  slot->frame_num_wrap      = h264_dpb_frame_num_wrap(decoder, slot_id);

  /* 8.2.4.1 */
  h264_dpb_update_frame_num_wrap(decoder);

  /* TODO: Vulkan Video decode */

  /* 8.2.5.1 */
  if(prev_pic->is_reference)
  {
    if(unlikely(!h264_reference_picture_marking(decoder, slot_id)))
      return false;
  }

  h264_commit_poc_state(decoder);

  return true;
}

static inline void h264_begin_picture(struct h264_decoder* decoder,
    const struct h264_slice_header*                        slice,
    const u32                                              rtp_timestamp,
    const u8                                               nal_ref_idc,
    const u8                                               idr_pic_flag)
{
  assert(decoder != nullptr && slice != nullptr);

  const struct h264_sequence_parameter_set* sps = decoder->active_sps;
  const struct h264_picture_parameter_set*  pps = decoder->active_pps;
  struct h264_picture*                      pic = &decoder->current_picture;
  assert(sps != nullptr && pps != nullptr);
  assert(pic->slice_count == 0);
  assert(pic->bitstream_size == 0);

  if(unlikely(!h264_derive_poc(decoder, slice, sps->pic_order_cnt_type, nal_ref_idc, idr_pic_flag)))
  {
    SZ_DEBUG_LOG("Failed to derive poc");
    return;
  }

  pic->idr_pic_flag              = idr_pic_flag;
  pic->idr_pic_id                = idr_pic_flag ? slice->idr_pic_id : 0;
  pic->is_reference              = nal_ref_idc != 0;
  pic->frame_num                 = slice->frame_num;
  pic->sequence_parameter_set_id = pps->seq_parameter_set_id;
  pic->field_pic_flag            = slice->field_pic_flag;
  pic->picture_parameter_set_id  = pps->pic_parameter_set_id;
  pic->rtp_timestamp             = rtp_timestamp;
  pic->bottom_field_flag         = slice->bottom_field_flag;
  pic->idr                       = idr_pic_flag;
  pic->nal_ref_idc               = nal_ref_idc;
  pic->complementary_field_pair  = 0;
  pic->bitstream_size            = 0;
  pic->slice_count               = 0;
  pic->is_intra                  = 0; /* (todo): handle intra */

  decoder->current_has_mmco5 = slice->has_mmco5;
}

static inline void h264_save_prev_slice_info(const struct h264_sequence_parameter_set* sps,
    struct h264_prev_slice_info*                                                       prev,
    const struct h264_slice_header*                                                    curr,
    const u8                                                                           nal_ref_idc,
    const u8                                                                           idr_pic_flag)
{
  assert(prev != nullptr);
  assert(sps != nullptr);

  *prev = (struct h264_prev_slice_info){
      .slice_type                 = curr->slice_type,
      .pic_order_cnt_type         = sps->pic_order_cnt_type,
      .pic_order_cnt_lsb          = curr->pic_order_cnt_lsb,
      .delta_pic_order_cnt[0]     = curr->delta_pic_order_cnt[0],
      .delta_pic_order_cnt[1]     = curr->delta_pic_order_cnt[1],
      .delta_pic_order_cnt_bottom = curr->delta_pic_order_cnt_bottom,
      .frame_num                  = curr->frame_num,
      .idr_pic_id                 = curr->idr_pic_id,
      .pic_parameter_set_id       = curr->pic_parameter_set_id,
      .field_pic_flag             = curr->field_pic_flag,
      .nal_ref_idc                = nal_ref_idc,
      .idr_pic_flag               = idr_pic_flag,
      .bottom_field_flag          = curr->bottom_field_flag,
  };
}

sz_no_discard h264_result h264_process_rtp_packet(struct h264_decoder* decoder, const struct rtp_packet* packet)
{
  if(unlikely((packet->payload_type != RTP_PT_H264)))
    return SZ_H264_INVALID_SYNTAX;

  sz_span  payload = packet->payload;
  const u8 nal     = payload.ptr[0];

  if(unlikely(((nal >> 7) & 0x01) != 0))
    return SZ_H264_INVALID_SYNTAX;

  const u8                nal_ref_idc   = (nal >> 5) & 0x03;
  const bool              is_reference  = nal_ref_idc != 0;
  const nal_packet_type_t nal_pkt_type  = get_nal_packet_type(nal);
  const u8                nal_unit_type = nal & 0x1F;
  const u8                idr_pic_flag  = nal_unit_type == 5;

  switch(nal_unit_type)
  {
    case 5:
      if(unlikely(nal_ref_idc == 0))
        return SZ_H264_INVALID_SYNTAX;
      break;

    case 6:
    case 9:
    case 10:
    case 11:
    case 12:
      if(unlikely(nal_ref_idc != 0))
        return SZ_H264_INVALID_SYNTAX;
      break;

    default:
      break;
  }

  switch(nal_pkt_type)
  {
    case NAL_TYPE_SINGLE:
      /* 7.4.1.2.3 Order of NAL units and coded pictures and association to access units */
      switch(nal_unit_type)
      {
        case H264_NAL_SEI:
        case H264_NAL_SPS:
        case H264_NAL_PPS:
        case H264_NAL_AUD:
        case 14:
        case 15:
        case 16:
        case 17:
        case 18:
          // if(decoder->b_is_prev_slice_hdr)
          {
            /* finalize old picture, begin processing of new and reset prev_slice_hdr we can submit to vulkan video here */
            // h264_finalize_access_unit(decoder, );
            // decoder->b_is_prev_slice_hdr = false;
          }
          break;

        default:
          break;
      }

      switch(nal_unit_type)
      {
        case H264_NAL_SPS:
          /* Configure sequence decoding */
          h264_sps_result sps = h264_parse_sps(sz_span_subspan(payload, 1, payload.len - 1));

          if(unlikely(sz_is_err(sps)))
            return sps.error;

          // h264_sps_dump(&sps.data);
          decoder->sps[sps.data.seq_parameter_set_id] = sps.data;

          break;

        case H264_NAL_PPS:
          /* Configure picture decoding */
          sz_span pps_payload = sz_span_subspan(payload, 1, payload.len - 1);
          if(unlikely(sz_span_is_null(pps_payload)))
            return SZ_H264_MEMORY_ERROR;

          h264_pps_result pps = h264_parse_pps(pps_payload, decoder->sps);

          if(unlikely(sz_is_err(pps)))
            return pps.error;

          // h264_pps_dump(&pps.data);
          decoder->pps[pps.data.pic_parameter_set_id] = pps.data;

          break;

        case H264_NAL_SLICE:
        case H264_NAL_IDR:
          /* Carry compressed picture information */
          /*
            [nal_header] [slice_header] [slice data]
            VkBuffer contents:
            [00 00 00 01] [nal_header] [slice_header] [slice_data]
        */
          struct h264_slice_header slice_hdr = {};
          h264_void_result         result    = {};

          result = h264_parse_slice_header(sz_span_subspan(payload, 1, payload.len - 1), decoder,
              nal_unit_type, nal_ref_idc, &slice_hdr);

          if(unlikely(sz_is_err(result)))
            return result.error;

          // h264_slice_header_dump(&slice_hdr);

          /* Annex A.2 — Profile constraints */
          result = h264_validate_profile(decoder->active_sps, decoder->active_pps, &slice_hdr, nal_unit_type);

          if(unlikely(sz_is_err(result)))
            return result.error;

          /* 7.4.1.2.4 Detection of the first VCL NAL unit of a primary coded picture */
          if(decoder->current_picture.slice_count > 0
              && is_new_picture(decoder, &slice_hdr, nal_ref_idc, idr_pic_flag))
          {
            /* first VCL nal unit of a new picture */
            const struct h264_picture*         picture = &decoder->current_picture;
            const struct h264_prev_slice_info* prev    = &decoder->prev_slice_info;

            /* so here is the idea we update prev_slice_info on every accepted slice
               we update h264_picture only here once, we update h264_poc only after reference marking
            */

            /* temp dump */
            //             fprintf(stderr,
            //                 "[H264][picture] RTP_TS=%u | frame_num=%u | SPS=%u | PPS=%u | "
            //                 "IDR=%u | idr_pic_id=%u | intra=%u | ref=%u | nal_ref_idc=%u | "
            //                 "slice_type=%u | slices=%u | bytes=%zu | "
            //                 "POC_type=%u | POC_lsb=%u | POC=[%d, %d] | "
            //                 "field=%u | bottom=%u | complementary=%u\n",
            //                 (unsigned)picture->rtp_timestamp, (unsigned)picture->frame_num,
            //                 (unsigned)picture->sequence_parameter_set_id, (unsigned)picture->picture_parameter_set_id,
            //                 (unsigned)picture->idr_pic_flag, (unsigned)picture->idr_pic_id,
            //                 (unsigned)picture->is_intra, (unsigned)picture->is_reference, (unsigned)prev->nal_ref_idc,
            //                 (unsigned)(prev->slice_type % 5), (unsigned)picture->slice_count, picture->bitstream_size,
            //                 (unsigned)prev->pic_order_cnt_type, (unsigned)prev->pic_order_cnt_lsb,
            //                 (int)picture->poc.top, (int)picture->poc.bottom, (unsigned)picture->field_pic_flag,
            //                 (unsigned)picture->bottom_field_flag, (unsigned)picture->complementary_field_pair);
            //
            //             fprintf(stderr, "          slice_offsets = [");
            //
            //             for(u32 i = 0; i < picture->slice_count; ++i)
            //               fprintf(stderr, "%s%u", i ? ", " : "", (unsigned)picture->slice_offsets[i]);
            //
            //             fprintf(stderr, "]\n");

            SZ_DEBUG_LOG("Beginning of the new picture prev_pic: [timestamp = %u, frame_num = %u], new_pic: [timestamp = %u, frame_num = %u]",
                picture->rtp_timestamp, picture->frame_num, packet->timestamp, slice_hdr.frame_num);

            h264_finish_picture(decoder);
            h264_finalize_access_unit(decoder);
            h264_commit_poc_state(decoder);
            /* (todo): h264_begin_access_unit() */
          }

          /* first slice of new picture, update the access unit */
          if(decoder->current_picture.slice_count == 0)
          {
            h264_begin_picture(decoder, &slice_hdr, packet->timestamp, nal_ref_idc, idr_pic_flag);
            SZ_DEBUG_LOG("First slice of the new picture frame num = %u\n", slice_hdr.frame_num);
          }

          /* [00 00 00 01] [nal_header] [slice_header] [slice_data] */
          if(unlikely(h264_append_annexb_slice(payload, decoder) != SZ_H264_OK))
            return SZ_H264_ERR_OUT_OF_MEMORY;

          h264_save_prev_slice_info(
              decoder->active_sps, &decoder->prev_slice_info, &slice_hdr, nal_ref_idc, idr_pic_flag);

          assert(!is_new_picture(decoder, &slice_hdr, nal_ref_idc, idr_pic_flag));

          break;

        default:
          break;
      }

      break;

    // Aggregation Packets
    case NAL_TYPE_STAP_A:
      printf("nal stap-a not implemented\n");
      return SZ_H264_NOT_IMPLEMENTED;

    case NAL_TYPE_FU_A:
      printf("nal fu-a not implemented\n");
      return SZ_H264_NOT_IMPLEMENTED;

    case NAL_TYPE_UNKNOWN:
    case NAL_UNDEFINED:
      return SZ_H264_INTERNAL_ERROR;
  }

  return SZ_H264_OK;
}


void h264_decoder_destroy(struct h264_decoder* self)
{
  sz_arena_reset(&self->bitstream_arena);
  sz_arena_reset(&self->metadata_arena);
}
