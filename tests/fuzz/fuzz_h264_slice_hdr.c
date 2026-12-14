#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

#include "h264/h264.h"

#define FUZZ_CHECK(c)                                                                                                  \
  do                                                                                                                   \
  {                                                                                                                    \
    if(!(c))                                                                                                           \
    {                                                                                                                  \
      fprintf(stderr, "FUZZ_CHECK: %s (%s:%d)\n", #c, __FILE__, __LINE__);                                             \
      abort();                                                                                                         \
    }                                                                                                                  \
  } while(0)

/*
 * Parser-only harness.
 *
 * No DPB.
 * No current picture.
 * No reference picture availability checks.
 * No cross-slice consistency checks.
 * No FMO.
 */

static struct h264_sequence_parameter_set sps_table[H264_MAX_SPS_COUNT];

static struct h264_picture_parameter_set pps_table[H264_MAX_PPS_COUNT];

static struct h264_sequence_parameter_set sps_snap[H264_MAX_SPS_COUNT];

static struct h264_picture_parameter_set pps_snap[H264_MAX_PPS_COUNT];

static void check_tables_unchanged(void)
{
  FUZZ_CHECK(memcmp(sps_table, sps_snap, sizeof sps_table) == 0);

  FUZZ_CHECK(memcmp(pps_table, pps_snap, sizeof pps_table) == 0);
}

static void check_input_unchanged(const u8* input, const u8* original, usize len)
{
  if(len != 0)
    FUZZ_CHECK(memcmp(input, original, len) == 0);
}

static u8* copy_input(const u8* src, usize len)
{
  /*
   * No accessible dummy byte for empty spans.
   *
   * Assumes the parser accepts {NULL, 0}.
   */
  if(len == 0)
    return NULL;

  u8* dst = malloc(len);

  FUZZ_CHECK(dst != NULL);

  memcpy(dst, src, len);

  return dst;
}

/*
 * Only compare output that is meaningful under the
 * corresponding syntax conditions.
 */
#define SAME(f) FUZZ_CHECK(a->f == b->f)

static void check_same_weights(const h264_pred_weight_table* a, const h264_pred_weight_table* b, u32 chroma_array_type, u32 l0_count, u32 l1_count)
{
  FUZZ_CHECK(l0_count <= 32);
  FUZZ_CHECK(l1_count <= 32);

  SAME(luma_log2_weight_denom);

  if(chroma_array_type != 0)
    SAME(chroma_log2_weight_denom);

  for(u32 i = 0; i < l0_count; ++i)
  {
    SAME(luma_weight_l0_flag[i]);

    if(a->luma_weight_l0_flag[i])
    {
      SAME(luma_weight_l0[i]);
      SAME(luma_offset_l0[i]);
    }

    if(chroma_array_type != 0)
    {
      SAME(chroma_weight_l0_flag[i]);

      if(a->chroma_weight_l0_flag[i])
      {
        for(u32 j = 0; j < 2; ++j)
        {
          SAME(chroma_weight_l0[i][j]);
          SAME(chroma_offset_l0[i][j]);
        }
      }
    }
  }

  for(u32 i = 0; i < l1_count; ++i)
  {
    SAME(luma_weight_l1_flag[i]);

    if(a->luma_weight_l1_flag[i])
    {
      SAME(luma_weight_l1[i]);
      SAME(luma_offset_l1[i]);
    }

    if(chroma_array_type != 0)
    {
      SAME(chroma_weight_l1_flag[i]);

      if(a->chroma_weight_l1_flag[i])
      {
        for(u32 j = 0; j < 2; ++j)
        {
          SAME(chroma_weight_l1[i][j]);
          SAME(chroma_offset_l1[i][j]);
        }
      }
    }
  }
}

static void check_same_marking(const h264_dec_ref_pic_marking* a, const h264_dec_ref_pic_marking* b, bool idr)
{
  if(idr)
  {
    SAME(no_output_of_prior_pics_flag);
    SAME(long_term_reference_flag);
    return;
  }

  SAME(adaptive_ref_pic_marking_mode_flag);

  if(!a->adaptive_ref_pic_marking_mode_flag)
    return;

  SAME(mmco_count);

  FUZZ_CHECK(a->mmco_count <= H264_MAX_MMCO_COUNT);

  for(u32 i = 0; i < a->mmco_count; ++i)
  {
    const h264_mmco* x = &a->mmco[i];
    const h264_mmco* y = &b->mmco[i];

    FUZZ_CHECK(x->memory_management_control_operation == y->memory_management_control_operation);

    const u32 op = x->memory_management_control_operation;

    switch(op)
    {
      case 0:
      case 5:
        break;

      case 1:
        FUZZ_CHECK(x->difference_of_pic_nums_minus1 == y->difference_of_pic_nums_minus1);
        break;

      case 2:
        FUZZ_CHECK(x->long_term_pic_num == y->long_term_pic_num);
        break;

      case 3:
        FUZZ_CHECK(x->difference_of_pic_nums_minus1 == y->difference_of_pic_nums_minus1);

        FUZZ_CHECK(x->long_term_frame_idx == y->long_term_frame_idx);
        break;

      case 4:
        FUZZ_CHECK(x->max_long_term_frame_idx_plus1 == y->max_long_term_frame_idx_plus1);
        break;

      case 6:
        FUZZ_CHECK(x->long_term_frame_idx == y->long_term_frame_idx);
        break;

      default:
        fprintf(stderr, "Invalid MMCO: op=%u, index=%u, count=%u\n", (unsigned)op, (unsigned)i, (unsigned)a->mmco_count);
        abort();
    }
  }
}

static void check_same(const h264_slice_header* a, const h264_slice_header* b, u8 nal_unit_type, u8 nal_ref_idc)
{
  SAME(first_mb_in_slice);
  SAME(slice_type);
  SAME(pic_parameter_set_id);
  SAME(frame_num);

  FUZZ_CHECK(a->pic_parameter_set_id < H264_MAX_PPS_COUNT);

  const struct h264_picture_parameter_set* p = &pps_table[a->pic_parameter_set_id];

  FUZZ_CHECK(p->seq_parameter_set_id < H264_MAX_SPS_COUNT);

  const struct h264_sequence_parameter_set* s = &sps_table[p->seq_parameter_set_id];

  const u32 st = a->slice_type % 5;

  const bool idr   = nal_unit_type == 5;
  const bool is_p  = st == H264_SLICE_P;
  const bool is_b  = st == H264_SLICE_B;
  const bool is_i  = st == H264_SLICE_I;
  const bool is_sp = st == H264_SLICE_SP;
  const bool is_si = st == H264_SLICE_SI;

  bool field_pic = false;

  if(s->separate_colour_plane_flag)
    SAME(color_plane_id);

  if(!s->frame_mbs_only_flag)
  {
    SAME(field_pic_flag);

    field_pic = a->field_pic_flag != 0;

    if(field_pic)
      SAME(bottom_field_flag);
  }

  if(idr)
    SAME(idr_pic_id);

  if(s->pic_order_cnt_type == 0)
  {
    SAME(pic_order_cnt_lsb);

    if(p->bottom_field_pic_order_in_frame_present_flag && !field_pic)
    {
      SAME(delta_pic_order_cnt_bottom);
    }
  }

  if(s->pic_order_cnt_type == 1 && !s->delta_pic_order_always_zero_flag)
  {
    SAME(delta_pic_order_cnt[0]);

    if(p->bottom_field_pic_order_in_frame_present_flag && !field_pic)
    {
      SAME(delta_pic_order_cnt[1]);
    }
  }

  if(p->redundant_pic_cnt_present_flag)
    SAME(redundant_pic_cnt);

  if(is_b)
    SAME(direct_spatial_mv_pred_flag);

  u32 l0_count = 0;
  u32 l1_count = 0;

  if(is_p || is_sp || is_b)
  {
    SAME(num_ref_idx_active_override_flag);

    if(a->num_ref_idx_active_override_flag)
    {
      SAME(num_ref_idx_l0_active_minus1);

      FUZZ_CHECK(a->num_ref_idx_l0_active_minus1 < 32);

      l0_count = a->num_ref_idx_l0_active_minus1 + 1;

      if(is_b)
      {
        SAME(num_ref_idx_l1_active_minus1);

        FUZZ_CHECK(a->num_ref_idx_l1_active_minus1 < 32);

        l1_count = a->num_ref_idx_l1_active_minus1 + 1;
      }
    }
    else
    {
      l0_count = p->num_ref_idx_l0_default_active_minus1 + 1;

      if(is_b)
        l1_count = p->num_ref_idx_l1_default_active_minus1 + 1;
    }
  }

  if(!is_i && !is_si)
    SAME(ref_pic_list_modification_flag_l0);

  if(is_b)
    SAME(ref_pic_list_modification_flag_l1);

  /*
   * The current structure stores only one modification
   * opcode, not the complete modification sequence.
   *
   * Its precise meaning is therefore parser-specific.
   */

  const bool weighted = (p->weighted_pred_flag && (is_p || is_sp)) || (p->weighted_bipred_idc == 1 && is_b);

  if(weighted)
  {
    const u32 chroma_array_type = s->separate_colour_plane_flag ? 0 : s->chroma_format_idc;

    check_same_weights(&a->pred_weight_table, &b->pred_weight_table, chroma_array_type, l0_count, l1_count);
  }

  if(nal_ref_idc != 0)
  {
    check_same_marking(&a->dec_ref_pic_marking, &b->dec_ref_pic_marking, idr);
  }

  if(p->entropy_coding_mode_flag && !is_i && !is_si)
    SAME(cabac_init_idc);

  SAME(slice_qp_delta);

  if(is_sp)
    SAME(sp_for_switch_flag);

  if(is_sp || is_si)
    SAME(slice_qs_delta);

  if(p->deblocking_filter_control_present_flag)
  {
    SAME(disable_deblocking_filter_idc);

    if(a->disable_deblocking_filter_idc != 1)
    {
      SAME(slice_alpha_c0_offset_div2);
      SAME(slice_beta_offset_div2);
    }
  }
}

#undef SAME

static void build_tables(const u8 c[16], bool dangling)
{
  (void)dangling;

  memset(sps_table, 0, sizeof sps_table);
  memset(pps_table, 0, sizeof pps_table);

  static const u32 dims[] = {0, 1, 2, 7, 15, 31, 44, 63};

  for(u32 i = 0; i < H264_MAX_SPS_COUNT; ++i)
  {
    const u8* b = c + (i % 2) * 8;

    struct h264_sequence_parameter_set* s = &sps_table[i];

    s->seq_parameter_set_id = i;

    s->profile_idc = (b[0] & 1) ? H264_PROFILE_MAIN : H264_PROFILE_BASELINE;

    s->level_idc = 40;

    s->chroma_format_idc          = 1;
    s->separate_colour_plane_flag = 0;

    s->bit_depth_luma_minus8   = 0;
    s->bit_depth_chroma_minus8 = 0;

    s->qp_bd_offset_y = 0;
    s->qp_bd_offset_c = 0;

    s->pic_order_cnt_type = (b[0] >> 1) % 3;

    s->frame_mbs_only_flag = s->profile_idc == H264_PROFILE_BASELINE ? 1 : (b[0] >> 3) & 1;

    s->mb_adaptive_frame_field_flag = !s->frame_mbs_only_flag && ((b[0] >> 4) & 1);

    s->direct_8x8_inference_flag = 1;

    s->log2_max_frame_num_minus4 = b[1] % 13;

    if(s->pic_order_cnt_type == 0)
    {
      s->log2_max_pic_order_cnt_lsb_minus4 = (b[1] >> 4) % 13;

      s->max_pic_order_cnt_lsb = 1u << (s->log2_max_pic_order_cnt_lsb_minus4 + 4);
    }

    if(s->pic_order_cnt_type == 1)
    {
      s->delta_pic_order_always_zero_flag = (b[0] >> 5) & 1;
    }

    s->pic_width_in_mbs_minus1 = dims[b[3] & 7];

    s->pic_height_in_map_units_minus1 = dims[(b[3] >> 4) & 7];

    const u32 width = s->pic_width_in_mbs_minus1 + 1;

    const u32 height = (2u - s->frame_mbs_only_flag) * (s->pic_height_in_map_units_minus1 + 1);

    const u32 pic_size = width * height;

    const u32 dpb_frames = max_dpb_mbs_table[s->level_idc] / pic_size;

    s->max_dpb_frames = (u8)(dpb_frames > 16 ? 16 : dpb_frames);

    s->max_num_ref_frames = b[2] % ((u32)s->max_dpb_frames + 1);
  }

  for(u32 i = 0; i < H264_MAX_PPS_COUNT; ++i)
  {
    const u8* b = c + (i % 2) * 8;

    struct h264_picture_parameter_set* p = &pps_table[i];

    p->pic_parameter_set_id = i;
    p->seq_parameter_set_id = i % H264_MAX_SPS_COUNT;

    const struct h264_sequence_parameter_set* s = &sps_table[p->seq_parameter_set_id];

    const bool baseline = s->profile_idc == H264_PROFILE_BASELINE;

    p->entropy_coding_mode_flag = !baseline && (b[4] & 1);

    p->bottom_field_pic_order_in_frame_present_flag = (b[4] >> 1) & 1;

    p->weighted_pred_flag = !baseline && ((b[4] >> 2) & 1);

    p->weighted_bipred_idc = baseline ? 0 : (b[4] >> 3) % 3;

    p->deblocking_filter_control_present_flag = (b[4] >> 5) & 1;

    p->redundant_pic_cnt_present_flag = baseline && ((b[4] >> 6) & 1);

    p->constrained_intra_pred_flag = (b[4] >> 7) & 1;

    /*
     * Use defaults valid for both frame and field pictures.
     * Explicit slice-header overrides remain independently
     * controlled by the fuzzed payload.
     */
    p->num_ref_idx_l0_default_active_minus1 = b[5] & 15;

    p->num_ref_idx_l1_default_active_minus1 = b[5] >> 4;

    p->pic_init_qp_minus26 = (i32)(b[6] % 52) - 26;

    p->pic_init_qs_minus26 = (i32)(b[7] % 52) - 26;

    p->chroma_qp_index_offset = (i32)(b[7] % 25) - 12;

    p->second_chroma_qp_index_offset = p->chroma_qp_index_offset;

    /*
     * FMO and PPS extensions are not exercised.
     */
    p->num_slice_groups_minus1         = 0;
    p->transform_8x8_mode_flag         = 0;
    p->pic_scaling_matrix_present_flag = 0;
  }
}

int LLVMFuzzerTestOneInput(const u8* data, usize size);

int LLVMFuzzerTestOneInput(const u8* data, usize size)
{
  enum
  {
    CONFIG_SIZE = 17
  };

  if(size < CONFIG_SIZE)
    return 0;

  static const u8 nal_types[] = {1, 5, 1, 5, 1, 5, 0, 31};

  const u8 nal_unit_type = nal_types[data[0] & 7];

  const u8 nal_ref_idc = (data[0] >> 3) & 3;

  /*
   * Existing generator retained until its derived
   * fields and validity constraints are established.
   */
  build_tables(data + 1, false);

  memcpy(sps_snap, sps_table, sizeof sps_table);
  memcpy(pps_snap, pps_table, sizeof pps_table);

  const u8*   payload = data + CONFIG_SIZE;
  const usize len     = size - CONFIG_SIZE;

  u8* first  = copy_input(payload, len);
  u8* second = copy_input(payload, len);

  auto r1 = h264_parse_slice_header((sz_span){.ptr = first, .len = len}, sps_table, pps_table, nal_unit_type, nal_ref_idc);

  check_tables_unchanged();
  check_input_unchanged(first, payload, len);

  auto r2 = h264_parse_slice_header((sz_span){.ptr = second, .len = len}, sps_table, pps_table, nal_unit_type, nal_ref_idc);

  check_tables_unchanged();
  check_input_unchanged(second, payload, len);

  FUZZ_CHECK(sz_is_ok(r1) == sz_is_ok(r2));

  if(sz_is_ok(r1))
  {
    const h264_slice_header a = sz_value(r1);
    const h264_slice_header b = sz_value(r2);

    check_same(&a, &b, nal_unit_type, nal_ref_idc);
  }
  else
  {
    FUZZ_CHECK(r1.error == r2.error);
  }

  free(first);
  free(second);

  return 0;
}
