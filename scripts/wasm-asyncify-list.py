#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
#
# Lists the functions of a linked WebAssembly module that are annotated
# coroutine_fn or coroutine_mixed_fn, for emcc's -sASYNCIFY_ONLY.
#
# Clang records __attribute__((annotate("X"))) of a function in a custom
# section "llvm.func_attr.annotate.X": an array of 32-bit function indices,
# where wasm-ld writes 0xffffffff for a function it did not keep.  The names
# come from the "name" section, so the module must be linked with names
# (--profiling-funcs).
#
# Binaryen gives the second and later functions of the same name the name
# plus "_" and a number, so a name that is not unique is also listed as a
# pattern.  Instrumenting a function more than needed is harmless.

import struct
import sys

ANNOTATIONS = (b'coroutine_fn', b'coroutine_mixed_fn')
SECTION_PREFIX = b'llvm.func_attr.annotate.'
DROPPED = 0xffffffff


def read_leb128(data, pos):
    result = 0
    shift = 0
    while True:
        byte = data[pos]
        pos += 1
        result |= (byte & 0x7f) << shift
        shift += 7
        if byte < 0x80:
            return result, pos


def read_name(data, pos):
    length, pos = read_leb128(data, pos)
    return data[pos:pos + length], pos + length


def read_function_names(data, pos, end):
    names = {}
    while pos < end:
        subsection = data[pos]
        size, pos = read_leb128(data, pos + 1)
        if subsection == 1:
            count, sub = read_leb128(data, pos)
            for _ in range(count):
                index, sub = read_leb128(data, sub)
                names[index], sub = read_name(data, sub)
        pos += size
    return names


def main(wasm_path, output_path):
    with open(wasm_path, 'rb') as module:
        data = module.read()
    if data[:4] != b'\0asm':
        sys.exit(f'{wasm_path}: not a WebAssembly module')

    names = {}
    annotated = set()
    pos = 8
    while pos < len(data):
        section = data[pos]
        size, pos = read_leb128(data, pos + 1)
        end = pos + size
        if section == 0:
            name, payload = read_name(data, pos)
            if name == b'name':
                names = read_function_names(data, payload, end)
            elif name.startswith(SECTION_PREFIX) and \
                    name[len(SECTION_PREFIX):] in ANNOTATIONS:
                for (index,) in struct.iter_unpack('<I', data[payload:end]):
                    if index != DROPPED:
                        annotated.add(index)
        pos = end

    if not names:
        sys.exit(f'{wasm_path}: no function names, link with --profiling-funcs')

    name_count = {}
    for name in names.values():
        name_count[name] = name_count.get(name, 0) + 1

    lines = set()
    for index in annotated:
        name = names[index].decode()
        lines.add(name)
        if name_count[names[index]] > 1:
            lines.add(name + '_*')

    with open(output_path, 'w') as out:
        out.write(''.join(line + '\n' for line in sorted(lines)))


if __name__ == '__main__':
    if len(sys.argv) != 3:
        sys.exit(f'usage: {sys.argv[0]} MODULE.wasm OUTPUT')
    main(sys.argv[1], sys.argv[2])
