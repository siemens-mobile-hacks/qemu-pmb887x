arm_common_ss.add(when: 'CONFIG_PMB887X', if_true: files(
	'board.c',
	'card-assist.c',	# PMB887X-WEB FEATURE (card assist)

	'board/accessory.c',
	'board/dsp.c',
	'board/board.c',
	'board/devices.c',
	'board/gpio.c',
	'board/keyboard.c',
	'board/startup.c',

	'utils/toml.c',
))
arm_common_ss.add(when: 'CONFIG_PMB887X', if_true: tomlc17)
