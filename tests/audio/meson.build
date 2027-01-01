# SPDX-License-Identifier: GPL-2.0-or-later

if not have_system
  subdir_done()
endif

modinfo_dep = not_found
if enable_modules
    modinfo_src = 'modinfo-stub.c'
    if audio_modinfo_files.length() != 0
        modinfo_src = custom_target('modinfo.c',
                                    output: 'modinfo.c',
                                    input: audio_modinfo_files,
                                    command: [modinfo_generate, '--skip-missing-deps', '@INPUT@'],
                                    capture: true)
    endif
    modinfo_lib = static_library('modinfo.c', modinfo_src)
    modinfo_dep = declare_dependency(link_with: modinfo_lib)
endif

test_audio = executable('test-audio',
    build_by_default: get_option('tests').allowed(),
    sources: [files('test-audio.c', 'audio-stubs.c', '../../hw/audio/pcm-out.c'), dbus_display1],
    dependencies: [audio, qemuutil, migration, modinfo_dep, gio, spice, sdl])

test('audio-burst', test_audio, suite: ['unit'],
     args: ['-a', 'none,out.voices=1,out.frequency=44100', '-p', '/audio/out/burst'])
test('audio-burst-48000', test_audio, suite: ['unit'],
     args: ['-a', 'none,out.voices=1,out.frequency=48000', '-p', '/audio/out/burst'])
test('audio-burst-timing', test_audio, suite: ['unit'],
     args: ['-a', 'none,out.voices=1,out.frequency=48000', '-p', '/audio/out/burst-timing'])
test('audio-burst-direct', test_audio, suite: ['unit'],
     args: ['-a', 'none,out.mixing-engine=off', '-p', '/audio/out/burst-direct'])
test('audio-burst-resample', test_audio, suite: ['unit'],
     args: ['-a', 'none,out.voices=1,out.frequency=44100', '-p', '/audio/out/burst-resample'])
test('audio-burst-wav', test_audio, suite: ['unit'],
     args: ['-a', 'wav,out.frequency=44100,preserve-burst-gaps=on', '-p', '/audio/out/burst-wav'])
test('audio-realtime', test_audio, suite: ['unit'],
     args: ['-a', 'none,out.voices=1,out.frequency=48000', '-p', '/audio/out/realtime'])
test('audio-pcm-timing', test_audio, suite: ['unit'],
     args: ['-a', 'none,out.voices=1,out.frequency=48000', '-p', '/audio/out/pcm'])
