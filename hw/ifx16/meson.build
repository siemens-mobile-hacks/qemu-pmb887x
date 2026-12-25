c166_ss = ss.source_set()
c166_ss.add(when: 'CONFIG_C166_SOC', if_true: files(
  'mod.c',
  'asc0/asc0.c', 'asc0/regs.c',
  'gpt/gpt.c', 'gpt/regs.c',
  'itc/itc.c', 'itc/regs.c',
  'pec/pec-v1.c', 'pec/pec-v2.c', 'pec/regs-v1.c', 'pec/regs-v2.c', 'pec/transfer.c',
  'soc/chips.c', 'soc/soc.c',
  'wdt/regs.c', 'wdt/wdt.c',
))
c166_ss.add(when: 'CONFIG_C166_TEST', if_true: files(
  'c166-test/c166-test.c',
  'c166-test/loader.c',
  'c166-test/sfr-storage.c',
))

hw_arch += {'c166': c166_ss}
