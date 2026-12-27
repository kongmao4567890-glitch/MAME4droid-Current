#!/usr/bin/env python3
"""Take over the texts and the additional cheats of a Chinese cheat pack.

usage: gen_cheat_base.py <pack folder> <MAME's cheat folder> <listxml of the
       pack's MAME> <listxml of this MAME> <output folder>

Writes cheat_lines.txt, the pack's wording of texts in MAME's own cheat files
(found by comparing the scripts), and cheat_extra.7z, the cheats that MAME's
files lack.  Sets which were renamed in between are found by their ROMs.
build_cheats.py uses both.
"""
import collections
import html
import os
import re
import subprocess
import sys
import tempfile
import xml.etree.ElementTree as ET
import xml.sax.saxutils as sax

import translate

HAN = translate.HAN
CHEAT = re.compile(r'<cheat\b([^>]*?)(?:/>|>(.*?)</cheat>)', re.S)
DESC = re.compile(r'\bdesc=("[^"]*"|\'[^\']*\')')
ITEM = re.compile(r'(<item\b[^>]*>)([^<]*)(</item>)')
COMMENT = re.compile(r'<comment\b[^>]*>(.*?)</comment>', re.S)
MOVES = {'QCF': '↓↘→', 'QCB': '↓↙←', 'HCF': '←↙↓↘→', 'HCB': '→↘↓↙←', 'F,D,DF': '→↓↘', 'B,D,DB': '←↓↙'}

Cheat = collections.namedtuple('Cheat', 'desc key items comment attrs body')


def squeeze(text):
    return re.sub(r'\s+', ' ', text).strip()


def polish(zh, en=''):
    """the pack's wording, with proper punctuation and one word for each thing"""
    if not HAN.search(zh):
        return zh
    zh = zh.replace('作弊码', '金手指').replace('作弊', '金手指').replace('祥情见', '详情见').replace('祥见', '详见')
    zh = re.sub(r'DIP ?Switch(es)?', 'DIP 开关', zh, flags=re.I)
    zh = re.sub(r'(?<=[\u3400-\u9fff0-9=]) *Now!?(?=$|[ )）])', '', zh)
    for move, arrows in MOVES.items():
        zh = zh.replace(move, arrows)
    zh = zh.replace('测试选单', '测试菜单').replace('选单', '菜单').replace('萤幕', '屏幕')
    if re.search(r'stage|level|round|scene|area|floor', en, re.I):
        zh = re.sub(r'(?<!最终)关卡 ?(\d+(?:-\d+)?)(?![\d\-])', r'第\1关', zh)
    near = r'(?<=[\u3400-\u9fff）”])\s*%s\s*|\s*%s\s*(?=[\u3400-\u9fff（“])'
    for half, full in ((',', '，'), (r'\?', '？'), ('!', '！'), (';', '；'), (':', '：')):
        zh = re.sub(near % (half, half), full, zh)
    zh = re.sub(r'(?<=[\u3400-\u9fff）])\.(?!\d)\s*', '。', zh)
    zh = re.sub(r"(?<![A-Za-z])'([^']*[\u3400-\u9fff][^']*)'", '“\\1”', zh)
    zh = re.sub(r'\s*\(([^()]*[\u3400-\u9fff][^()]*)\)', '（\\1）', zh)
    return zh.strip()


def parse(path):
    text = open(path, encoding='utf-8', errors='surrogateescape').read()
    res = []
    for attrs, body in CHEAT.findall(text):
        desc = DESC.search(attrs)
        desc = html.unescape(desc[1][1:-1]).strip() if desc else ''
        note = COMMENT.search(body)
        note = re.sub(r'^\s*<!\[CDATA\[|\]\]>\s*$', '', note[1]) if note else ''
        bare = COMMENT.sub('', body)
        items = [html.unescape(x[1]).strip() for x in ITEM.findall(bare)]
        key = re.sub(r'\s+', '', ITEM.sub(r'\1\3', re.sub(r'<!--.*?-->', '', bare, flags=re.S)))
        key = re.sub(r'<scriptstate="\w+"></script>|<scriptstate="\w+"/>', '', key)
        res.append(Cheat(desc, key, items, squeeze(html.unescape(note)), attrs, body))
    return res


