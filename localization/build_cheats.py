#!/usr/bin/env python3
"""Make the Chinese cheat database.

usage: build_cheats.py <cheat.7z> <output cheat.7z>

Only the texts shown to the player change; scripts are copied byte for byte.
Files that just say there are no cheats are left out, so that MAME itself says
so.  The archive is packed in small blocks: MAME unpacks a whole block to read
one file, which with the original single block meant 140 MB for every game.
"""
import collections
import os
import re
import shutil
import subprocess
import sys
import tempfile
import xml.sax.saxutils as sax

import translate

ENTITIES = {'&quot;': '"', '&apos;': "'"}
DESC = re.compile(r'(<cheat\b[^>]*?\bdesc=)("[^"]*"|\'[^\']*\')')
ITEM = re.compile(r'(<item\b[^>]*>)([^<]*)(</item>)')
COMMENT = re.compile(r'(<comment\b[^>]*>)(.*?)(</comment>)', re.S)
NOTHING = 'This Software List Entry currently has no cheats'

stats = collections.Counter()


def translated(text):
    zh = translate.label(text)
    stats['texts'] += 1
    stats['complete'] += not translate.leftovers(zh if zh is not None else text)
    return text if zh is None else zh


def desc(m):
    text = sax.unescape(m[2][1:-1], ENTITIES)
    return m[1] + '"' + sax.escape(translated(text), {'"': '&quot;'}) + '"'


def item(m):
    return m[1] + sax.escape(translated(sax.unescape(m[2], ENTITIES))) + m[3]


def comment(m):
    body = m[2]
    cdata = re.fullmatch(r'(\s*)<!\[CDATA\[(.*?)\]\]>(\s*)', body, re.S)
    text = cdata[2] if cdata else sax.unescape(body, ENTITIES)
    text = '\n'.join(translated(line) if line.strip() else line for line in text.replace('\r\n', '\n').split('\n'))
    return m[1] + (cdata[1] + '<![CDATA[' + text + ']]>' + cdata[3] if cdata else sax.escape(text)) + m[3]


def main(source, target):
    target = os.path.abspath(target)
    with tempfile.TemporaryDirectory(dir=os.environ.get('RUNNER_TEMP')) as work:
        old, new = os.path.join(work, 'old'), os.path.join(work, 'new')
        subprocess.run(['7z', 'x', '-bso0', '-bsp0', '-o' + old, source], check=True)
        for folder, _, files in os.walk(old):
            for name in files:
                path = os.path.join(folder, name)
                rel = os.path.relpath(path, old)
                out = os.path.join(new, rel)
                if name.endswith('.xml'):
                    text = open(path, encoding='utf-8', errors='surrogateescape', newline='').read()
                    if text.count('<cheat ') == 1 and NOTHING in text:
                        stats['empty files'] += 1
                        continue
                    before = COMMENT.sub('', ITEM.sub('', DESC.sub('', text)))
                    text = COMMENT.sub(comment, ITEM.sub(item, DESC.sub(desc, text)))
                    if COMMENT.sub('', ITEM.sub('', DESC.sub('', text))) != before:
                        sys.exit('%s: more than the texts would change' % rel)
                    os.makedirs(os.path.dirname(out), exist_ok=True)
                    open(out, 'w', encoding='utf-8', errors='surrogateescape', newline='').write(text)
                else:
                    os.makedirs(os.path.dirname(out), exist_ok=True)
                    shutil.copyfile(path, out)
                stats['files'] += 1
        if os.path.exists(target):
            os.remove(target)
        subprocess.run(['7z', 'a', '-bso0', '-bsp0', '-t7z', '-mx=7', '-m0=lzma2:d=1m', '-ms=1m', target, '.'], cwd=new, check=True)
    print('%s: %s' % (os.path.basename(target), ', '.join('%s %d' % x for x in stats.items())))


if __name__ == '__main__':
    main(*sys.argv[1:])
