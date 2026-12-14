cc = meson.get_compiler('c')

if cc.get_id() != 'clang'
  error('libFuzzer requires Clang')
endif

fuzz_c_args = [
  '-DFUZZING_BUILD_MODE_UNSAFE_FOR_PRODUCTION=1',
  '-march=native',

  '-fsanitize=fuzzer-no-link,address,undefined,integer,local-bounds',
  '-fsanitize=unsigned-shift-base',
  '-fsanitize-address-use-after-scope',
  '-fsanitize-address-use-after-return=always',
  '-fno-sanitize-recover=all',

  '-fno-omit-frame-pointer',
  '-fno-optimize-sibling-calls',

  '-O1',
  '-g',
]

fuzz_link_args = [
  '-fsanitize=fuzzer,address,undefined,integer,local-bounds',
  '-fsanitize=unsigned-shift-base',
]

fuzz_targets = {
  'rtp': [
    'fuzz_rtp.c',
    '../../source/rtp/parser.c',
  ],
  'h264_sps': [
    'fuzz_h264_sps.c',
    '../../source/h264/h264.c',
  ],
  'h264_pps': [
    'fuzz_h264_pps.c',
    '../../source/h264/h264.c',
  ],
  'h264_slice_hdr': [
    'fuzz_h264_slice_hdr.c',
    '../../source/h264/h264.c',
  ],
  'arena': ['fuzz_arena.c', '../../source/sz/arena.h'],
  'vector': ['fuzz_vector.c', '../../source/sz/sz_vector.h'],
  'reader': ['fuzz_reader.c', '../../source/sz/sz_byte_reader.h'],
}

foreach name, sources : fuzz_targets
  executable(
    'fuzz_' + name,
    sources,
    include_directories: inc,
    c_args: fuzz_c_args,
    link_args: fuzz_link_args,
    install: false,
  )
endforeach
