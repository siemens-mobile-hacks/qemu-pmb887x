c166_ss = ss.source_set()
c166_ss.add(when: 'CONFIG_C166_SOC', if_true: files(
  'mod.c',
  'cgu/cgu.c', 'cgu/regs.c',
  'ebu/ebu.c', 'ebu/regs.c',
  'gpt/gpt.c', 'gpt/regs.c',
  'i2c/i2c.c', 'i2c/regs.c',
  'intr-ext/intr-ext.c', 'intr-ext/regs.c',
  'itc/itc.c', 'itc/regs.c',
  'keypad/keypad.c', 'keypad/regs.c',
  'pec/pec-v1.c', 'pec/pec-v2.c', 'pec/regs-v1.c', 'pec/regs-v2.c', 'pec/transfer.c',
  'port/port.c', 'port/regs.c',
  'scu/regs.c', 'scu/scu.c',
  'soc/chips.c', 'soc/soc.c', 'soc/unknown.c',
  'wdt/regs.c', 'wdt/wdt.c',
  'xbus/regs.c', 'xbus/xbus.c',
))
c166_ss.add(when: 'CONFIG_C166_TEST', if_true: files(
  'c166-test/c166-test.c',
  'c166-test/loader.c',
  'c166-test/sfr-storage.c',
))

hw_arch += {'c166': c166_ss}