def machines(path):
    """the ROMs, parts and parents of every set"""
    sets, tags = {}, {}
    for _, e in ET.iterparse(path):
        if e.tag == 'machine':
            roms = frozenset(r.get('crc') for r in e.findall('rom') if r.get('crc') and not r.get('merge', '').startswith('bios'))
            sets[e.get('name')] = roms
            tags[e.get('name')] = {c.get('tag'): c.get('name') for c in e.findall('chip')}
            e.clear()
    return sets, tags


def new_names(old, new):
    """old set name -> name of the same ROMs today"""
    owners = collections.defaultdict(list)
    for name, roms in new.items():
        if roms:
            owners[roms].append(name)
    res = {}
    for name, roms in old.items():
        if name in new and (new[name] == roms or not roms):
            continue
        found = owners.get(roms, [])
        if len(found) == 1 and roms:
            res[name] = found[0]
        elif name in new and roms and len(roms & new[name]) * 2 < len(roms):
            res[name] = None                    # something else has this name now
    return res


def plain(text):
    return re.sub(r'立即|现在|[\W_]', '', text)


def main(pack, stock, old_xml, new_xml, target):
    old, _ = machines(old_xml)
    new, tags = machines(new_xml)
    renamed = new_names(old, new)
    votes = collections.defaultdict(collections.Counter)
    local, files = {}, {}
    for folder, _, names in os.walk(pack):
        for name in names:
            rel = os.path.relpath(os.path.join(folder, name), pack)
            if name.endswith('.xml'):
                stem = rel[:-4]
                goal = renamed.get(stem, stem) if os.sep not in rel else stem
                files[rel] = goal and goal + '.xml'
    stats = collections.Counter()
    ours = {}
    for rel in sorted(files):
        mine = parse(os.path.join(pack, rel))
        # texts are compared with the file of the same name, whatever is in it
        path = os.path.join(stock, files[rel] or rel)
        theirs = parse(path) if os.path.exists(path) else []
        by_key = collections.defaultdict(list)
        for c in theirs:
            if c.key:
                by_key[c.key].append(c)
        ours[rel] = mine, theirs
        for c in mine:
            twins = by_key.get(c.key) if c.key else None
            if not twins:
                continue
            twin = twins.pop(0) if len(twins) > 1 else twins[0]
            pairs = [(twin.desc, c.desc), (twin.comment, c.comment)]
            if len(twin.items) == len(c.items):
                pairs += zip(twin.items, c.items)
            for en, zh in pairs:
                if en and not HAN.search(en) and HAN.search(zh):
                    zh = fix(en, polish(zh, en))
                    votes[en][zh] += 1
                    local.setdefault((files[rel] or rel, en), zh)
    common = {}
    for en, c in votes.items():
        (zh, n), total = c.most_common(1)[0], sum(c.values())
        common[en] = zh
        if n * 5 < total * 3 and len(en.split()) == 1:
            common[en] = None                   # depends on the game
    with open(os.path.join(target, 'cheat_lines.txt'), 'w', encoding='utf-8') as out:
        out.write('# texts of cheats: English => Chinese, then those with another wording in some files\n')
        for en, zh in sorted(common.items()):
            if zh:
                out.write('%s => %s\n' % (en, zh))
        last = None
        for (rel, en), zh in sorted(local.items()):
            if zh != common[en]:
                if rel != last:
                    out.write('#file %s\n' % rel)
                    last = rel
                out.write('%s => %s\n' % (en, zh))
                stats['texts for one file'] += 1
    stats['common texts'] = sum(1 for x in common.values() if x)

    # which kind of access to opcodes MAME's files use for each processor
    direct = collections.defaultdict(collections.Counter)
    for rel, (_, theirs) in ours.items():
        chips = tags.get((files[rel] or rel)[:-4], {})
        for c in theirs:
            for tag, kind in re.findall(r'\b(\w+)\.([or])[bwdq]@', c.key):
                direct[chips.get(tag)][kind] += 1

    translate.learn({k: v for k, v in common.items() if v})
    with tempfile.TemporaryDirectory() as work:
        for rel, (mine, theirs) in sorted(ours.items()):
            goal = files[rel]
            if not goal or (os.sep not in goal and goal[:-4] not in new):
                stats['files of sets that are gone'] += 1
                continue
            chips = tags.get(goal[:-4], {})
            keys = {c.key for c in theirs if c.key}
            known = {plain(local.get((goal, c.desc)) or translate.label(c.desc) or c.desc) for c in theirs}
            known |= {plain(c.desc) for c in theirs}
            spaces = {k for c in theirs for k in re.findall(r'\b\w+\.([or])[bwdq]@', c.key)}
            out, seen = [], set()
            for c in mine:
                if not c.key:
                    continue
                used = set(re.findall(r'\b([A-Za-z_]\w*)\.[a-z0-9]?[bwdq]@', c.key))
                if c.key in keys or plain(c.desc) in known or (c.desc, c.key) in seen:
                    continue
                if chips and not re.search(r'\.m[bwdq]@', c.key) and used - chips.keys():
                    stats['cheats for parts that are gone'] += 1
                    continue
                seen.add((c.desc, c.key))
                body = c.body

                def access(m):
                    kinds = spaces or set(k for k, _ in direct[chips.get(m[1])].most_common(1))
                    kind = m[2] if m[2] in kinds or not kinds else min(kinds)
                    return '%s.%s%s@' % (m[1], kind, m[3])
                body = re.sub(r'\b(\w+)\.([or])([bwdq])@', access, body)
                body = ITEM.sub(lambda m: m[1] + sax.escape(polish(html.unescape(m[2]))) + m[3], body)
                body = COMMENT.sub(lambda m: '<comment>%s</comment>' % sax.escape(polish(squeeze(html.unescape(re.sub(r'<!\[CDATA\[|\]\]>', '', m[1]))))), body)
                attrs = DESC.sub(lambda m: 'desc="%s"' % sax.escape(polish(html.unescape(m[1][1:-1])), {'"': '&quot;'}), c.attrs, count=1)
                cheat = '  <cheat%s>%s</cheat>\n' % (attrs, body)
                try:
                    ET.fromstring(cheat.encode('utf-8', 'surrogateescape'))
                except ET.ParseError:
                    stats['cheats with broken XML'] += 1
                    continue
                out.append(cheat)
            if out:
                text = '<mamecheat version="1">\n\n' + '\n'.join(out) + '\n</mamecheat>\n'
                path = os.path.join(work, goal)
                os.makedirs(os.path.dirname(path), exist_ok=True)
                open(path, 'w', encoding='utf-8', errors='surrogateescape').write(text)
                stats['files with more cheats'] += 1
                stats['more cheats'] += len(out)
        archive = os.path.abspath(os.path.join(target, 'cheat_extra.7z'))
        if os.path.exists(archive):
            os.remove(archive)
        subprocess.run(['7z', 'a', '-bso0', '-bsp0', '-mx=9', archive, '.'], cwd=work, check=True)
    print(', '.join('%s %d' % x for x in stats.items()))


# wording of the pack that is wrong or could be taken for something else
WRONG = {('King', '京'): 'King', ('Wolverine', '狼人'): '金刚狼', ('Always Stunned', '总是空'): '始终眩晕',
         ('Never Stunned', '总是满'): '从不眩晕', ('Hispanic', '西班牙'): '西班牙语区'}


def fix(en, zh):
    m = re.fullmatch(r'(P\d) races as (.+)', en)
    if m:
        return '%s 驾驶 %s 参赛' % m.groups()
    return WRONG.get((en, zh), zh)


if __name__ == '__main__':
    main(*sys.argv[1:])
