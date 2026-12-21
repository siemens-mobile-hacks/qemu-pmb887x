system_ss.add(when: 'CONFIG_IFX_MOD', if_true: files('mod.c'))
system_ss.add(when: 'CONFIG_IFX_ADC', if_true: files('adc/adc.c', 'adc/regs.c'))
system_ss.add(when: 'CONFIG_IFX_AFC', if_true: files('afc/afc.c', 'afc/regs.c'))
system_ss.add(when: 'CONFIG_IFX_CAPCOM', if_true: files('capcom/capcom.c', 'capcom/regs.c'))
system_ss.add(when: 'CONFIG_IFX_CGU', if_true: files('cgu/cgu.c', 'cgu/regs.c'))
system_ss.add(when: 'CONFIG_IFX_CIF', if_true: files('cif/cif.c', 'cif/regs.c'))
system_ss.add(when: 'CONFIG_IFX_DIF', if_true: files('dif/dif-v1.c', 'dif/dif-v2.c', 'dif/regs-v1.c', 'dif/regs-v2.c'))
system_ss.add(when: 'CONFIG_IFX_EBU', if_true: files('ebu/ebu.c', 'ebu/regs.c'))
system_ss.add(when: 'CONFIG_IFX_GPIO', if_true: files('gpio/gpio.c', 'gpio/regs.c'))
system_ss.add(when: 'CONFIG_IFX_GPRSCU', if_true: files('gprscu/gprscu.c', 'gprscu/regs.c'))
system_ss.add(when: 'CONFIG_IFX_GPTU', if_true: files('gptu/gptu.c', 'gptu/regs.c'))
system_ss.add(when: 'CONFIG_IFX_I2C', if_true: files('i2c/i2c-v1.c', 'i2c/i2c-v2.c', 'i2c/regs-v1.c', 'i2c/regs-v2.c'))
system_ss.add(when: 'CONFIG_IFX_KEYPAD', if_true: files('keypad/keypad.c', 'keypad/regs.c'))
system_ss.add(when: 'CONFIG_IFX_MMCI', if_true: files('mmci/mmci.c', 'mmci/regs.c'))
system_ss.add(when: 'CONFIG_IFX_MMICIF', if_true: files('mmicif/mmicif.c', 'mmicif/regs.c'))
system_ss.add(when: 'CONFIG_IFX_RTC', if_true: files('rtc/rtc.c', 'rtc/regs.c'))
system_ss.add(when: 'CONFIG_IFX_SCCU', if_true: files('sccu/sccu.c', 'sccu/regs.c'))
system_ss.add(when: 'CONFIG_IFX_SCU', if_true: files('scu/scu.c', 'scu/regs-v1.c', 'scu/regs-v2.c'))
system_ss.add(when: 'CONFIG_IFX_SIM', if_true: files('sim/sim.c', 'sim/regs.c'))
system_ss.add(when: 'CONFIG_IFX_SSC', if_true: files('ssc/ssc.c', 'ssc/regs.c'))
system_ss.add(when: 'CONFIG_IFX_STM', if_true: files('stm/stm.c', 'stm/regs.c'))
system_ss.add(when: 'CONFIG_IFX_TPU', if_true: files('tpu/tpu.c', 'tpu/regs.c'))
system_ss.add(when: 'CONFIG_IFX_USART', if_true: files('usart/usart.c', 'usart/regs.c'))
system_ss.add(when: 'CONFIG_IFX_USB', if_true: files('usb/usb.c', 'usb/regs.c'))
system_ss.add(when: 'CONFIG_IFX_USIF', if_true: files('usif/usif.c', 'usif/regs.c'))
system_ss.add(when: 'CONFIG_IFX_VIC', if_true: files('vic/vic.c', 'vic/regs.c'))

dsp_core_sources = files('dsp/core.c')
dsp_peripheral_sources = files(
  'dsp/peripheral.c',
  'dsp/peripheral/afe.c',
  'dsp/peripheral/baseband.c',
  'dsp/peripheral/channel-decoder.c',
  'dsp/peripheral/cipher.c',
  'dsp/peripheral/dsp.c',
  'dsp/peripheral/equalizer.c',
  'dsp/peripheral/i2s.c',
  'dsp/peripheral/i2s-tx.c',
  'dsp/peripheral/interrupt.c',
  'dsp/peripheral/mcs.c',
  'dsp/peripheral/modulator.c',
  'dsp/peripheral/ssc.c',
  'dsp/peripheral/timer1.c',
  'dsp/peripheral/timer2.c',
  'dsp/peripheral/unknown.c',
)

system_ss.add(when: 'CONFIG_IFX_DSP', if_true: dsp_core_sources + dsp_peripheral_sources + files(
  'dsp/configs.c',
  'dsp/dsp.c',
  'dsp/dsp-rom.c',
  'dsp/peripheral/regs.c',
  'dsp/regs.c',
  'dsp/runtime.c',
))
arm_common_ss.add(when: 'CONFIG_IFX_DSP', if_true: files('dsp/tcg.c'))

host_unit_tests += {
  'ifx-dsp-core': {
    'sources': files('dsp/tests/core.c') + dsp_core_sources,
    'dependencies': [glib],
  },
  'ifx-dsp-peripheral': {
    'sources': files('dsp/tests/peripheral.c', '../gsm/kasumi.c') + dsp_peripheral_sources,
    'dependencies': [glib],
  },
}

target_unit_tests += {
  'arm-softmmu': {
    'ifx-dsp-tcg': {
      'sources': files('dsp/tests/tcg.c'),
      'config': 'CONFIG_IFX_DSP',
    },
  },
}

arm_common_ss.add(when: 'CONFIG_PMB887X_SOC', if_true: files(
  'soc/pmb887x/brom.c',
  'soc/pmb887x/chips.c',
  'soc/pmb887x/pmb887x.c',
  'soc/pmb887x/tcm.c',
  'soc/pmb887x/timings/bus.c',
  'soc/pmb887x/timings/memory.c',
  'soc/pmb887x/unknown.c',
))
