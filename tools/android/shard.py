#!/usr/bin/env python3
# license:BSD-3-Clause
"""Compile every n-th object of a generated gmake workspace (see build_native.sh).

  shard.py <workspace dir> <i>/<n> make -C <workspace dir> ... CC=... CXX=...
"""
import glob
import os
import subprocess
import sys

ws, shard = sys.argv[1:3]
index, count = (int(x) for x in shard.split('/'))
make = sys.argv[3:]

projects = {}
for mk in sorted(glob.glob(os.path.join(ws, '*.make'))):
    out = subprocess.run(
        ['make', '-s', '-C', ws, '-f', os.path.basename(mk), 'config=release',
         '--eval', 'print-objects: ; @echo $(OBJECTS)', 'print-objects'],
        check=True, capture_output=True, text=True).stdout
    projects[os.path.basename(mk)] = out.split()

# deal objects out like cards, so every shard gets its share of each project
everything = sorted((p, o) for p, objs in projects.items() for o in objs)
mine = {}
for p, o in everything[index % count::count]:
    mine.setdefault(p, []).append(o)
print('shard %s: %d of %d objects in %d projects' % (shard, sum(map(len, mine.values())), len(everything), len(mine)), flush=True)

# one makefile over all projects, so that they share the job slots
with open(os.path.join(ws, 'shard.mk'), 'w') as f:
    f.write('.PHONY: all $(P)\nall: $(P)\n' .replace('$(P)', ' '.join('p%d' % i for i in range(len(mine)))))
    for i, (p, objs) in enumerate(sorted(mine.items())):
        f.write('p%d:\n\t+@$(MAKE) --no-print-directory -f %s config=release CC="$(CC)" CXX="$(CXX)" AR="$(AR)" %s\n' % (i, p, ' '.join(objs)))
sys.exit(subprocess.call(make + ['-k', '-f', 'shard.mk']))
