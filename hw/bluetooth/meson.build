system_ss.add(when: 'CONFIG_BRF6150', if_true: files('brf6150/brf6150.c', 'brf6150/regs.c'))
system_ss.add(when: 'CONFIG_HCI_TRANSPORT', if_true: files('hci-transport.c'))

system_ss.add(when: 'CONFIG_BT_CLASSIC', if_true: files('bt-classic.c', 'bt-radio.c'))
system_ss.add(when: 'CONFIG_HCI_VIRTUAL', if_true: files('hci-virtual.c'))

if host_os == 'linux'
  system_ss.add(when: 'CONFIG_BT_VHCI', if_true: files('vhci.c'))
  system_ss.add(when: 'CONFIG_HCI_LINUX', if_true: files('hci-linux.c'))
endif
