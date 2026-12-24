xtensa_ss = ss.source_set()

xtensa_cores = fs.read('cores.list')
xtensa_ss.add(files(xtensa_cores.strip().split('\n')))

xtensa_ss.add(files(
  'cpu.c',
  'exc_helper.c',
  'fpu_helper.c',
  'gdbstub.c',
  'helper.c',
  'hifi_helper.c',
  'op_helper.c',
  'translate.c',
  'win_helper.c',
  'xtensa-isa.c',
))

xtensa_system_ss = ss.source_set()
xtensa_system_ss.add(files(
  'device_cpu.c',
  'dbg_helper.c',
  'mmu_helper.c',
  'monitor.c',
  'xtensa-semi.c',
))

target_arch += {'xtensa': xtensa_ss}
target_system_arch += {'xtensa': xtensa_system_ss}

# Xtensa cores of devices in machines of another architecture
xtensa_device_config = configuration_data()
xtensa_device_config.set('CONFIG_SOFTMMU', 1)
xtensa_device_config.set('CONFIG_SYSTEM_ONLY', 1)
xtensa_device_config.set('CONFIG_TCG', 1)
xtensa_device_config.set('TARGET_ARCH', 'XTENSA')
xtensa_device_config.set('TARGET_ARCH_VARIANT', 'XTENSA')
xtensa_device_config.set('TARGET_BIG_ENDIAN', 0)
xtensa_device_config.set('TARGET_LONG_BITS', 32)
xtensa_device_config.set_quoted('TARGET_NAME', 'xtensa')
xtensa_device_config.set('TARGET_NOT_USING_LEGACY_LDST_PHYS_API', 1)
xtensa_device_config.set('TARGET_PAGE_BITS_VARY', 1)
xtensa_device_config.set('TARGET_XTENSA', 1)
configure_file(output: 'xtensa-device-config-target.h', configuration: xtensa_device_config)

libxtensa_device = static_library(
  'xtensa-device',
  genh,
  files(
    'core-t1050.c',
    'cpu.c',
    'dbg_helper.c',
    'device_cpu.c',
    'exc_helper.c',
    'fpu_helper.c',
    'gdbstub.c',
    'helper.c',
    'hifi_helper.c',
    'mmu_helper.c',
    'op_helper.c',
    'translate.c',
    'win_helper.c',
    'xtensa-isa.c',
    'xtensa-semi.c',
    '../../disas/xtensa.c',
    '../../hw/xtensa/pic_cpu.c',
  ),
  c_args: [
    '-DCOMPILING_PER_TARGET',
    '-DCONFIG_TARGET="target/xtensa/xtensa-device-config-target.h"',
    '-DTARGET_ARCH_PREFIX=target_xtensa',
  ],
  include_directories: include_directories('.'),
  build_by_default: false,
)
system_ss.add(when: 'CONFIG_XTENSA_DEVICE', if_true: declare_dependency(
  objects: libxtensa_device.extract_all_objects(recursive: false),
))
