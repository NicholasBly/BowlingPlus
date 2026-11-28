#!/usr/bin/env python3
"""Lists every ball in the game with the cover type src/BallCovers.h gives it (reactive / urethane / plastic) and how
it was decided, so balls that fell through to "reactive by default" can be looked up and added to the table.

  python3 tools/dev/balls/list_balls.py sharedassets0.assets   the skin catalog: every obj_ball_<name> icon
  python3 tools/dev/balls/list_balls.py names.txt              one name per line (e.g. Copy debug info's "balls:" lines)
"""
import os, re, subprocess, sys, tempfile

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
HELPER = r'''
#include "BallCovers.h"
#include <cstdio>
#include <iostream>
int main() { std::string l; while (std::getline(std::cin, l)) { int how; int c = BPBallCover(l.c_str(), &how);
    printf("%s\t%s\t%s\n", l.c_str(), BPCoverName(c), BPCoverHow(how)); } }
'''


def names_from(path):
    data = open(path, 'rb').read()
    if path.endswith('.txt'):
        out = []
        for line in data.decode('utf-8', 'replace').splitlines():
            line = re.sub(r'^\s*(balls?:)?\s*', '', line).split('\t')[0].split(' -> ')[0].strip()
            if line: out.append(line)
        return out
    icons = sorted(set(m.decode() for m in re.findall(rb'obj_ball_([a-z0-9_]+)', data)))
    return [i.replace('_', ' ') for i in icons]


def main():
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    names = names_from(sys.argv[1])
    tmp = tempfile.mkdtemp()
    src, exe = os.path.join(tmp, 'h.cpp'), os.path.join(tmp, 'h')
    open(src, 'w').write(HELPER)
    subprocess.run(['g++', '-std=c++17', '-I' + os.path.join(ROOT, 'src'), src, '-o', exe], check=True)
    r = subprocess.run([exe], input='\n'.join(names) + '\n', capture_output=True, text=True, check=True)
    rows = [l.split('\t') for l in r.stdout.splitlines() if l]
    counts = {}
    for n, c, how in rows:
        counts[c] = counts.get(c, 0) + 1
        print(f'{n:40s} {c:9s} {how}')
    print(f'\n{len(rows)} balls: ' + ', '.join(f'{v} {k}' for k, v in sorted(counts.items())) +
          f'; {sum(1 for r in rows if r[2].startswith("not listed"))} not listed (reactive by default)')


if __name__ == '__main__':
    main()
