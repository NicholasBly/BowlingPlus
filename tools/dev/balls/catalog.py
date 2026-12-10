#!/usr/bin/env python3
"""Every bowling ball on the makers' own sites, for the list of balls to map (tools/dev/balls/ball_list.csv,
docs/BALL_LIBRARY.md): brand, name, product link, whether the game already has it (the phone refuses those: ballkit
ingame, the same check), and for Storm, Roto Grip and 900 Global whether the ball has Storm's 360-degree frames.

  python3 tools/dev/balls/catalog.py [--frames] > ball_list.csv      (needs tools/dev/balls/ballkit)

Sites: the Shopify stores (Hammer and the other Brunswick brands, and any other maker on Shopify) list their products
at /products.json; Storm, Roto Grip and 900 Global (commercebuild) list theirs in /sitemap.xml. --frames opens each
Storm-family page for its SKU and asks whether frame 0 of its turntable is there (slower). Runs in
.github/workflows/balls.yml ("catalog": true in tools/dev/balls/request.json); the sites can't be reached from every
machine. Only the standard library."""
import csv, html, json, os, re, subprocess, sys, time, urllib.error, urllib.request

HERE = os.path.dirname(os.path.abspath(__file__))
KIT = os.environ.get('BALLKIT', os.path.join(HERE, 'ballkit'))
UA = 'Mozilla/5.0 (iPhone; CPU iPhone OS 18_0 like Mac OS X) AppleWebKit/605.1.15 (KHTML, like Gecko) Version/18.0 Mobile/15E148 Safari/604.1'

SHOPIFY = [('Hammer', 'https://hammerbowling.com'), ('Brunswick', 'https://brunswickbowling.com'),
           ('Ebonite', 'https://ebonite.com'), ('Track', 'https://trackbowling.com'), ('Radical', 'https://radicalbowling.com'),
           ('DV8', 'https://dv8bowling.com'), ('Columbia 300', 'https://columbia300.com'), ('Motiv', 'https://motivbowling.com')]
COMMERCEBUILD = [('Storm', 'https://www.stormbowling.com'), ('Roto Grip', 'https://www.rotogrip.com'),
                 ('900 Global', 'https://www.900global.com')]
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


def commercebuild(brand, base, frames):
    out = []
    st, body = get(base + '/sitemap.xml')
    urls = re.findall(r'<loc>\s*([^<]+?)\s*</loc>', body.decode('utf-8', 'replace')) if st == 200 else []
    subs = [u for u in urls if u.endswith('.xml')]   # a sitemap index
    for sm in subs[:20]:
        st2, b2 = get(sm)
        if st2 == 200:
            urls += re.findall(r'<loc>\s*([^<]+?)\s*</loc>', b2.decode('utf-8', 'replace'))
    if not urls:
        print('  %s: no sitemap (%s)' % (base, st), file=sys.stderr)
    seen = set()
    for u in urls:
        m = re.search(r'/([a-z0-9-]+)-bowling-ball/?$', u)
        if not m or u in seen:
            continue
        seen.add(u)
        slug = m.group(1)
        slug = re.sub(r'^(storm|roto-grip|rotogrip|900-global|900global)-', '', slug)
        name = ' '.join(w.upper() if len(w) <= 2 and w not in ('of', 'up') else w.capitalize() for w in slug.split('-'))
        name = re.sub(r'(?i)\biq\b', '!Q', name)
        tt = ''
        if frames:
            st3, page = get(u)
            sku = re.search(rb'itemprop="sku" content="([^"]+)"', page or b'')
            title = re.search(rb'<h1[^>]*itemprop="name"[^>]*>(.*?)</h1>', page or b'', re.S)
            if title:
                name = html.unescape(re.sub(rb'<[^>]+>', b'', title.group(1)).decode('utf-8', 'replace')).strip().title().replace('Iq ', '!Q ')
            if sku:
                s = sku.group(1).decode()
                st4, _ = get('https://stormproducts.nyc3.cdn.digitaloceanspaces.com/product_pages/Balls/Sequencing/%s/%s_00000.png' % (s, s), head=True, tries=2)
                tt = 'yes' if st4 == 200 else 'no'
            time.sleep(0.5)
        out.append((brand, name, u, tt))
    return out


def main(argv):
    frames = '--frames' in argv
    w = csv.writer(sys.stdout)
    w.writerow(['brand', 'name', 'link', 'in_game', 'turntable', 'status'])
    n = 0
    for brand, base in COMMERCEBUILD:
        for b, name, url, tt in commercebuild(brand, base, frames):
            w.writerow([b, name, url, ingame(b, name, url), tt, 'to map'])
            n += 1
    for brand, base in SHOPIFY:
        for b, name, url in shopify(brand, base):
            w.writerow([b, name, url, ingame(b, name, url), '', 'to map'])
            n += 1
    print('%d balls' % n, file=sys.stderr)


if __name__ == '__main__':
    main(sys.argv[1:])
