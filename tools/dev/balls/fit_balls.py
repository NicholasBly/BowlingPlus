#!/usr/bin/env python3
"""Reads back what the research runs printed, on a machine that can't reach the sites. Research for the custom ball
import. Only the standard library.

  python3 tools/dev/balls/fit_balls.py images LOG OUTDIR
      the pictures tools/dev/balls/image_peek.py printed in a saved run log, as files in OUTDIR

LOG is a run's log saved with `gh run view <id> --log > LOG` (each line starts with the job, the step and a time,
which are dropped)."""
import base64, os, re, sys


def log_lines(path):
    for line in open(path, encoding='utf-8', errors='replace'):
        line = line.rstrip('\n')
        m = re.match(r'^[^\t]*\t[^\t]*\t\S+Z (.*)$', line)   # "<job>\t<step>\t<time> <text>"
        yield m.group(1) if m else line


def images(log, outdir):
    os.makedirs(outdir, exist_ok=True)
    cur, name = None, None
    for l in log_lines(log):
        m = re.match(r'===== IMAGE (\d+) (\S+) (\d+x\d+) \S+ -> (\d+x\d+) (png|jpg)$', l)
        if m:
            cur, name = [], '%s_%s.%s' % (m.group(1), re.sub(r'[^A-Za-z0-9]+', '_', m.group(2).split('/')[-1].split('?')[0])[:60], m.group(5))
            continue
        if l.startswith('===== IMAGE END') and cur is not None:
            with open(os.path.join(outdir, name), 'wb') as f:
                f.write(base64.b64decode(''.join(cur)))
            print(os.path.join(outdir, name))
            cur = None
            continue
        if cur is not None:
            cur.append(l.strip())


if __name__ == '__main__':
    a = sys.argv[1:]
    if a[:1] == ['images'] and len(a) == 3:
        images(a[1], a[2])
    else:
        print(__doc__)
        sys.exit(2)
