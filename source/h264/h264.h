#pragma once

#include "rtp/parser.h"
#include "sz/arena.h"
#include "sz/log.h"
#include "sz/span.h"
#include "sz/sz_result.h"
#include "sz/sz_types.h"
#include <assert.h>
#include <sys/cdefs.h>

#ifdef DEBUG_BUILD
#include <stdio.h>
#endif

#define RTP_PT_H264 96

enum
{
  /* 7.4.2.1.1 The value of seq_parameter_set_id shall be in the range of 0 to 31, inclusive. */
  H264_MAX_SPS_COUNT = 32,
  /* 7.4.2.2 The value of seq_parameter_set_id shall be in the range of 0 to 255, inclusive. */
  H264_MAX_PPS_COUNT = 256,
  H264_MAX_MB_WIDTH  = 1055,
  H264_MAX_MB_HEIGHT = 1055,
};


/* ITU-T H.264, Table A-1 — Level limits */
static constexpr u32 max_dpb_mbs_table[256] = {
    [9]  = 396, /* Level 1b */
    [10] = 396, /* Level 1   */
    [11] = 900, /* Level 1.1 */
    [12] = 2376,
    [13] = 2376,
    [20] = 2376,
    [21] = 4752,
    [22] = 8100,
    [30] = 8100,
    [31] = 18000,
    [32] = 20480,
    [40] = 32768,
    [41] = 32768,
    [42] = 34816,
    [50] = 110400,
    [51] = 184320,
    [52] = 184320,
    [60] = 696320,
    [61] = 696320,
    [62] = 696320,
};

/* ITU-T H.264, Annex A, Table A-1 */
static constexpr u32 max_fs_table[63] = {/*  0– 9 */ 0, 0, 0, 0, 0, 0, 0, 0, 0, 99,
    /* 10–19 */ 99, 396, 396, 396, 0, 0, 0, 0, 0, 0,
    /* 20–29 */ 396, 792, 1620, 0, 0, 0, 0, 0, 0, 0,
    /* 30–39 */ 1620, 3600, 5120, 0, 0, 0, 0, 0, 0, 0,
    /* 40–49 */ 8192, 8192, 8704, 0, 0, 0, 0, 0, 0, 0,
    /* 50–59 */ 22080, 36864, 36864, 0, 0, 0, 0, 0, 0, 0,
    /* 60–62 */ 139264, 139264, 139264};

typedef enum h264_profile : u8
{
  H264_PROFILE_CAVLC_444_INTRA               = 44,
  H264_PROFILE_BASELINE                      = 66,
  H264_PROFILE_MAIN                          = 77,
  H264_PROFILE_SCALABLE_BASELINE             = 83,
  H264_PROFILE_SCALABLE_HIGH                 = 86,
  H264_PROFILE_EXTENDED                      = 88,
  H264_PROFILE_HIGH                          = 100,
  H264_PROFILE_HIGH_10                       = 110,
  H264_PROFILE_MULTIVIEW_HIGH                = 118,
  H264_PROFILE_HIGH_422                      = 122,
  H264_PROFILE_STEREO_HIGH                   = 128,
  H264_PROFILE_MFC_HIGH                      = 134,
  H264_PROFILE_MFC_DEPTH_HIGH                = 135,
  H264_PROFILE_MULTIVIEW_DEPTH_HIGH          = 138,
  H264_PROFILE_ENHANCED_MULTIVIEW_DEPTH_HIGH = 139,
  H264_PROFILE_HIGH_444_PREDICTIVE           = 244,
} h264_profile;

static_assert(sizeof(h264_profile) == 1);

struct h264_vui
{
  u8  video_full_range_flag;    /* u(1) */
  u8  colour_primaries;         /* u(1) */
  u8  transfer_characteristics; /* u(1) */
  u8  matrix_coefficients;      /* u(1) */
  u32 max_num_reorder_frames;   /* ue(v) */
  u32 max_dec_frame_buffering;  /* ue(v) */
};

