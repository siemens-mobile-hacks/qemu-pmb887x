system_ss.add(when: 'CONFIG_TEAK', if_true: files(
  'cpu.c',
  'decode.c',
  'op_helper.c',
  'translate.c',
))

host_unit_tests += {
  'teak-decode': {
    'sources': files('tests/decode.c', 'decode.c'),
    'dependencies': [glib],
  },
}
