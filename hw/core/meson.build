# core qdev-related obj files, also used by *-user and unit tests
hwcore_ss.add(files(
  'bus-port.c',
  'bus.c',
  'gpio.c',
  'qdev-properties.c',
  'qdev.c',
  'resetcontainer.c',
  'resettable.c',
  'vmstate-if.c',
  # irq.c needed for qdev GPIO handling:
  'irq.c',
  'clock.c',
  'qdev-clock.c',
))

common_ss.add(files('cpu-common.c'))
common_ss.add(files('machine-smp.c'))
system_ss.add(when: 'CONFIG_FITLOADER', if_true: files('loader-fit.c'))
system_ss.add(when: 'CONFIG_GENERIC_LOADER', if_true: files('generic-loader.c'))
system_ss.add(when: 'CONFIG_GUEST_LOADER', if_true: files('guest-loader.c'))
system_ss.add(when: 'CONFIG_OR_IRQ', if_true: files('or-irq.c'))
system_ss.add(when: 'CONFIG_WIRED_AND', if_true: files('wired-and.c'))
system_ss.add(when: 'CONFIG_PLATFORM_BUS', if_true: files('platform-bus.c'))
system_ss.add(when: 'CONFIG_PTIMER', if_true: files('ptimer.c'))
system_ss.add(when: 'CONFIG_REGISTER', if_true: files('register.c'))
system_ss.add(when: 'CONFIG_SPLIT_IRQ', if_true: files('split-irq.c'))
system_ss.add(when: 'CONFIG_BASE_SOC', if_true: files('base-soc.c'))
system_ss.add(when: 'CONFIG_PIN_NET', if_true: files('pin-net.c'))
system_ss.add(when: 'CONFIG_PINMUX', if_true: files('pinmux.c'))
system_ss.add(when: 'CONFIG_PIN_GROUP', if_true: files('pin-group.c'))
system_ss.add(when: 'CONFIG_MEMORY_BUS', if_true: files('memory-bus.c'))
system_ss.add(when: 'CONFIG_AND_GATE', if_true: files('and-gate.c'))
system_ss.add(when: 'CONFIG_TRISTATE_BUFFER', if_true: files('tristate-buffer.c'))
system_ss.add(when: 'CONFIG_OSCILLATOR', if_true: files('oscillator.c'))
system_ss.add(when: 'CONFIG_XILINX_AXI', if_true: files('stream.c'))
system_ss.add(when: 'CONFIG_PLATFORM_BUS', if_true: files('sysbus-fdt.c'))
system_ss.add(when: 'CONFIG_EIF', if_true: [files('eif.c'), zlib, libcbor, gnutls])
system_ss.add(files(
  'cpu-system.c',
  'fw-path-provider.c',
  'hotplug.c',
  'loader.c',
  'machine-qmp-cmds.c',
  'machine.c',
  'nmi.c',
  'null-machine.c',
  'numa.c',
  'qdev-fw.c',
  'qdev-hotplug.c',
  'qdev-properties-system.c',
  'reset.c',
  'sysbus.c',
  'vm-change-state-handler.c',
  'clock-vmstate.c',
))
if have_hmp
  system_ss.add(files('machine-hmp-cmds.c'))
endif
user_ss.add(files(
  'cpu-user.c',
  'qdev-user.c',
))
