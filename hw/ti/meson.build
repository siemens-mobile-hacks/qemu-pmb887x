system_ss.add(when: 'CONFIG_TI_CLKM', if_true: files('clkm/clkm.c', 'clkm/regs.c'))
system_ss.add(when: 'CONFIG_TI_CONFIG', if_true: files('config/config.c', 'config/regs.c'))
system_ss.add(when: 'CONFIG_TI_DPLL', if_true: files('dpll/dpll.c', 'dpll/regs.c'))
system_ss.add(when: 'CONFIG_TI_DSP_CLKM', if_true: files('dsp-clkm/dsp-clkm.c', 'dsp-clkm/regs.c'))
system_ss.add(when: 'CONFIG_TI_DMA', if_true: files('dma/dma.c', 'dma/regs.c'))
system_ss.add(when: 'CONFIG_TI_GPIO', if_true: files('gpio/gpio.c', 'gpio/regs.c'))
system_ss.add(when: 'CONFIG_TI_IH', if_true: files('ih/ih.c', 'ih/regs.c'))
system_ss.add(when: 'CONFIG_TI_LCDC', if_true: files('lcdc/lcdc.c', 'lcdc/regs.c'))
system_ss.add(when: 'CONFIG_TI_MCBSP', if_true: files('mcbsp/mcbsp.c', 'mcbsp/regs.c'))
system_ss.add(when: 'CONFIG_TI_MMC', if_true: files('mmc/mmc.c', 'mmc/regs.c'))
system_ss.add(when: 'CONFIG_TI_MPUIO', if_true: files('mpuio/mpuio.c', 'mpuio/regs.c'))
system_ss.add(when: 'CONFIG_TI_TC', if_true: files('tc/tc.c', 'tc/regs.c'))
system_ss.add(when: 'CONFIG_TI_TIPB', if_true: files('tipb.c'))
system_ss.add(when: 'CONFIG_TI_TIMER', if_true: files('timer/timer.c', 'timer/regs.c'))
system_ss.add(when: 'CONFIG_TI_TIMER32K', if_true: files('timer32k/timer32k.c', 'timer32k/regs.c'))
system_ss.add(when: 'CONFIG_TI_UART', if_true: files('uart/uart.c', 'uart/regs.c'))
system_ss.add(when: 'CONFIG_TI_UART_TIPB_SWITCH', if_true: files('uart-tipb-switch/uart-tipb-switch.c', 'uart-tipb-switch/regs.c'))
system_ss.add(when: 'CONFIG_TI_ULPD', if_true: files('ulpd/ulpd.c', 'ulpd/regs.c'))
system_ss.add(when: 'CONFIG_TI_WDT', if_true: files('wdt/wdt.c', 'wdt/regs.c'))

arm_common_ss.add(when: 'CONFIG_OMAP310_SOC', if_true: files(
  'soc/omap310/chips.c',
  'soc/omap310/omap310.c',
))
