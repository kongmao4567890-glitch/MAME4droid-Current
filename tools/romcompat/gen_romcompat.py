#!/usr/bin/env python3
# license:BSD-3-Clause
"""Generate src/emu/romcompat_data.ipp: what changed between older MAME ROM
sets and the one this core expects.

  gen_romcompat.py --cache DIR --new 0.289=mame0289.xml \
                   --old 0.265=mame0265.xml [--old ...] -o romcompat_data.ipp

The XML files are the "Full driver information in XML format" zips MAME
publishes with every release (mame0265lx.zip -> mame0265.xml).

Every fact in the output is derived from checksums in those lists:

  search   the file is unchanged but lived in a zip we would not open today
           (set renamed, clone re-parented, ROM moved in or out of a device)
  changed  the old set has a different dump in the same socket (use that), or
           had nothing there at all (carry on without it)
  disk     same, for CHDs, which are found by name and not by checksum
"""

import argparse
import collections
import os
import pickle
import xml.etree.ElementTree as ET

Rom = collections.namedtuple('Rom', 'name size crc merge status optional region offset bios')
Disk = collections.namedtuple('Disk', 'name sha1 merge status optional')

# Without its program a machine is dead, so a file missing from one of these is
# still reported as missing.  Anything else (PLDs, security chips, EEPROM
# defaults, an MCU or sound CPU that used to be simulated) is worth a try.
PROGRAM_REGIONS = {
    'maincpu', 'mainrom', 'maincpu_rom', 'main', 'game_prg', 'game_rom', 'boot_prg',
    'prg', 'program', 'rom', 'roms', 'osrom', 'monitor', 'basic', 'mainbios',
    'bios', 'eprom', 'flash', 'user1', 'encrypted_rom', 'internal_mask',
    'internal_flash', 'cart', 'cpu', 'master', 'm68000', 'mainflash', 'raw_bios',
}


def load(path, cache):
    pkl = os.path.join(cache, os.path.basename(path) + '.pkl') if cache else None
    if pkl and os.path.exists(pkl) and (not os.path.exists(path) or os.path.getmtime(pkl) >= os.path.getmtime(path)):
        with open(pkl, 'rb') as f:
            return pickle.load(f)
    sets = {}
    ctx = ET.iterparse(path, events=('start', 'end'))
    _, root = next(ctx)
    for ev, e in ctx:
        if ev != 'end' or e.tag != 'machine':
            continue
        sets[e.get('name')] = dict(
            dev=e.get('isdevice') == 'yes',
            parent=e.get('cloneof') or e.get('romof'),
            cloneof=e.get('cloneof'),
            bios=[b.get('name') for b in e.findall('biosset') if b.get('default') == 'yes'],
            roms=[Rom(r.get('name'), int(r.get('size') or 0), r.get('crc'), r.get('merge'), r.get('status', 'good'),
                      r.get('optional') == 'yes', r.get('region') or '', r.get('offset') or '', r.get('bios'))
                  for r in e.findall('rom')],
            disks=[Disk(d.get('name'), d.get('sha1'), d.get('merge'), d.get('status', 'good'), d.get('optional') == 'yes')
                   for d in e.findall('disk')],
            devs=sorted({d.get('name') for d in e.findall('device_ref')}))
        root.clear()
    if pkl:
        with open(pkl, 'wb') as f:
            pickle.dump(sets, f)
    return sets


def dumped(r):
    return bool(r.crc) and r.status != 'nodump'


def chain(sets, name):
    """The zips MAME opens for a set: itself, then its ancestors."""
    out = []
    while name and name in sets and name not in out:
        out.append(name)
        name = sets[name]['parent']
    return out


class Old:
    """An old collection, seen as the zips it was distributed in."""

    def __init__(self, sets):
        self.sets = sets
        self.split = collections.defaultdict(list)   # crc -> zips, split layout
        self.disk = collections.defaultdict(list)    # sha1 -> (folder, name)
        for s, v in sets.items():
            for r in v['roms']:
                if r.crc and not r.merge and s not in self.split[r.crc]:
                    self.split[r.crc].append(s)
            for d in v['disks']:
                if d.sha1 and not d.merge:
                    self.disk[d.sha1].append((s, d.name))

    def merged(self, s):
        return self.sets[s]['cloneof'] or s

    def reachable(self, crc, path):
        """Found through path whichever way the collection is packed?"""
        zips = self.split.get(crc, ())
        return any(z in path for z in zips) and any(self.merged(z) in path for z in zips)


def subregion(tag):
    return tag.rsplit(':', 1)[-1]


