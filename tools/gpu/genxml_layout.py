#!/usr/bin/env python3
"""Print C macros for the Mali Bifrost (v6) struct fields the S8 GPU job
chain needs.

  genxml_layout.py path/to/v6.xml [STRUCT ...]

Each field becomes three macros, in bit units of the struct:

  <STRUCT>_<FIELD>_W   word (32-bit) offset in the struct
  <STRUCT>_<FIELD>_S   bit shift inside that word
  <STRUCT>_<FIELD>_M   mask after the shift

Struct sizes are printed as <STRUCT>_SIZE (bytes). Only plain structs and
aggregate sections are handled; that is all SweetFramebuffer needs here.
"""
import re
import sys


def camel(name):
    return re.sub(r'[^A-Z0-9]+', '_', name.upper()).strip('_')


def main():
    xml = open(sys.argv[1], encoding='utf-8').read()
    want = [camel(a) for a in sys.argv[2:]]
    for m in re.finditer(r'<struct name="([^"]+)"([^>]*)>(.*?)</struct>',
                         xml, re.S):
        name, attrs, body = m.group(1), m.group(2), m.group(3)
        macro = camel(name)
        if want and macro not in want:
            continue
        size = re.search(r'\bsize="(\d+)"', attrs)
        size = size.group(1) if size else None
        bits = 0
        print(f'/* {name} */')
        for f in re.finditer(
                r'<field name="([^"]+)" size="(\d+)" start="(\d+):(\d+)"',
                body):
            fname, width, word, shift = f.group(1), int(f.group(2)), \
                int(f.group(3)), int(f.group(4))
            bits = max(bits, word * 32 + shift + width)
            fld = camel(fname)
            mask = (1 << width) - 1
            print(f'#define {macro}_{fld}_W {word}')
            print(f'#define {macro}_{fld}_S {shift}')
            print(f'#define {macro}_{fld}_M 0x{mask:x}u')
        if size:
            nbytes = int(size) * 4 if int(size) <= 64 else int(size)
            print(f'#define {macro}_SIZE {nbytes}')
        else:
            print(f'#define {macro}_SIZE {(bits + 7) // 8}')
        print()


if __name__ == '__main__':
    main()