struct h264_hrd_parameters
{
  u32 cpb_cnt_minus1;                          /* ue(v) */
  u32 bit_rate_value_minus1[32];               /* ue(v) */
  u32 cpb_size_value_minus1[32];               /* ue(v) */
  u8  bit_rate_scale;                          /* u(4) */
  u8  cpb_size_scale;                          /* u(4) */
  u8  dpb_output_delay_length_minus1;          /* u(5) */
  u8  time_offset_length;                      /* u(5) */
  u8  cbr_flag[32];                            /* u(1) */
  u8  initial_cpb_removal_delay_length_minus1; /* u(5) */
  u8  cpb_removal_delay_length_minus1;         /* u(5) */
};

// refer to H264 ITU-T specs 7.3.2.1.1 Sequence parameter set data syntax
struct h264_sequence_parameter_set
{
  u8   profile_idc;                          /* u(8) */
  u8   constraint_set_flags;                 /* 6x u(1) */
  u8   level_idc;                            /* u(8) */
  u8   separate_colour_plane_flag;           /* u(1) either 0 or 1 */
  u32  seq_parameter_set_id;                 /* ue(v) needs Exp-Golomb decoding */
  u32  chroma_format_idc;                    /* ue(v) */
  u32  bit_depth_luma_minus8;                /* ue(v) */
  u32  bit_depth_chroma_minus8;              /* ue(v) */
  u8   qpprime_y_zero_transform_bypass_flag; /* u(1) */
  u8   seq_scaling_matrix_present_flag;      /* u(1) */
  u8   scaling_list_4x4[6][16];
  u8   scaling_list_8x8[6][64];
  bool use_default_scaling_matrix_flag[12];
  u8   seq_scaling_list_present_flag[12];     /* u(1) */
  u8   delta_pic_order_always_zero_flag;      /* u(1) */
  u8   gaps_in_frame_num_value_allowed_flag;  /* u(1) */
  u8   vui_parameters_present_flag;           /* u(1) */
  u32  log2_max_frame_num_minus4;             /* ue(v) */
  u32  pic_order_cnt_type;                    /* ue(v) */
  u32  log2_max_pic_order_cnt_lsb_minus4;     /* ue(v) */
  i32  offset_for_non_ref_pic;                /* se(v) */
  i32  offset_for_top_to_bottom_field;        /* se(v) */
  u32  num_ref_frames_in_pic_order_cnt_cycle; /* ue(v) */
  i32  offset_for_ref_frame[256];             /* se(v) */
  u32  max_num_ref_frames;                    /* ue(v) */
  u32  pic_width_in_mbs_minus1;               /* ue(v) */
  u32  pic_height_in_map_units_minus1;        /* ue(v) */
  u8   frame_mbs_only_flag;                   /* u(1) */
  u8   mb_adaptive_frame_field_flag;          /* u(1) */
  u8   direct_8x8_inference_flag;             /* u(1) */
  u8   frame_cropping_flag;                   /* u(1) */
  u32  frame_crop_left_offset;                /* ue(v) */
  u32  frame_crop_right_offset;               /* ue(v) */
  u32  frame_crop_top_offset;                 /* ue(v) */
  u32  frame_crop_bottom_offset;              /* ue(v) */
  bool vui_present;
  /* Derived variables (not encoded in the bitstream) */
  u8              max_dpb_frames;
  i32             qp_bd_offset_y;
  i32             qp_bd_offset_c;
  u32             max_pic_order_cnt_lsb;
  u32             max_frame_num;
  i64             expected_delta_per_pic_order_cnt_cycle;
  struct h264_vui vui;
};