class Generator:
    def __init__(self, new):
        self.new = new
        self.search = collections.defaultdict(dict)    # set -> {alt zip: list the set when alt is present}
        self.changed = collections.defaultdict(dict)   # (set, crc) -> {old crc: None}, 0 or 1 = absent
        self.disks = collections.defaultdict(dict)     # (set, sha1) -> {(old folder, old name, old sha1): None}
        self.renamed = collections.defaultdict(collections.Counter)   # old name -> new names
        self.stats = collections.defaultdict(collections.Counter)
        self.crcs = {s: frozenset(r.crc for r in v['roms'] if dumped(r)) for s, v in new.items()}
        self.users = collections.defaultdict(set)      # device -> machines using it
        for s, v in new.items():
            if not v['dev']:
                for d in v['devs']:
                    self.users[d].add(s)
        self.by_content = collections.defaultdict(set)
        for s, c in self.crcs.items():
            if c:
                self.by_content[c].add(s)

    def required(self, s):
        return [r for r in self.new[s]['roms'] if dumped(r) and not r.optional]

    # -- locating unchanged files -------------------------------------------

    def cover(self, old, s, roms, prefer, listed):
        """Add the fewest old zips that hold these files."""
        todo = {r.crc: r.size for r in roms}
        while todo:
            score = collections.Counter()
            for crc in todo:
                for z in old.split[crc]:
                    score[z] += 1
            best = max(score, key=lambda z: (z == prefer, score[z], old.merged(z) == z, not old.sets[z]['dev'], -len(z), z))
            for z in dict.fromkeys((best, old.merged(best))):
                if z != s:
                    # only the zip that really is this game puts it on the list
                    was = self.search[s].get(z, False)
                    self.search[s][z] = was or (listed and z == best and prefer == best)
            for crc in [c for c in todo if best in old.split[c]]:
                del todo[crc]

    # -- replacing or doing without changed ones -----------------------------

    def substitutes(self, s, before, roms):
        """Pair new files with what the old set had in the same place."""
        now = self.crcs[s]
        spare = [r for r in before['roms'] if r.crc and r.crc not in now]
        place = {(r.region, r.offset, r.bios): r for r in spare}
        name = {(r.name, subregion(r.region)): r for r in spare}
        out = []
        for r in roms:
            q = place.get((r.region, r.offset, r.bios)) or name.get((r.name, subregion(r.region)))
            if q and q.size < r.size:
                # a short file is only good if the old set left the rest empty too
                try:
                    lo, hi = int(q.offset, 16) + q.size, int(q.offset, 16) + r.size
                    if any(x is not q and x.region == q.region and lo <= int(x.offset, 16) < hi for x in spare):
                        q = None
                except ValueError:
                    q = None
            out.append((r, q))
        return out

    def note_changes(self, version, s, before, roms):
        isdev = self.new[s]['dev']
        for r, q in self.substitutes(s, before, roms):
            entry = self.changed[(s, r.crc)]
            if q:
                entry[q.crc] = None
                self.stats[version]['older dump used'] += 1
            elif r.bios or isdev or subregion(r.region) not in PROGRAM_REGIONS:
                # a BIOS is only needed if it is the one selected
                entry['00000001' if r.bios and not isdev and subregion(r.region) in PROGRAM_REGIONS else '00000000'] = None
                self.stats[version]['new BIOS choice' if r.bios else 'new file skipped'] += 1
            else:
                self.stats[version]['program missing'] += 1
            if not entry:
                del self.changed[(s, r.crc)]

    # -- one old version -----------------------------------------------------

    def add(self, version, sets):
        old = Old(sets)
        moved = {}   # old name whose contents now go by another name
        for s, v in sets.items():
            c = frozenset(r.crc for r in v['roms'] if r.crc and r.status != 'nodump')
            now = self.by_content.get(c, ())
            if c and now and s not in now:
                moved[s] = now
        for s, v in self.new.items():
            path = chain(self.new, s)
            roms = self.required(s)
            here = [r for r in roms if r.crc in old.split]
            gone = [r for r in roms if r.crc not in old.split]
            if s in sets:
                before, prefer = sets[s], s
            elif v['dev']:
                if not any(g in sets for g in self.users[s]):
                    continue
                before, prefer = dict(roms=[]), None
            elif not roms:
                before, prefer = None, None
            else:
                prefer = self.old_name(old, s, here)
                if prefer is None:
                    continue
                before = sets[prefer]
                if prefer not in self.new:
                    self.renamed[prefer][s] += 1
                self.stats[version]['renamed'] += 1
            if v['dev'] and s not in sets:
                # taken out of the games that use it: their own zips are searched anyway
                games = [chain(self.new, g) for g in self.users[s] if g in sets]
                here = [r for r in here if not all(old.reachable(r.crc, p) for p in games)]
            else:
                here = [r for r in here if not old.reachable(r.crc, path)]
            if here:
                self.cover(old, s, here, prefer, s not in sets and not v['dev'])
                self.stats[version]['found elsewhere'] += len(here)
            if prefer and prefer != s:
                # have it listed even if everything is in its parent's old zip
                self.search[s][prefer] = True
            if gone and not (s in moved):
                self.note_changes(version, s, before, gone)
            self.add_disks(version, old, s, prefer, path)

    def old_name(self, old, s, here):
        """Which old set, if any, was this machine?"""
        roms = self.required(s)
        score = collections.Counter()
        size = collections.Counter()
        for r in here:
            for z in old.split[r.crc]:
                if not old.sets[z]['dev']:
                    score[z] += 1
                    size[z] += r.size
        parent = self.new[s]['parent']
        if score:
            best = max(score, key=lambda z: (z not in self.new, score[z], size[z], z != parent, -len(z), z))
            if len(here) == len(roms):
                return best
            # some files are new: only believe it if most of the old set lives on
            # in this one, and less of it in what has the old name today
            theirs = [r for r in old.sets[best]['roms'] if r.crc]
            kept = sum(r.crc in self.crcs[s] for r in theirs)
            if 2 * kept > len(theirs) and 2 * len(here) > len(roms):
                if best not in self.new or kept > sum(r.crc in self.crcs[best] for r in theirs):
                    return best
        return None

    def add_disks(self, version, old, s, prefer, path):
        before = old.sets.get(prefer) if prefer else None
        for d in self.new[s]['disks']:
            if not d.sha1 or d.status == 'nodump' or d.optional:
                continue
            where = old.disk.get(d.sha1)
            if where:
                if any(z in path and n == d.name for z, n in where):
                    continue
                best = max(where, key=lambda w: (w[0] == prefer, w[0] in path, -len(w[0]), w))
                for z in dict.fromkeys((best[0], old.merged(best[0]))):
                    self.disks[(s, d.sha1)][(z, best[1], d.sha1)] = None
                self.stats[version]['disk moved'] += 1
            elif before:
                # an older image of the same disk, if there is no doubt which one
                mine = {x.sha1 for x in self.new[s]['disks']}
                spare = [x for x in before['disks'] if x.sha1 and x.sha1 not in mine]
                same = [x for x in spare if x.name == d.name]
                if not same and len(spare) == 1 and len(self.new[s]['disks']) == 1:
                    same = spare
                if same:
                    self.disks[(s, d.sha1)][(prefer, same[0].name, same[0].sha1)] = None
                    self.stats[version]['older disk used'] += 1

    # -- output ----------------------------------------------------------------

    def write(self, f, newver, oldvers):
        w = f.write
        w('// license:BSD-3-Clause\n')
        w('// copyright-holders:MAMEdev Team\n')
        w('// Generated by tools/romcompat/gen_romcompat.py -- do not edit.\n')
        w('// MAME %s against %s\n\n' % (newver, ', '.join(oldvers)))
        rows = sorted((s, z, l) for s, alts in self.search.items() for z, l in alts.items())
        w('// set, older zip to look in as well, whether that zip is this machine\n')
        w('constexpr search_entry f_search[] =\n{\n')
        for s, z, l in rows:
            w('\t{ "%s", "%s", %s },\n' % (s, z, 'true' if l else 'false'))
        w('};\n\n// set name that no longer exists, what it is called now\n')
        w('constexpr renamed_entry f_renamed[] =\n{\n')
        ren = sorted((o, max(n, key=lambda x: (n[x], -len(x), x))) for o, n in self.renamed.items())
        for o, n in ren:
            w('\t{ "%s", "%s" },\n' % (o, n))
        w('};\n\n// set, CRC wanted, CRC the older set had in its place (0 = nothing there, 1 = nothing, but needed if that BIOS is selected)\n')
        w('constexpr changed_entry f_changed[] =\n{\n')
        chg = sorted((s, int(c, 16), i, int(o, 16)) for (s, c), olds in self.changed.items()
                     for i, o in enumerate(sorted(olds, key=lambda x: x < '00000002')))
        for s, c, _, o in chg:
            w('\t{ "%s", 0x%08x, 0x%08x },\n' % (s, c, o))
        w('};\n\n// set, disk SHA1 wanted, folder and name it had, SHA1 it had\n')
        w('constexpr disk_entry f_disks[] =\n{\n')
        dsk = sorted((s, h, i, z, n, o) for (s, h), olds in self.disks.items() for i, (z, n, o) in enumerate(olds))
        for s, h, _, z, n, o in dsk:
            w('\t{ "%s", "%s", "%s", "%s", "%s" },\n' % (s, h, z, n, o))
        w('};\n')
        return dict(search=len(rows), renamed=len(ren), changed=len(chg), disks=len(dsk))


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('--new', required=True, metavar='VER=XML')
    ap.add_argument('--old', required=True, action='append', metavar='VER=XML', help='newest first')
    ap.add_argument('--cache', help='keep parsed lists here, the XML is slow to read')
    ap.add_argument('--parse-only', action='store_true', help='just fill the cache')
    ap.add_argument('-o', '--output')
    a = ap.parse_args()
    newver, path = a.new.split('=', 1)
    if a.parse_only:
        for v in [a.new] + a.old:
            load(v.split('=', 1)[1], a.cache)
        return
    gen = Generator(load(path, a.cache))
    vers = []
    for v in a.old:
        ver, path = v.split('=', 1)
        gen.add(ver, load(path, a.cache))
        vers.append(ver)
        print(ver, dict(gen.stats[ver]))
    with open(a.output, 'w', newline='\n') as f:
        print(gen.write(f, newver, vers))


if __name__ == '__main__':
    main()
