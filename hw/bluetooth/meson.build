system_ss.add(when: 'CONFIG_BRF6150', if_true: files('brf6150/brf6150.c', 'brf6150/regs.c'))
system_ss.add(when: 'CONFIG_HCI_TRANSPORT', if_true: files('hci-transport.c'))

bluez_src = get_option('bluez_src')
if host_os == 'linux' and bluez_src != '' and 'CONFIG_BTVIRT' in config_all_devices
  bluez_headers = include_directories(bluez_src, bluez_src / 'lib')
  btdev = static_library('btdev',
    bluez_src / 'emulator/btdev.c',
    bluez_src / 'emulator/vhci.c',
    bluez_src / 'src/shared/crypto.c',
    bluez_src / 'src/shared/ecc.c',
    bluez_src / 'src/shared/io-glib.c',
    bluez_src / 'src/shared/queue.c',
    bluez_src / 'src/shared/util.c',
    c_args: ['-DHAVE_LINUX_IF_ALG_H', '-DHAVE_SYS_RANDOM_H', '-DHAVE_GETRANDOM'],
    include_directories: bluez_headers,
    dependencies: glib,
    override_options: ['warning_level=0'])
  btvirt = declare_dependency(link_with: btdev, include_directories: include_directories(bluez_src, bluez_src / 'emulator', bluez_src / 'src/shared'))
  system_ss.add(when: 'CONFIG_BTVIRT', if_true: [files('btvirt.c', 'btvirt-timeout.c'), btvirt])
endif