// refer to H264 ITU-T specs 7.3.2.2 Picture parameter set RBSP syntax
struct h264_picture_parameter_set
{
  u32 pic_parameter_set_id;                         /* ue(v) */
  u32 seq_parameter_set_id;                         /* ue(v) */
  u8  entropy_coding_mode_flag;                     /* u(1) */
  u8  bottom_field_pic_order_in_frame_present_flag; /* u(1) */
  u8  weighted_pred_flag;                           /* u(1) */
  u8  weighted_bipred_idc;                          /* u(2) */
  u32 num_slice_groups_minus1;                      /* ue(v) */
  u32 pic_size_in_map_units_minus1;                 /* ue(v) */
  /* i am not storing slice_group_id[i] cause i am not decoding FMO stuffs */
  u32  num_ref_idx_l0_default_active_minus1;   /* ue(v) */
  u32  num_ref_idx_l1_default_active_minus1;   /* ue(v) */
  i32  pic_init_qp_minus26;                    /* se(v) */
  i32  pic_init_qs_minus26;                    /* se(v) */
  i32  chroma_qp_index_offset;                 /* se(v) */
  u8   deblocking_filter_control_present_flag; /* u(1) */
  u8   constrained_intra_pred_flag;            /* u(1) */
  u8   redundant_pic_cnt_present_flag;         /* u(1) */
  u8   transform_8x8_mode_flag;                /* u(1) */
  i32  second_chroma_qp_index_offset;          /* se(v) */
  u8   pic_scaling_list_present_flag[12];      /* u(1) */
  u8   pic_scaling_matrix_present_flag;        /* u(1) */
  u8   scaling_list4x4[6][16];
  u8   scaling_list8x8[6][64];
  bool use_default_scaling_matrix_4x4_flag[6];
  bool use_default_scaling_matrix_8x8_flag[6];
};

typedef struct h264_pred_weight_table
{
  u32 luma_log2_weight_denom;   /* ue(v) */
  u32 chroma_log2_weight_denom; /* ue(v) */

  /* Reference picture list 0 */
  u8  luma_weight_l0_flag[32];   /* u(1) */
  i32 luma_weight_l0[32];        /* se(v) */
  i32 luma_offset_l0[32];        /* se(v) */
  u8  chroma_weight_l0_flag[32]; /* u(1) */
  i32 chroma_weight_l0[32][2];   /* se(v) */
  i32 chroma_offset_l0[32][2];   /* se(v) */

  /* Reference picture list 1 */
  u8  luma_weight_l1_flag[32];   /* u(1) */
  i32 luma_weight_l1[32];        /* se(v) */
  i32 luma_offset_l1[32];        /* se(v) */
  u8  chroma_weight_l1_flag[32]; /* u(1) */
  i32 chroma_weight_l1[32][2];   /* se(v) */
  i32 chroma_offset_l1[32][2];   /* se(v) */
} h264_pred_weight_table;

static_assert(sizeof(h264_pred_weight_table) == 1672);
static_assert(alignof(h264_pred_weight_table) == 4);

#define H264_MAX_MMCO_COUNT 66

typedef struct h264_mmco
{
  u32 memory_management_control_operation; /* ue(v) */
  u32 difference_of_pic_nums_minus1;       /* ue(v) */
  u32 long_term_pic_num;                   /* ue(v) */
  u32 long_term_frame_idx;                 /* ue(v) */
  u32 max_long_term_frame_idx_plus1;       /* ue(v) */
  u8  adaptive_ref_pic_marking_mode_flag;  /* u(1) */
} h264_mmco;

typedef struct h264_dec_ref_pic_marking
{
  union
  {
    /* IDR picture */
    struct
    {
      u8 no_output_of_prior_pics_flag; /* u(1) */
      u8 long_term_reference_flag;     /* u(1) */
    };
    /* Non-IDR picture */
    u8 adaptive_ref_pic_marking_mode_flag; /* u(1) */
  };
  u8               mmco_count;
  struct h264_mmco mmco[H264_MAX_MMCO_COUNT];
} h264_dec_ref_pic_marking;

