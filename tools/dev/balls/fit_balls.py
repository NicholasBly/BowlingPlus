#!/usr/bin/env python3
"""Reads back what the research runs printed, on a machine that can't reach the sites. Research for the custom ball
import. Only the standard library.

  python3 tools/dev/balls/fit_balls.py images LOG OUTDIR
      the pictures tools/dev/balls/image_peek.py printed in a saved run log, as files in OUTDIR
  python3 tools/dev/balls/fit_balls.py fit [tools/dev/balls/real_balls.csv]
      fits the game's Hook and Length of its real balls against their spec sheets (least squares), with each
      fit's leave-one-out error; the coefficients are the ones the import uses
  python3 tools/dev/balls/fit_balls.py predict COVER FINISH RG DIFF [INT_DIFF]
      a ball's Hook and Length by that fit, e.g. predict "Reactive Solid" "500/1500 Siaair Micro Pad" 2.524 0.053 0.020
  python3 tools/dev/balls/fit_balls.py specs LOG > specs.json
      what tools/dev/balls/ball_specs.py printed, as one record per page: the in-game names it was found for, the
      site, and its fields (bowlingthismonth.com: cover and core specs, the bowler ratings per oil and style; the
      maker's page: its "Label: S_value" lines)

LOG is a run's log saved with `gh run view <id> --log > LOG` (each line starts with the job, the step and a time,
which are dropped)."""
import base64, csv, json, math, os, re, sys

HERE = os.path.dirname(os.path.abspath(__file__))
HOOK_TERMS = ['urethane', 'rg', 'diff', 'int_diff']                       # what the game's Hook follows
LENGTH_TERMS = ['pearl', 'polished', 'sheen', 'log2_grit', 'rg']          # what its Length follows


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


def surface(cover, finish):
    """The spec sheet's cover type and box finish as the fit's terms."""
    c, f = cover.lower(), finish.lower()
    ure = 'urethane' in c
    polished = any(w in f for w in ('polish', 'gloss', 'power edge', 'compound', 'fast', 'shine'))
    k = re.search(r'(\d+)\s*k\b', f)
    nums = re.findall(r'\d{3,4}', f)
    grit = float(k.group(1)) * 1000 if k else float(nums[-1]) if nums else 1500.0   # "500/1500 Siaair": the last step
    return {'urethane': float(ure), 'pearl': float('pearl' in c and not ure), 'polished': float(polished),
            'sheen': float('sheen' in f), 'log2_grit': math.log2(grit / 1000.0)}


def terms(cover, finish, rg, diff, int_diff):
    t = surface(cover, finish)
    t.update(rg=float(rg), diff=float(diff), int_diff=float(int_diff or 0))
    return t


def lstsq(X, y):
    """Least squares by the normal equations (a few terms, a hundred rows)."""
    n = len(X[0])
    A = [[sum(r[i] * r[j] for r in X) for j in range(n)] + [sum(r[i] * v for r, v in zip(X, y))] for i in range(n)]
    for i in range(n):
        p = max(range(i, n), key=lambda k: abs(A[k][i]))
        A[i], A[p] = A[p], A[i]
        for k in range(n):
            if k != i:
                f = A[k][i] / A[i][i]
                A[k] = [a - f * b for a, b in zip(A[k], A[i])]
    return [A[i][n] / A[i][i] for i in range(n)]


def load(path):
    rows = list(csv.DictReader(open(path)))
    for r in rows:
        r['t'] = terms(r['cover_type'], r['box_finish'], r['rg'], r['diff'], r['int_diff'])
    return rows


def fit_one(rows, target, names):
    X = [[1.0] + [r['t'][k] for k in names] for r in rows]
    y = [float(r[target]) for r in rows]
    coef = lstsq(X, y)
    loo = []
    for i in range(len(rows)):
        c = lstsq(X[:i] + X[i + 1:], y[:i] + y[i + 1:])
        loo.append(sum(a * b for a, b in zip(c, X[i])))
    mean = sum(y) / len(y)
    fitted = [sum(a * b for a, b in zip(coef, x)) for x in X]
    r2 = 1 - sum((a - b) ** 2 for a, b in zip(y, fitted)) / sum((a - mean) ** 2 for a in y)
    rmse = math.sqrt(sum((a - b) ** 2 for a, b in zip(y, loo)) / len(y))
    return coef, r2, rmse, math.sqrt(sum((a - mean) ** 2 for a in y) / len(y))


def fit(path):
    rows = load(path)
    out = {}
    for target, names in (('game_hook', HOOK_TERMS), ('game_length', LENGTH_TERMS)):
        coef, r2, rmse, sd = fit_one(rows, target, names)
        out[target] = dict(zip(['const'] + names, coef))
        print('%-11s n=%d  R2=%.2f  leave-one-out error %.2f (the values themselves spread %.2f)' % (target, len(rows), r2, rmse, sd))
        print('            ' + '  '.join('%s %+.4g' % (k, v) for k, v in out[target].items()))
    return out


def half(v):
    return min(10.0, max(1.0, round(v * 2) / 2))


def predict(cover, finish, rg, diff, int_diff=0, path=os.path.join(HERE, 'real_balls.csv')):
    rows = load(path)
    t = terms(cover, finish, rg, diff, int_diff)
    res = {}
    for target, names in (('game_hook', HOOK_TERMS), ('game_length', LENGTH_TERMS)):
        coef = fit_one(rows, target, names)[0]
        v = coef[0] + sum(c * t[k] for c, k in zip(coef[1:], names))
        res[target] = (v, half(v))
    return res


if __name__ == '__main__':
    a = sys.argv[1:]
    if a[:1] == ['images'] and len(a) == 3:
        images(a[1], a[2])
    elif a[:1] == ['specs'] and len(a) == 2:
        specs(a[1])
    elif a[:1] == ['fit'] and len(a) <= 2:
        fit(a[1] if len(a) == 2 else os.path.join(HERE, 'real_balls.csv'))
    elif a[:1] == ['predict'] and len(a) in (5, 6):
        for k, (v, h) in predict(*a[1:]).items():
            print('%s %.2f -> %s' % (k, v, h))
    else:
        print(__doc__)
        sys.exit(2)
