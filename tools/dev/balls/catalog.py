#!/usr/bin/env python3
"""Every bowling ball on the makers' own sites, for the list of balls to map (tools/dev/balls/ball_list.csv,
docs/BALL_LIBRARY.md): brand, name, product link, whether the game already has it (the phone refuses those: ballkit
ingame, the same check), and for Storm, Roto Grip and 900 Global whether the ball has Storm's 360-degree frames.

  python3 tools/dev/balls/catalog.py [--frames] [--only BRAND] > ball_list.csv      (needs tools/dev/balls/ballkit)

Sites: the Shopify stores (Hammer, Ebonite, Track, Columbia 300: Brunswick's brands on Shopify) list their products at
/products.json; Storm's site lists Storm's, Roto Grip's and 900 Global's balls on its paged catalog
(/products/equipment/bowling-balls/24/1/<page>/: 66 balls in December 2026); Motiv's own site lists its balls by
category (/products/balls/<category>/, retired balls included; each ball a short ./n_<id> link that leads to its
page). Brunswick, DV8 and Radical answered no product list (December 2026). --only BRAND lists one maker. --frames opens each
Storm-family page for its SKU and asks whether frame 0 of its turntable is there (slower). Runs in
.github/workflows/balls.yml ("catalog": true in tools/dev/balls/request.json); the sites can't be reached from every
machine. Only the standard library."""
import csv, html, json, os, re, subprocess, sys, time, urllib.error, urllib.request

HERE = os.path.dirname(os.path.abspath(__file__))
KIT = os.environ.get('BALLKIT', os.path.join(HERE, 'ballkit'))
UA = 'Mozilla/5.0 (iPhone; CPU iPhone OS 18_0 like Mac OS X) AppleWebKit/605.1.15 (KHTML, like Gecko) Version/18.0 Mobile/15E148 Safari/604.1'

SHOPIFY = [('Hammer', 'https://hammerbowling.com'), ('Brunswick', 'https://brunswickbowling.com'),
           ('Ebonite', 'https://ebonite.com'), ('Track', 'https://trackbowling.com'), ('Radical', 'https://radicalbowling.com'),
           ('DV8', 'https://dv8bowling.com'), ('Columbia 300', 'https://columbia300.com')]
NOT_BALLS = re.compile(r'(?i)\b(bag|tote|roller|shoe|shirt|jersey|polo|hat|cap|towel|grip|tape|insert|cleaner|'
                       r'pad|sock|glove|wrist|support|backpack|cover|hoodie|jacket|apparel|accessor|kit|gift|card|'
                       r'thumb|slug|ball cup|seesaw|cup|shammy|polish|sticker|decal|mask|bottle)\b')


def get(url, head=False, tries=3):
    for t in range(tries):
        try:
            req = urllib.request.Request(url, method='HEAD' if head else 'GET', headers={'User-Agent': UA, 'Accept': '*/*'})
            with urllib.request.urlopen(req, timeout=40) as r:
                return r.status, (b'' if head else r.read())
        except urllib.error.HTTPError as e:
            if e.code in (403, 404, 410) or t == tries - 1:
                return e.code, b''
        except Exception:
            if t == tries - 1:
                return -1, b''
        time.sleep(2 + 3 * t)


def ingame(brand, name, url):
    r = subprocess.run([KIT, 'ingame', brand, name, url], capture_output=True, text=True)
    return r.stdout.strip() if r.returncode == 0 else ''


def shopify(brand, base):
    out = []
    for page in range(1, 20):
        st, body = get('%s/products.json?limit=250&page=%d' % (base, page))
        if st != 200:
            if page == 1:
                print('  %s: no products.json (%s)' % (base, st), file=sys.stderr)
            break
        try:
            prods = json.loads(body).get('products', [])
        except ValueError:
            break
        if not prods:
            break
        for p in prods:
            title, typ, tags = p.get('title', ''), p.get('product_type', ''), ' '.join(p.get('tags', []) if isinstance(p.get('tags'), list) else [p.get('tags', '')])
            ball = re.search(r'(?i)ball', typ) or re.search(r'(?i)\bbowling ball', tags) or re.search(r'(?i)RG\s*\(|DIFF\s*\(|COVERSTOCK', p.get('body_html') or '')
            if not ball or NOT_BALLS.search(title) or re.search(r'(?i)\bspare\b.*\bplastic|\bpolyester\b', typ):
                continue
            out.append((brand, html.unescape(title).strip(), '%s/products/%s' % (base, p.get('handle'))))
        time.sleep(1)
    return out