typedef struct h264_slice_header
{
  u32                             first_mb_in_slice;                 /* ue(v) */
  u32                             slice_type;                        /* ue(v) */
  u32                             pic_parameter_set_id;              /* ue(v) */
  u32                             frame_num;                         /* u(v) */
  u32                             idr_pic_id;                        /* ue(v) */
  u32                             pic_order_cnt_lsb;                 /* u(v) */
  i32                             delta_pic_order_cnt_bottom;        /* se(v) */
  i32                             delta_pic_order_cnt[2];            /* se(v) */
  u32                             redundant_pic_cnt;                 /* ue(v) */
  u32                             num_ref_idx_l0_active_minus1;      /* ue(v) */
  u32                             num_ref_idx_l1_active_minus1;      /* ue(v) */
  u32                             cabac_init_idc;                    /* ue(v) */
  i32                             slice_qp_delta;                    /* se(v) */
  u8                              direct_spatial_mv_pred_flag;       /* u(1) */
  u8                              num_ref_idx_active_override_flag;  /* u(1) */
  u8                              sp_for_switch_flag;                /* u(1) */
  u8                              ref_pic_list_modification_flag_l0; /* u(1) */
  i32                             slice_qs_delta;                    /* se(v) */
  u32                             disable_deblocking_filter_idc;     /* ue(v) */
  i32                             slice_alpha_c0_offset_div2;        /* se(v) */
  i32                             slice_beta_offset_div2;            /* se(v) */
  u32                             slice_group_change_cycle;          /* u(v) */
  u32                             modification_of_pic_nums_idc;      /* ue(v) */
  u16                             color_plane_id;                    /* u(2) */
  u8                              field_pic_flag;                    /* u(1) */
  u8                              bottom_field_flag;                 /* u(1) */
  u8                              ref_pic_list_modification_flag_l1; /* u(1) */
  bool                            has_mmco5;                         /* derived */
  struct h264_pred_weight_table   pred_weight_table;
  struct h264_dec_ref_pic_marking dec_ref_pic_marking;
} h264_slice_header;

enum h264_slice_type
{
  H264_SLICE_P  = 0,
  H264_SLICE_B  = 1,
  H264_SLICE_I  = 2,
  H264_SLICE_SP = 3,
  H264_SLICE_SI = 4,
};

typedef struct h264_poc
{
  i32 top;    /* TopFieldOrderCnt */
  i32 bottom; /* BottomFieldOrderCnt */
} h264_poc;

typedef enum : u8
{
  H264_REFERENCE_NONE = 0,
  H264_REFERENCE_SHORT,
  H264_REFERENCE_LONG
} h264_reference_type;

constexpr u32 H264_DPB_MAX_FRAMES = 16;                      /* spec limit */
constexpr u32 H264_DPB_MAX_SLOTS  = H264_DPB_MAX_FRAMES + 1; /* + current */

struct h264_dpb_slot
{
  struct h264_poc     poc;       /* output ordering */
  u32                 frame_num; /* reference picture numbering */
  i32                 frame_num_wrap;
  h264_reference_type reference; /* none, short, long */
  bool                needed_for_output;
  u8                  long_term_frame_idx;
};

struct h264_dpb
{
  struct h264_dpb_slot slots[H264_DPB_MAX_SLOTS];
  i32                  max_long_term_frame_idx;
};

static __always_inline void h264_dpb_mark_all_unused_for_ref(struct h264_dpb* dpb)
{
  for(u32 i = 0; i < H264_DPB_MAX_SLOTS; ++i)
    dpb->slots[i].reference = H264_REFERENCE_NONE;
}

static __always_inline bool h264_dpb_image_in_use(const struct h264_dpb* dpb, u32 index)
{
  assert(index < H264_DPB_MAX_SLOTS);

  const struct h264_dpb_slot* slot = &dpb->slots[index];
  return slot->reference != H264_REFERENCE_NONE || slot->needed_for_output;
}

static inline u32 h264_dpb_count_ref_pics(const struct h264_dpb* dpb)
{
  u32 count = 0;
  for(u32 i = 0; i < H264_DPB_MAX_SLOTS; ++i)
  {
    if(dpb->slots[i].reference != H264_REFERENCE_NONE)
      ++count;
  }

  return count;
}

static inline struct h264_dpb_slot* h264_dpb_get_short_ref_by_pic_num(struct h264_dpb* dpb, const i32 pic_num)
{
  for(u32 i = 0; i < H264_DPB_MAX_SLOTS; ++i)
  {
    struct h264_dpb_slot* slot = &dpb->slots[i];
    if(slot->reference == H264_REFERENCE_SHORT && slot->frame_num_wrap == pic_num)
      return slot;
  }

  SZ_DEBUG_LOG("short term pic %d not found", pic_num);

  return nullptr;
}

static __always_inline struct h264_dpb_slot* h264_dpb_get_long_ref_by_pic_num(struct h264_dpb* dpb,
    const i32 long_term_pic_num)
{
  for(u32 i = 0; i < H264_DPB_MAX_SLOTS; ++i)
  {
    struct h264_dpb_slot* slot = &dpb->slots[i];
    if(slot->reference == H264_REFERENCE_LONG && slot->long_term_frame_idx == long_term_pic_num)
      return slot;
  }

  SZ_DEBUG_LOG("long term pic %d not found", long_term_pic_num);

  return nullptr;
}

