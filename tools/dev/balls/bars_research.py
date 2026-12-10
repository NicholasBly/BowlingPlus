#!/usr/bin/env python3
"""Research: the game's own store balls against their makers' pages, to check and refit the import's Hook / Length
(BPBallMap, src/BallImport.h; docs/BALL_IMPORT.md). For each store ball (name and the game's hook / length / power /
polishing, given in tools/dev/balls/request.json "bars"), tries its Storm-family page (storm-, roto-grip-,
900-global-<name>-bowling-ball), reads it the way the phone does (ballkit parse: RG, differential, cover, finish,
what the import gives) and Storm's rating bars (ITEM_CLICKABLE_FILTERS: Flare Potential, Ball Shape, Hook Length,
Oil Volume, Pattern Length, Lane Condition as the lit segments 1..11), and prints one CSV line per ball found.
Runs in .github/workflows/balls.yml (the sites can't be reached from every machine)."""
import csv, json, os, re, subprocess, sys, time, urllib.error, urllib.request

HERE = os.path.dirname(os.path.abspath(__file__))
KIT = os.environ.get('BALLKIT', os.path.join(HERE, 'ballkit'))
UA = 'Mozilla/5.0 (iPhone; CPU iPhone OS 18_0 like Mac OS X) AppleWebKit/605.1.15 (KHTML, like Gecko) Version/18.0 Mobile/15E148 Safari/604.1'
BARS = ['Flare Potential', 'Ball Shape', 'Hook Length', 'Oil Volume', 'Pattern Length', 'Lane Condition']


def get(url):
    for t in range(3):
        try:
            with urllib.request.urlopen(urllib.request.Request(url, headers={'User-Agent': UA}), timeout=40) as r:
                return r.read()
        except urllib.error.HTTPError as e:
            if e.code in (403, 404, 410):
                return None
        except Exception:
            pass
        time.sleep(2 + 3 * t)
    return None


def slug(name):
    s = name.lower().replace('!q', 'iq').replace('с', 'c').replace('С', 'c')
    s = re.sub(r"[/.'’]", '', s)
    return re.sub(r'[^a-z0-9]+', '-', s).strip('-')


def bars(page):
    """The rating bars: {name: mean lit segment (1..11)}."""
    m = re.search(rb'ITEM_CLICKABLE_FILTERS\s*=\s*', page)
    if not m:
        return {}
    i = page.find(b'[', m.end())
    depth, j = 0, i
    while j < len(page):
        c = page[j:j + 1]
        if c == b'[':
            depth += 1
        elif c == b']':
            depth -= 1
            if depth == 0:
                break
        j += 1
    try:
        filters = json.loads(page[i:j + 1])
    except ValueError:
        return {}
    out = {}
    for f in filters:
        segs = [int(v['name'][8:]) for v in f.get('values', []) if str(v.get('name', '')).startswith('segment-') and v['name'][8:].isdigit()]
        if f.get('name') in BARS and segs:
            out[f['name']] = sum(segs) / len(segs)
    return out


def main():
    req = json.load(open(os.path.join(HERE, 'request.json')))
    w = csv.writer(sys.stdout)
    w.writerow(['name', 'game_hook', 'game_length', 'game_power', 'game_polishing', 'link', 'cover', 'coverstock', 'finish', 'rg', 'diff', 'asym',
                'imp_hook', 'imp_length', 'imp_hook_raw', 'imp_length_raw'] + [b.lower().replace(' ', '_') for b in BARS] +
               ['page_lb', 'w_lb', 'w_rg', 'w_diff', 'w_asym', 'w_hook', 'w_length', 'w_hook_raw', 'w_length_raw'])
    for name, gh, gl, gp, gpol in req.get('bars', []):
        for pre in ('storm', 'roto-grip', '900-global'):
            url = 'https://www.stormbowling.com/%s-%s-bowling-ball' % (pre, slug(name))
            page = get(url)
            if not page or b'itemprop="sku"' not in page:
                continue
            open('/tmp/bars_page.txt', 'wb').write(page)
            r = subprocess.run([KIT, 'parse', url, '/tmp/bars_page.txt'], capture_output=True, text=True)
            try:
                p = json.loads(r.stdout)
            except ValueError:
                p = {}
            q = {}
            if p.get('weightsUrl'):   # the store's every-weight numbers, as the phone uses them (the 15 lb ball)
                try:
                    rq = urllib.request.Request(p['weightsUrl'], data=p['weightsBody'].encode(), headers={
                        'User-Agent': 'Mozilla/5.0', 'Content-Type': 'application/json', 'X-Requested-With': 'XMLHttpRequest'})
                    open('/tmp/bars_weights.json', 'wb').write(urllib.request.urlopen(rq, timeout=30).read())
                    r2 = subprocess.run([KIT, 'parse', url, '/tmp/bars_page.txt', '/tmp/bars_weights.json'], capture_output=True, text=True)
                    q = json.loads(r2.stdout)
                except Exception:
                    q = {}
            b = bars(page)
            w.writerow([name, gh, gl, gp, gpol, url, p.get('cover'), p.get('coverstock'), p.get('finish'), p.get('rg'), p.get('diff'), p.get('asym'),
                        p.get('hook'), p.get('length'), p.get('hookRaw'), p.get('lengthRaw')] + ['%.2f' % b[x] if x in b else '' for x in BARS] +
                       [p.get('specLb'), q.get('specLb'), q.get('rg'), q.get('diff'), q.get('asym'), q.get('hook'), q.get('length'), q.get('hookRaw'), q.get('lengthRaw')])
            sys.stdout.flush()
            break
        time.sleep(0.5)


if __name__ == '__main__':
    main()