def commercebuild(frames):
    """Storm's site lists Storm's, Roto Grip's and 900 Global's balls together (paged); the brand is the link's start."""
    out, seen = [], set()
    base = 'https://www.stormbowling.com'
    for page in range(1, 40):
        st, body = get('%s/products/equipment/bowling-balls/24/1/%d/' % (base, page))   # (24 a page, sort 1, page n)
        if st != 200:
            print('  %s catalog page %d: %s' % (base, page, st), file=sys.stderr)
            break
        links = re.findall(r'href="(?:https://www\.stormbowling\.com)?/((?:storm|roto-grip|900-global)-[a-z0-9-]+-bowling-ball)/?"', body.decode('utf-8', 'replace'))
        new = [l for l in dict.fromkeys(links) if l not in seen]
        if not new:
            break
        for slug in new:
            seen.add(slug)
            brand = 'Storm' if slug.startswith('storm-') else 'Roto Grip' if slug.startswith('roto-grip-') else '900 Global'
            rest = re.sub(r'^(storm|roto-grip|900-global)-', '', slug)[:-len('-bowling-ball')]
            name = ' '.join(w.upper() if len(w) <= 2 and w not in ('of', 'up') else w.capitalize() for w in rest.split('-'))
            name = re.sub(r'(?i)\bIQ\b', '!Q', name)
            url = '%s/%s' % (base, slug)
            tt = ''
            if frames:
                st3, pg = get(url)
                sku = re.search(rb'itemprop="sku" content="([^"]+)"', pg or b'')
                title = re.search(rb'<h1[^>]*itemprop="name"[^>]*>(.*?)</h1>', pg or b'', re.S)
                if title:
                    t = html.unescape(re.sub(rb'<[^>]+>', b'', title.group(1)).decode('utf-8', 'replace')).strip()
                    if t:
                        name = ' '.join(w if w.startswith('!') or any(ch.isdigit() for ch in w) else w.capitalize() for w in t.split())
                if sku:
                    s_ = sku.group(1).decode()
                    st4, _ = get('https://stormproducts.nyc3.cdn.digitaloceanspaces.com/product_pages/Balls/Sequencing/%s/%s_00000.png' % (s_, s_), head=True, tries=2)
                    tt = 'yes' if st4 == 200 else 'no'
                time.sleep(0.4)
            out.append((brand, tidy(name), url, tt))
        time.sleep(1)
    return out


def final_url(url):
    """Where a link leads (Motiv's ./n_<id> links redirect to the ball's page)."""
    for t in range(3):
        try:
            with urllib.request.urlopen(urllib.request.Request(url, headers={'User-Agent': UA, 'Accept': '*/*'}), timeout=40) as r:
                return r.geturl()
        except Exception:
            time.sleep(2 + 3 * t)
    return url


def motiv():
    """Motiv's balls: its ball index's categories (spare balls left out, as the other makers'), each category's
    product cards (<a href="./n_<id>">...<span class="title">name</span>), each link followed to the ball's page."""
    base = 'https://www.motivbowling.com'
    out, seen = [], set()
    st, idx = get(base + '/products/balls/')
    if st != 200:
        print('  %s: no ball index (%s)' % (base, st), file=sys.stderr)
        return out
    cats = list(dict.fromkeys(re.findall(r'href="\./products/balls/([a-z0-9-]+)/"', idx.decode('utf-8', 'replace'))))
    for cat in cats:
        if cat in ('spare',):
            continue
        st, body = get('%s/products/balls/%s/' % (base, cat))
        if st != 200:
            print('  %s/%s: %s' % (base, cat, st), file=sys.stderr)
            continue
        page = body.decode('utf-8', 'replace')
        i = page.find('class="product-index"')
        page = page[i:] if i >= 0 else page
        for node, title in re.findall(r'<a href="\./(n_\d+)"[^>]*>(?:(?!</a>).)*?<span class="title">(.*?)</span>', page, re.S):
            name = html.unescape(re.sub(r'<[^>]+>', '', title)).strip()
            if node in seen or not name or NOT_BALLS.search(name):
                continue
            seen.add(node)
            out.append(('Motiv', name, final_url('%s/%s' % (base, node))))
            time.sleep(0.3)
        time.sleep(1)
    return out


def tidy(name):
    """Storm's page titles are capitals: Roman numerals and abbreviations back in capitals after title-casing."""
    fix = {'Ii': 'II', 'Iii': 'III', 'Iv': 'IV', 'A.i.': 'A.I.', 'Vp': 'VP', 'Sos': 'SOS', 'Rst': 'RST', 'Pwba': 'PWBA',
           'Rg': 'RG', 'Tour-x': 'Tour-X', '78/u': '78/U'}
    words = [fix.get(w, w.upper() if re.fullmatch(r'[A-Za-z](/[A-Za-z])+', w) else w) for w in name.split()]
    return re.sub(r'^Storm ', '', ' '.join(words))


def main(argv):
    frames = '--frames' in argv
    only = argv[argv.index('--only') + 1].lower() if '--only' in argv and argv.index('--only') + 1 < len(argv) else ''
    w = csv.writer(sys.stdout)
    w.writerow(['brand', 'name', 'link', 'in_game', 'turntable', 'status'])
    n = 0
    if not only or only in ('storm', 'roto grip', '900 global'):
        for b, name, url, tt in commercebuild(frames):
            if only and b.lower() != only:
                continue
            w.writerow([b, name, url, ingame(b, name, url), tt, 'to map'])
            n += 1
    for brand, base in SHOPIFY:
        if only and brand.lower() != only:
            continue
        for b, name, url in shopify(brand, base):
            w.writerow([b, name, url, ingame(b, name, url), '', 'to map'])
            n += 1
    if not only or only == 'motiv':
        for b, name, url in motiv():
            w.writerow([b, name, url, ingame(b, name, url), '', 'to map'])
            n += 1
    print('%d balls' % n, file=sys.stderr)


if __name__ == '__main__':
    main(sys.argv[1:])