static inline struct h264_dpb_slot* h264_dpb_get_lowest_frame_num_wrap_short_ref_pic(struct h264_dpb* dbp)
{
  struct h264_dpb_slot* slot = nullptr;

  for(u32 i = 0; i < H264_DPB_MAX_SLOTS; ++i)
  {
    if(dbp->slots[i].reference == H264_REFERENCE_SHORT
        && (!slot || dbp->slots[i].frame_num_wrap < slot->frame_num_wrap))
      slot = &dbp->slots[i];
  }

  return slot;
}

static __always_inline i32 h264_dpb_find_free(const struct h264_dpb* dpb)
{
  for(u32 i = 0; i < H264_DPB_MAX_SLOTS; ++i)
  {
    if(dpb->slots[i].reference == H264_REFERENCE_NONE && !dpb->slots[i].needed_for_output)
      return (i32)i;
  }

  return -1;
}

/* (todo): currently this has some duplicates handle that later */
struct h264_decoder
{
  struct h264_sequence_parameter_set sps[H264_MAX_SPS_COUNT];
  struct h264_picture_parameter_set  pps[H264_MAX_PPS_COUNT];

  const struct h264_sequence_parameter_set* active_sps;
  const struct h264_picture_parameter_set*  active_pps;

  struct sz_arena bitstream_arena;
  struct sz_arena metadata_arena;

  /* picture being assembled */
  struct h264_picture
  {
    u8*   bitstream;
    usize bitstream_size;
    usize bitstream_capacity;

    u32* slice_offsets;
    u32  slice_count;
    u32  slice_capacity;
    u32  rtp_timestamp;

    u16 frame_num;
    u16 idr_pic_id;

    u8 picture_parameter_set_id;
    u8 sequence_parameter_set_id;
    u8 idr_pic_flag;
    u8 bottom_field_flag;
    u8 field_pic_flag;
    u8 is_intra;
    u8 is_reference;
    u8 complementary_field_pair;
    u8 idr;
    u8 nal_ref_idc;

    i32             pic_order_cnt_msb;
    u32             pic_order_cnt_lsb;
    i32             frame_num_offset;
    struct h264_poc poc;
  } current_picture;

  /* last picture that went through POC */
  struct h264_poc_state
  {
    i32  prev_pic_order_cnt_msb;
    i32  prev_pic_order_cnt_lsb;
    i32  prev_frame_num_offset;
    i32  prev_ref_top_poc;
    u32  prev_frame_num;
    bool prev_ref_has_mmco5;
    bool prev_has_mmco5;
    bool prev_ref_bottom_field_flag;
    bool prev_ref_top_field_order_cnt;
  } h264_poc_state;

  /* last seen slice */
  struct h264_prev_slice_info
  {
    u32 pic_order_cnt_type;
    u32 pic_parameter_set_id;
    u32 idr_pic_id;
    u32 pic_order_cnt_lsb;
    u32 frame_num;
    u32 slice_type;
    i32 delta_pic_order_cnt[2];
    i32 delta_pic_order_cnt_bottom;
    u8  field_pic_flag;
    u8  nal_ref_idc;
    u8  idr_pic_flag;
    u8  bottom_field_flag;
  } prev_slice_info;

  struct h264_dec_ref_pic_marking current_marking;
  struct h264_dpb                 dpb;
  bool                            current_has_mmco5;
};


