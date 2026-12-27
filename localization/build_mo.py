#!/usr/bin/env python3
"""Make the Simplified Chinese strings.mo of the app.

usage: build_mo.py <MAME's strings.mo> <output.mo>

Later sources win: MAME's own translation, the names of inputs and switches
(ioport_zh.txt), then the hand-written core_zh.txt.  Every entry has to use the
same placeholders as the original, since the texts end up in printf-like calls.
"""
import os
import re
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
POSITIONAL = re.compile(r'%(\d+)\$([-+ #0]*)(\*\d+\$|\d*)(\.\*?\d*\$?\d*)?([a-zA-Z])')
PLAIN = re.compile(r'%[-+ #0]*\d*(?:\.\d+)?(?:ll|l|z|h)*[a-zA-Z]')


def read_mo(path):
    data = open(path, 'rb').read()
    order = '<' if data[:4] == b'\xde\x12\x04\x95' else '>'
    count, ids, texts = struct.unpack(order + '3I', data[8:20])
    res = {}
    for i in range(count):
        strings = []
        for table in (ids, texts):
            size, start = struct.unpack(order + '2I', data[table + 8 * i:table + 8 * i + 8])
            strings.append(data[start:start + size].split(b'\0')[0].decode('utf-8'))
        ctx, sep, en = strings[0].rpartition('\x04')
        res[ctx if sep else None, en] = strings[1]
    return res


def unescape(s):
    return re.sub(r'\\([nt\\])', lambda m: {'n': '\n', 't': '\t', '\\': '\\'}[m[1]], s)


def read_table(path):
    res, ctx = {}, None
    for number, line in enumerate(open(path, encoding='utf-8'), 1):
        line = line.rstrip('\n')
        if not line or line.startswith('# '):
            continue
        en, sep, zh = line.partition(' => ')
        if not sep:
            m = re.fullmatch(r'\[([\w\-]*)\]', line)
            if not m:
                sys.exit('%s:%d: no translation: %s' % (path, number, line))
            ctx = m[1] or None
            continue
        res[ctx, unescape(en)] = unescape(zh)
    return res


def placeholders(text):
    text = text.replace('%%', '')
    positional = {(m[1], m[5]) for m in POSITIONAL.finditer(text)}
    return positional, PLAIN.findall(POSITIONAL.sub('', text))


def main(base, out):
    entries = read_mo(base)
    entries.update(read_table(os.path.join(HERE, 'ioport_zh.txt')))
    own = read_table(os.path.join(HERE, 'core_zh.txt'))
    entries.update(own)
    bad = 0
    for (ctx, en), zh in list(entries.items()):
        if ctx in ('ioport-name', 'ioport-setting'):
            # not format strings, only the player number is filled in
            wrong = en.count('%p') != zh.count('%p')
        elif (ctx, en) == ('menu-savestate', '%c'):
            wrong = False
        else:
            wrong = bool(en) and placeholders(en) != placeholders(zh)
        if wrong:
            print('placeholders differ: %r %r' % (en, zh), file=sys.stderr)
            if (ctx, en) in own:
                bad += 1
            else:
                del entries[ctx, en]
    if bad:
        sys.exit(1)

    messages = {}
    for (ctx, en), zh in entries.items():
        key = en.encode() if ctx is None else ctx.encode() + b'\x04' + en.encode()
        messages[key] = zh.encode()
    keys = sorted(messages)
    ids = b''.join(k + b'\0' for k in keys)
    texts = b''.join(messages[k] + b'\0' for k in keys)
    base = 7 * 4 + 16 * len(keys)
    table, a, b = [[], []], 0, 0
    for k in keys:
        table[0] += [len(k), base + a]
        table[1] += [len(messages[k]), base + len(ids) + b]
        a += len(k) + 1
        b += len(messages[k]) + 1
    with open(out, 'wb') as f:
        f.write(struct.pack('<7I', 0x950412de, 0, len(keys), 28, 28 + 8 * len(keys), 0, base))
        f.write(struct.pack('<%dI' % (4 * len(keys)), *table[0], *table[1]))
        f.write(ids + texts)
    print('%s: %d messages' % (out, len(keys)))


if __name__ == '__main__':
    main(*sys.argv[1:])
