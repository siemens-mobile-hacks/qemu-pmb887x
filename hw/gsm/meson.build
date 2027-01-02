system_ss.add(when: 'CONFIG_GSM_IQ_BUS', if_true: files('iq-bus.c'))
system_ss.add(when: 'CONFIG_GSM_NETWORK', if_true: files('gsm-network.c'))
system_ss.add(when: 'CONFIG_GSM_AIR', if_true: files('gsm-air.c'))
system_ss.add(when: 'CONFIG_GSM_KASUMI', if_true: files('kasumi.c'))
system_ss.add(when: 'CONFIG_GSM_GEA', if_true: files('gea.c'))
system_ss.add(when: 'CONFIG_GSM_CHANNELS', if_true: files('gsm-channels.c', 'gsm-tch-f.c'))
system_ss.add(when: 'CONFIG_GSM_CODING', if_true: files('gsm-amr.c', 'gsm-coding.c', 'gsm-fr.c', 'gsm-tch.c'))
system_ss.add(when: 'CONFIG_GSM_LAPDM', if_true: files('lapdm.c'))
system_ss.add(when: 'CONFIG_GSM_LLC', if_true: files('gsm-llc.c'))
system_ss.add(when: 'CONFIG_GSM_SS', if_true: files('gsm-ss.c'))
system_ss.add(when: 'CONFIG_GSM_CC', if_true: files('gsm-cc.c'))
system_ss.add(when: 'CONFIG_GSM_A5', if_true: files('a5.c'))
system_ss.add(when: 'CONFIG_GSM_MS', if_true: files(
  'ms/ms.c',
  'ms/l1/l1.c',
  'ms/l1/l1-sync.c',
  'ms/l1/l1-ccch.c',
  'ms/l1/l1-rach.c',
  'ms/l1/l1-ded.c',
  'ms/l1/l1-tch.c',
  'ms/l1/l1-pdch.c',
  'ms/l2/l2.c',
  'ms/rr/rr.c',
  'ms/rr/rr-si.c',
  'ms/rr/rr-select.c',
  'ms/mm/mm.c',
  'ms/sms/sms-cp.c',
  'ms/sms/sms-rp.c',
  'ms/ss/ss.c',
  'ms/cc/cc.c',
  'ms/gprs/rlcmac.c',
  'ms/gprs/llc.c',
  'ms/gprs/sndcp.c',
  'ms/gprs/gmm.c',
  'ms/gprs/sm.c',
))
system_ss.add(when: 'CONFIG_GSM_BTS', if_true: files(
  'bts/bts.c',
  'bts/l1.c',
  'bts/si.c',
  'bts/rr.c',
  'bts/tch.c',
  'bts/mm.c',
  'bts/ss.c',
  'bts/ussd.c',
  'bts/services.c',
  'bts/sms.c',
  'bts/smsc.c',
  'bts/cc.c',
  'bts/voice.c',
  'bts/peer.c',
  'bts/gprs.c',
  'bts/nat.c',
  'bts/operators.c',
  'bts/http.c',
  'bts/mmsc.c',
  'bts/push.c',
  'bts/wtp.c',
  'bts/wsp.c',
))
system_ss.add(when: 'CONFIG_GSM_OSMOTRX', if_true: files('gsm-osmotrx.c'))
system_ss.add(when: 'CONFIG_GSM_CELLS', if_true: files('gsm-cells.c'))
system_ss.add(when: 'CONFIG_BCM2141', if_true: files('bcm2141/bcm2141.c'))
system_ss.add(when: 'CONFIG_BRIGHT_6PLA', if_true: files('bright-6pla/bright-6pla.c', 'bright-6pla/regs.c'))
system_ss.add(when: 'CONFIG_HD15515X', if_true: files('hd15515x/hd15515x.c', 'hd15515x/regs.c'))
system_ss.add(when: 'CONFIG_PMB627X', if_true: files('pmb627x/pmb627x.c', 'pmb627x/regs.c'))
system_ss.add(when: 'CONFIG_RTR6250', if_true: files('rtr6250/rtr6250.c', 'rtr6250/regs.c'))
