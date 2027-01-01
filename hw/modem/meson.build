system_ss.add(when: 'CONFIG_GSM_CHARSET', if_true: files('charset.c'))
system_ss.add(when: 'CONFIG_GSM_MODEM', if_true: files(
  'gsm-modem/at.c',
  'gsm-modem/cmux.c',
  'gsm-modem/gsm-modem.c',
  'gsm-modem/gsm-modem-call.c',
  'gsm-modem/gsm-modem-general.c',
  'gsm-modem/gsm-modem-gprs.c',
  'gsm-modem/gsm-modem-network.c',
  'gsm-modem/gsm-modem-phonebook.c',
  'gsm-modem/gsm-modem-sim.c',
  'gsm-modem/gsm-modem-sms.c',
  'gsm-modem/gsm-modem-voice.c',
  'gsm-modem/ppp.c',
  'gsm-modem/sim-access.c',
  'gsm-modem/sim-host.c',
))
system_ss.add(when: 'CONFIG_SX1_MODEM', if_true: files(
  'sx1-modem/sx1-at.c',
  'sx1-modem/sx1-modem.c',
  'sx1-modem/sx1-pcm.c',
  'sx1-modem/sx1-sound.c',
))