typedef enum
{
  SZ_H264_UNSET = 0,  // zero-init default, never returned on purpose
  SZ_H264_OK,
  SZ_H264_NOT_IMPLEMENTED,
  SZ_H264_INTERNAL_ERROR,
  SZ_H264_MEMORY_ERROR,
  SZ_H264_ERR_OUT_OF_MEMORY,

  SZ_H264_INVALID_SYNTAX,

  SZ_H264_ERR_INVALID_ARGUMENT,

  SZ_H264_ERR_TRUNCATED,            // bitreader ran off the end
  SZ_H264_ERR_BAD_NAL,              // forbidden_zero_bit set, or wrong nal_unit_type
  SZ_H264_ERR_OUT_OF_RANGE,         // sps_id > 31, log2_* > 12, cpb_cnt_minus1 > 31, ...
  SZ_H264_ERR_UNSUPPORTED_PROFILE,  // not 66/77/88/100 etc.
  SZ_H264_ERR_UNSUPPORTED_CHROMA,   // 4:2:2 / 4:4:4 / separate colour planes
  SZ_H264_ERR_UNSUPPORTED_BIT_DEPTH,
  SZ_H264_ERR_UNSUPPORTED_SCALING,  // seq_scaling_matrix_present_flag with no parser yet
  SZ_H264_ERR_BAD_REF_FRAMES,       // num_ref_frames_in_pic_order_cnt_cycle > 255, or
                                    // max_num_ref_frames too big
  SZ_H264_ERR_BAD_DIMENSIONS,       // zero size, crop larger than the picture
  SZ_H264_ERR_BAD_VUI,
  SZ_H264_UNSUPPORTED_FMO,
  SZ_H264_UNSUPPORTED_FEATURE,
  SZ_H264_ERR_MISSING_PARAMETER_SET,  // slice references an SPS/PPS
} h264_result;

static inline const char* h264_result_str(h264_result r)
{
  switch(r)
  {
#define C(x)                                                                                       \
  case x:                                                                                          \
    return #x;
    C(SZ_H264_UNSET)
    C(SZ_H264_OK)
    C(SZ_H264_NOT_IMPLEMENTED)
    C(SZ_H264_ERR_INVALID_ARGUMENT)
    C(SZ_H264_INTERNAL_ERROR)
    C(SZ_H264_MEMORY_ERROR)
    C(SZ_H264_ERR_OUT_OF_MEMORY)
    C(SZ_H264_INVALID_SYNTAX)
    C(SZ_H264_ERR_TRUNCATED)
    C(SZ_H264_ERR_BAD_NAL)
    C(SZ_H264_UNSUPPORTED_FMO)
    C(SZ_H264_UNSUPPORTED_FEATURE)
    C(SZ_H264_ERR_OUT_OF_RANGE)
    C(SZ_H264_ERR_UNSUPPORTED_PROFILE)
    C(SZ_H264_ERR_UNSUPPORTED_CHROMA)
    C(SZ_H264_ERR_UNSUPPORTED_BIT_DEPTH)
    C(SZ_H264_ERR_UNSUPPORTED_SCALING)
    C(SZ_H264_ERR_BAD_REF_FRAMES)
    C(SZ_H264_ERR_BAD_DIMENSIONS)
    C(SZ_H264_ERR_BAD_VUI)
    C(SZ_H264_ERR_MISSING_PARAMETER_SET)
#undef C
  }
  return "SZ_H264_UNKNOWN";
}

typedef struct h264_decoder_config
{
  struct sz_arena_config bitstream_cfg;
  struct sz_arena_config metadata_cfg;
  /* more stuffs */
} h264_decoder_config;

sz_define_void_result(h264_void_result, h264_result);
sz_define_result(h264_sps_result, struct h264_sequence_parameter_set, h264_result);
sz_define_result(h264_pps_result, struct h264_picture_parameter_set, h264_result);
sz_define_result(h264_slice_result, h264_slice_header*, h264_result);
sz_define_result(h264_decoder_result, struct h264_decoder, h264_result);

sz_no_discard h264_decoder_result h264_decoder_init(struct h264_decoder_config* cfg);
void                              h264_decoder_destroy(struct h264_decoder* self);

sz_no_discard h264_sps_result h264_parse_sps(sz_span data);
sz_no_discard h264_pps_result h264_parse_pps(sz_span data,
    const struct h264_sequence_parameter_set         sps_table[H264_MAX_SPS_COUNT]);

sz_no_discard h264_void_result h264_parse_slice_header(sz_span data,
    struct h264_decoder*                                       decoder,
    const u8                                                   nal_unit_type,
    const u8                                                   nal_ref_idc,
    struct h264_slice_header*                                  out);

sz_no_discard h264_result h264_process_rtp_packet(struct h264_decoder* decoder, const struct rtp_packet* packet);
