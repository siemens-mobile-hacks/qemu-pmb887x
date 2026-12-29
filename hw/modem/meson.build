system_ss.add(when: 'CONFIG_GSM_MODEM', if_true: files(
  'gsm-modem/at.c',
  'gsm-modem/charset.c',
  'gsm-modem/cmux.c',
  'gsm-modem/gsm-modem.c',
  'gsm-modem/gsm-modem-call.c',
  'gsm-modem/gsm-modem-general.c',
  'gsm-modem/gsm-modem-gprs.c',
  'gsm-modem/gsm-modem-network.c',
  'gsm-modem/gsm-modem-phonebook.c',
  'gsm-modem/gsm-modem-siemens.c',
  'gsm-modem/gsm-modem-sim.c',
  'gsm-modem/gsm-modem-sms.c',
  'gsm-modem/ppp.c',
  'gsm-modem/sim-access.c',
  'gsm-modem/sim-host.c',
))
system_ss.add(when: 'CONFIG_SX1_MODEM', if_true: files(
  'gsm-modem/sx1-modem.c',
  'gsm-modem/sx1-pcm.c',
  'gsm-modem/sx1-sound.c',
))
