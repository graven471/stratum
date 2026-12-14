cc = meson.get_compiler('c')

if cc.get_id() != 'clang'
  error('libFuzzer requires Clang')
endif

fuzz_c_args = [
  '-DFUZZING_BUILD_MODE_UNSAFE_FOR_PRODUCTION=1',
  '-march=native',
  '-fsanitize=fuzzer-no-link,address,undefined,unsigned-integer-overflow',
  '-fno-sanitize-recover=all',
  '-fno-omit-frame-pointer',
  '-O1',
  '-g',
]

fuzz_link_args = [
  '-fsanitize=fuzzer,address,undefined,unsigned-integer-overflow',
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
