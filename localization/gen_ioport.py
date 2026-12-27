#!/usr/bin/env python3
"""List every input, DIP switch and machine setting name of MAME with its Chinese text.

usage: gen_ioport.py <mame source tree> <mame -listxml output> > ioport_zh.txt

The result is committed, so this only has to run again for a new MAME version
or after a change to the dictionaries.
"""
import ast
import collections
import os
import re
import sys
import xml.etree.ElementTree as ET

import translate

STRINGS = re.compile(r'"(?:[^"\\]|\\.)*"')
PORT_NAME = re.compile(r'PORT_NAME\(\s*((?:(?:u8)?"(?:[^"\\]|\\.)*"\s*)+)\)')


def main(tree, listxml):
    names, settings = collections.Counter(), collections.Counter()
    for top in ('src/mame', 'src/devices', 'src/emu'):
        for folder, _, files in os.walk(os.path.join(tree, top)):
            for name in files:
                if name.endswith(('.cpp', '.h', '.hxx', '.ipp')):
                    text = open(os.path.join(folder, name), encoding='utf-8', errors='replace').read()
                    for m in PORT_NAME.finditer(text):
                        raw = ''.join(s[1:-1] for s in STRINGS.findall(m[1]))
                        try:
                            names[ast.literal_eval('"' + raw + '"')] += 1
                        except (SyntaxError, ValueError):
                            pass
    ctx = ET.iterparse(listxml, events=('start', 'end'))
    _, root = next(ctx)
    for event, item in ctx:
        if event == 'end' and item.tag == 'machine':
            for tag, values in (('dipswitch', 'dipvalue'), ('configuration', 'confsetting'), ('adjuster', None)):
                for port in item.findall(tag):
                    names[port.get('name')] += 1
                    for value in port.findall(values) if values else ():
                        settings[value.get('name')] += 1
            root.clear()

    translate.use('terms_input.txt')
    print('# 由 gen_ioport.py 生成，请勿手工修改；译法在 terms.txt、terms_input.txt 和 lines.txt 中调整。')
    for title, words in (('ioport-name', names), ('ioport-setting', settings)):
        print('[%s]' % title)
        done = 0
        for word in sorted(words):
            zh = translate.label(word)
            if zh is not None and '\n' not in word:
                print('%s => %s' % (word.replace('\\', '\\\\'), zh.replace('\\', '\\\\')))
                done += 1
        print('%s: %d of %d' % (title, done, len(words)), file=sys.stderr)


if __name__ == '__main__':
    main(*sys.argv[1:])
