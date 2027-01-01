gen = decodetree.process('insn.decode', extra_args: [
  '--decode', 'decode_insn',
  '--insnwidth', '16',
])

c166_ss = ss.source_set()
c166_ss.add(gen)
c166_ss.add(files(
  'cpu.c',
  'csfr.c',
  'interrupt.c',
  'mac.c',
  'op_helper.c',
  'translate.c',
))

c166_system_ss = ss.source_set()
c166_system_ss.add(files('machine.c'))

c166_common_system_ss = ss.source_set()
c166_common_system_ss.add(files(
  'gdbstub.c',
  'regs.c',
))

target_arch += {'c166': c166_ss}
target_system_arch += {'c166': c166_system_ss}
target_common_system_arch += {'c166': c166_common_system_ss}
