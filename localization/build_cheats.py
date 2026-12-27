#!/usr/bin/env python3
"""Make the Chinese cheat database.

usage: build_cheats.py <cheat.7z> <output cheat.7z>

Only the texts shown to the player change; scripts are copied byte for byte.
The wording is that of a cheat pack made by players where it has one
(cheat_lines.txt), and the cheats which only that pack has are put behind MAME's
own (cheat_extra.7z); gen_cheat_base.py makes both files from the pack.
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
HERE = os.path.dirname(os.path.abspath(__file__))
HEADING = '  <cheat desc=" "/>\n\n  <cheat desc="——— 补充金手指 ———"/>\n\n'
# "This game hasn't got any cheats, however there is a clone ..."
NOTICE = re.compile(r'\s*<cheat desc="This game (?:hasn\'t got any|has no|currently has no) [^"]*cheats[^"]*"\s*/>(?:\s*<cheat desc="[^"]*[A-Za-z][^"]*"\s*/>)*')
NOTHING = 'This Software List Entry currently has no cheats'

stats = collections.Counter()
special = {}            # wording for the file being done


def load_wording():
    """texts for all files, and those which differ in one file"""
    common, files = {}, collections.defaultdict(dict)
    current = common
    for line in open(os.path.join(HERE, 'cheat_lines.txt'), encoding='utf-8'):
        line = line.rstrip('\n')
        if line.startswith('#file '):
            current = files[line[6:]]
        else:
            en, sep, zh = line.partition(' => ')
            if sep:
                current[en] = zh
    return common, files


def translated(text):
    zh = special.get(text.strip()) or translate.label(text)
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
    whole = re.sub(r'\s+', ' ', text).strip()
    if '\n' in text.strip() and (whole in special or whole in translate.LEARNED):
        text = whole
    text = '\n'.join(translated(line) if line.strip() else line for line in text.replace('\r\n', '\n').split('\n'))
    return m[1] + (cdata[1] + '<![CDATA[' + text + ']]>' + cdata[3] if cdata else sax.escape(text)) + m[3]


def main(source, target):
    target = os.path.abspath(target)
    common, by_file = load_wording()
    translate.learn(common)
    with tempfile.TemporaryDirectory(dir=os.environ.get('RUNNER_TEMP')) as work:
        old, new, extra = (os.path.join(work, x) for x in ('old', 'new', 'extra'))
        subprocess.run(['7z', 'x', '-bso0', '-bsp0', '-o' + old, source], check=True)
        subprocess.run(['7z', 'x', '-bso0', '-bsp0', '-o' + extra, os.path.join(HERE, 'cheat_extra.7z')], check=True)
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
                    if os.path.exists(os.path.join(extra, rel)):
                        text = NOTICE.sub('', text)
                    special.clear()
                    special.update(by_file.get(rel, {}))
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
        for folder, _, files in os.walk(extra):
            for name in files:
                path = os.path.join(folder, name)
                out = os.path.join(new, os.path.relpath(path, extra))
                more = open(path, encoding='utf-8', errors='surrogateescape', newline='').read()
                if os.path.exists(out):
                    text = open(out, encoding='utf-8', errors='surrogateescape', newline='').read()
                    end = text.rindex('</mamecheat>')
                    text = text[:end] + HEADING + more[more.index('>') + 1:more.rindex('</mamecheat>')].strip('\n') + '\n\n' + text[end:]
                else:
                    text = more
                    os.makedirs(os.path.dirname(out), exist_ok=True)
                open(out, 'w', encoding='utf-8', errors='surrogateescape', newline='').write(text)
                stats['files with cheats from the pack'] += 1
        if os.path.exists(target):
            os.remove(target)
        subprocess.run(['7z', 'a', '-bso0', '-bsp0', '-t7z', '-mx=7', '-m0=lzma2:d=1m', '-ms=1m', target, '.'], cwd=new, check=True)
    print('%s: %s' % (os.path.basename(target), ', '.join('%s %d' % x for x in stats.items())))


if __name__ == '__main__':
    main(*sys.argv[1:])
