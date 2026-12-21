arm_common_ss.add(when: 'CONFIG_PMB887X', if_true: files(
	'board.c',
	'tcm.c',
	'unknown.c',

	'gen/brom.c',
	'gen/cpu_meta.c',
	'gen/cpu_modules.c',

	'board/accessory.c',
	'board/dsp.c',
	'board/board.c',
	'board/cpu_module.c',
	'board/devices.c',
	'board/gpio.c',
	'board/keyboard.c',
	'board/startup.c',
	'board/timings/bus.c',
	'board/timings/memory.c',

	'utils/toml.c',
))
arm_common_ss.add(when: 'CONFIG_PMB887X', if_true: tomlc17)
