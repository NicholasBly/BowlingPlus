#!/usr/bin/env python3
"""Finds the spec sheets (and independent reviews) of the game's real balls, for fitting how the game turned each
maker's numbers into its own Power / Hook / Length. Research for the custom ball import; run by
.github/workflows/research.yml, which can reach the sites. Only the standard library.

  python3 tools/dev/balls/ball_specs.py NAME [NAME ...]
  python3 tools/dev/balls/ball_specs.py --names "Phaze II;Hy-Road;..."      (how research.yml passes them)

For each in-game name it looks for:
  - the maker's page (Storm, Roto Grip and 900 Global share one site layout: "<strong>Label:</strong> S_value"),
  - the bowlingthismonth.com review (cover, box finish, RG, differential, intermediate differential, and the
    reviewers' ratings).
Pages are found from each site's sitemap when it has one, otherwise by the sites' usual addresses. For every page
found it prints a short block: "== name | site | url" and then only the lines that look like specs or ratings, so
the run's log can be read back and parsed (tools/dev/balls/fit_balls.py)."""
import html, re, sys, time, urllib.parse, urllib.request

UA = 'Mozilla/5.0 (iPhone; CPU iPhone OS 18_0 like Mac OS X) AppleWebKit/605.1.15 (KHTML, like Gecko) Version/18.0 Mobile/15E148 Safari/604.1'
BRANDS = ['storm', 'roto-grip', '900-global']
SITES = {   # site: (sitemap urls, address guesses for a slug)
    'btm': (['https://www.bowlingthismonth.com/sitemap_index.xml', 'https://www.bowlingthismonth.com/wp-sitemap.xml',
             'https://www.bowlingthismonth.com/sitemap.xml'],
            ['https://www.bowlingthismonth.com/bowling-ball-review/%s-{s}/' % b for b in BRANDS + ['hammer']]),
    'storm': (['https://www.stormbowling.com/sitemap.xml'], ['https://www.stormbowling.com/storm-{s}-bowling-ball']),
    'rotogrip': (['https://www.rotogrip.com/sitemap.xml'], ['https://www.rotogrip.com/roto-grip-{s}-bowling-ball']),
    '900global': (['https://www.900global.com/sitemap.xml'], ['https://www.900global.com/900-global-{s}-bowling-ball']),
}
SPEC_WORDS = re.compile(r'(?i)\b(RG|radius|diff|differential|int\.?\s*diff|intermediate|mass bias|asym|finish|cover|coverstock|'
                        r'type|core|weight block|durometer|flare|symmetr|line|reviewed|release|hook|length|backend|'
                        r'breakpoint|skid|flip|rating|reaction|lane condition|total)\b')
COLOR_CODES = {'tb', 'bc', 'bo', 'bl', 'pp', 'vc', 'cc', 'pb', 'yb', 'pg', 'au', 'ink', '3tp', 'hsb', 'rap', 'pbr', 'rip', 'mm',
               'usa', 'bry', 'rsg', 'scv', 'bs', 'ps', 'bw', 'bp', 'brb', 'bcooper', 'wine', 'camo', 'x-ray', 'xray', 'b-s-y',
               'g-o', 'royal', 'cherry', 'blackout', 'off', 'emerald', 'ruby'}


def get(url, limit=None):
    req = urllib.request.Request(url, headers={'User-Agent': UA, 'Accept': '*/*'})
    try:
        with urllib.request.urlopen(req, timeout=30) as r:
            return r.status, r.geturl(), (r.read(limit) if limit else r.read()).decode('utf-8', 'replace')
    except urllib.error.HTTPError as e:
        return e.code, url, ''
    except Exception as e:
        return -1, url, str(e)


def slug(name):
    s = name.lower().replace('son!q', 'soniq').replace('!q', 'iq').replace('a.i.', 'ai').replace('&', 'and')
    s = s.replace('с', 'c')   # a Cyrillic "с" in two of the game's names
    return re.sub(r'[^a-z0-9]+', '-', s).strip('-')


