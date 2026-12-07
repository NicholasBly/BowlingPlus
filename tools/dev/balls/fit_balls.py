#!/usr/bin/env python3
"""Reads back what the research runs printed, on a machine that can't reach the sites. Research for the custom ball
import. Only the standard library.

  python3 tools/dev/balls/fit_balls.py images LOG OUTDIR
      the pictures tools/dev/balls/image_peek.py printed in a saved run log, as files in OUTDIR
  python3 tools/dev/balls/fit_balls.py specs LOG > specs.json
      what tools/dev/balls/ball_specs.py printed, as one record per page: the in-game names it was found for, the
      site, and its fields (bowlingthismonth.com: cover and core specs, the bowler ratings per oil and style; the
      maker's page: its "Label: S_value" lines)

LOG is a run's log saved with `gh run view <id> --log > LOG` (each line starts with the job, the step and a time,
which are dropped)."""
import base64, json, os, re, sys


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


def num(v):
    m = re.search(r'-?\d+(?:\.\d+)?', v or '')
    return float(m.group(0)) if m else None


def specs(log):
    recs, cur, section = [], None, ''
    inside = False
    for l in log_lines(log):
        if l.startswith('===== BALL SPECS BEGIN'):
            inside = True
            continue
        if l.startswith('===== BALL SPECS END'):
            break
        if not inside:
            continue
        m = re.match(r'^== (.*?) \| (\w+) \| (\S+) \| (-?\d+)$', l)
        if m:
            cur = {'names': m.group(1).split('; '), 'site': m.group(2), 'url': m.group(3), 'status': int(m.group(4)), 'fields': {}}
            if cur['status'] == 200 and len(cur['names']) < 10:   # (a guessed address that lands on a home page fits every name)
                recs.append(cur)
            section = ''
            continue
        if not cur:
            continue
        t = l.strip()
        if t in ('General Info', 'Coverstock Specs', 'Core Specs'):
            section = t.split()[0].lower()
            continue
        f = cur['fields']
        m = re.match(r'^(Oily|Medium|Dry|Sport) : \| (\S+) \| (\S+) \| (\S+)$', t)
        if m:
            f.setdefault('ratings', {})[m.group(1).lower()] = [num(x) for x in m.group(2, 3, 4)]
            continue
        m = re.match(r'^([A-Za-z .]+?) : \| (.+)$', t)   # bowlingthismonth.com: "Label : | value", by section
        if m and section:
            f['%s %s' % (section, m.group(1).strip().lower())] = m.group(2).strip()
            continue
        m = re.match(r'^([A-Za-z ]+): (?:S_)?(.+)$', t)    # the maker's page: "Label: S_value"
        if m and cur['site'] != 'btm' and m.group(1).strip() in ('Line', 'Core', 'Weight Block', 'Finish', 'Durometer', 'Differential',
                'Flare Potential', 'Radius of Gyration', 'Coverstock', 'Release Date', 'Symmetry', 'Mass Bias',
                'Intermediate Differential', 'Weight', 'Color', 'Fragrance'):
            f[m.group(1).strip().lower()] = m.group(2).strip()
    json.dump(recs, sys.stdout, indent=1)


if __name__ == '__main__':
    a = sys.argv[1:]
    if a[:1] == ['images'] and len(a) == 3:
        images(a[1], a[2])
    elif a[:1] == ['specs'] and len(a) == 2:
        specs(a[1])
    else:
        print(__doc__)
        sys.exit(2)