def variants(name):
    """The name's slug, then the same without a colourway at the end ("tropical-surge-pb" -> "tropical-surge",
    "electrify-b-s-y" -> "electrify"), tried in that order."""
    s = slug(name)
    out = [s]
    toks = s.split('-')
    run = 0
    while run < len(toks) - 1 and len(toks[-1 - run]) == 1 and toks[-1 - run].isalpha():
        run += 1
    if run >= 2:
        toks = toks[:-run]
        out.append('-'.join(toks))
    while len(toks) > 1 and toks[-1] in COLOR_CODES:
        toks = toks[:-1]
        out.append('-'.join(toks))
    return list(dict.fromkeys(out))


def sitemap_urls(maps, depth=0, seen=None):
    seen = seen if seen is not None else set()
    urls = []
    for m in maps:
        if m in seen or len(seen) > 60:
            continue
        seen.add(m)
        st, _, body = get(m)
        if st != 200 or '<loc>' not in body:
            continue
        locs = [html.unescape(x) for x in re.findall(r'<loc>\s*([^<\s]+)\s*</loc>', body)]
        if '<sitemapindex' in body and depth < 2:
            keep = [l for l in locs if re.search(r'(?i)review|ball|product|post|page', l)] or locs
            urls += sitemap_urls(keep, depth + 1, seen)
        else:
            urls += locs
    return urls


def seg_tokens(url):
    seg = urllib.parse.urlparse(url).path.rstrip('/').rsplit('/', 1)[-1].lower()
    toks = seg.split('-')
    drop = {'storm', 'roto', 'grip', '900', 'global', 'hammer', 'bowling', 'ball', 'review'}
    return [t for t in toks if t not in drop]


def text_lines(h):
    h = re.sub(r'(?is)<(script|style|noscript)\b.*?</\1>', ' ', h)
    h = re.sub(r'(?i)</t[dh]>', ' | ', h)
    h = re.sub(r'(?i)<br\s*/?>|</(p|div|li|tr|h\d|dt|dd|section|article)>', '\n', h)
    t = html.unescape(re.sub(r'<[^>]+>', ' ', h))
    out = []
    for l in t.splitlines():
        l = re.sub(r'[ \t\xa0]+', ' ', l).strip(' |')
        if l:
            out.append(l)
    return out


def spec_block(lines):
    keep, i = [], 0
    while i < len(lines) and len(keep) < 90:
        l = lines[i]
        if len(l) <= 160 and SPEC_WORDS.search(l):
            if (l.endswith(':') or l.endswith('|')) and i + 1 < len(lines):
                l = l + ' ' + lines[i + 1]
                i += 1
            keep.append(l)
        if re.search(r'(?i)performance ratings|bowler ratings|ratings', l) and len(l) < 60:
            keep += ['  ' + x for x in lines[i + 1:i + 25] if len(x) <= 120]
            i += 25
            continue
        i += 1
    return list(dict.fromkeys(keep))


def main(names):
    found = {}
    for site, (maps, guesses) in SITES.items():
        urls = sitemap_urls(maps)
        print('# sitemap %s: %d urls' % (site, len(urls)), flush=True)
        index = {}
        for u in urls:
            if site == 'btm' and '/bowling-ball-review/' not in u:
                continue
            if site != 'btm' and 'bowling-ball' not in u:
                continue
            index.setdefault('-'.join(seg_tokens(u)), []).append(u)
        for n in names:
            hit = None
            for v in variants(n):
                if v in index:
                    hit = index[v]
                    break
            if hit:
                found.setdefault(n, []).append((site, hit[0]))
            elif not urls:
                for v in variants(n):
                    for g in guesses:
                        u = g.format(s=v)
                        st, final, body = get(u, limit=1)
                        time.sleep(0.15)
                        if st == 200:
                            found.setdefault(n, []).append((site, final))
                            break
                    else:
                        continue
                    break
    by_url = {}
    for n in names:
        for site, u in found.get(n, []):
            by_url.setdefault((site, u), []).append(n)
    for (site, u), ns in by_url.items():
        st, final, body = get(u)
        time.sleep(0.2)
        print('== %s | %s | %s | %d' % ('; '.join(ns), site, final, st))
        if st == 200:
            for l in spec_block(text_lines(body)):
                print('   ' + l[:200])
        sys.stdout.flush()
    print('# not found: ' + '; '.join(n for n in names if n not in found))

if __name__ == '__main__':
    a = sys.argv[1:]
    main([n.strip() for n in a[1].split(';') if n.strip()] if a[:1] == ['--names'] else a)
