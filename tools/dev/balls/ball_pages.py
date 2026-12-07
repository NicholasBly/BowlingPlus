#!/usr/bin/env python3
"""Looks at bowling ball product pages the way BowlingPlus's ball import would read them, and prints what's there:
the spec fields, every picture and download, and (Storm) how many frames the ball's turntable picture sequence has.
Research for the custom ball import; run by .github/workflows/research.yml (the sites can't be reached from every
machine). Only the standard library.

  python3 tools/dev/balls/ball_pages.py URL [URL ...]

Storm (stormbowling.com): an HTML page whose spec values are written "S_<value>" (Coverstock, Finish, Symmetry...),
plus a "Ball Image" download named <BALL>_00000.png. Hammer and the other Brunswick brands (Shopify stores): the same
page with .json appended gives the product as JSON (title, body_html with the specs, images)."""
import html, json, os, re, struct, sys, urllib.parse, urllib.request, zlib
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

UA = 'Mozilla/5.0 (iPhone; CPU iPhone OS 18_0 like Mac OS X) AppleWebKit/605.1.15 (KHTML, like Gecko) Version/18.0 Mobile/15E148 Safari/604.1'


def get(url, head=False, limit=None):
    req = urllib.request.Request(url, method='HEAD' if head else 'GET', headers={'User-Agent': UA, 'Accept': '*/*'})
    try:
        with urllib.request.urlopen(req, timeout=30) as r:
            body = b'' if head else r.read(limit) if limit else r.read()
            return r.status, dict(r.headers), body
    except urllib.error.HTTPError as e:
        return e.code, dict(e.headers or {}), b''
    except Exception as e:
        return -1, {'error': str(e)}, b''


def png_info(data):
    if data[:8] != b'\x89PNG\r\n\x1a\n':
        return 'not a PNG (%r)' % data[:12]
    w, h, depth, ctype = struct.unpack('>IIBB', data[16:26])
    kinds = {0: 'grey', 2: 'RGB', 3: 'palette', 4: 'grey+alpha', 6: 'RGBA'}
    return '%dx%d %s %d-bit' % (w, h, kinds.get(ctype, ctype), depth)


def text_of(h):
    h = re.sub(r'(?is)<(script|style)\b.*?</\1>', ' ', h)
    h = re.sub(r'(?i)<br\s*/?>|</(p|div|li|tr|h\d|td|th)>', '\n', h)
    t = html.unescape(re.sub(r'<[^>]+>', ' ', h))
    return '\n'.join(re.sub(r'[ \t\xa0]+', ' ', l).strip() for l in t.splitlines() if l.strip())


def links(base, h):
    out = []
    for m in re.finditer(r'''(?i)(?:src|href|data-src|data-zoom-image|content|srcset)\s*=\s*["']([^"']+)["']''', h):
        for u in m.group(1).split(','):
            u = u.strip().split(' ')[0]
            if re.search(r'(?i)\.(png|jpe?g|webp|gif|pdf|mp4|webm|mov|glb|gltf|usdz|obj|fbx)(\?|$)', u):
                out.append(urllib.parse.urljoin(base, html.unescape(u)))
    for m in re.finditer(r'''(?i)https?:\\?/\\?/[^"'\s<>]+?\.(?:png|jpe?g|webp|pdf|mp4|webm|glb|gltf|usdz)''', h):
        out.append(m.group(0).replace('\\/', '/'))
    seen, res = set(), []
    for u in out:
        if u not in seen:
            seen.add(u)
            res.append(u)
    return res


def storm_frames(url):
    """A Storm 'Ball Image' named ..._00000.png: probe the frames after it."""
    m = re.search(r'(.*_)(\d{5})(\.png)$', url)
    if not m:
        return
    pre, n0, ext = m.group(1), int(m.group(2)), m.group(3)
    found = []
    for i in range(n0, n0 + 400):
        st, hd, _ = get('%s%05d%s' % (pre, i, ext), head=True)
        if st != 200:
            if i > n0 + 2 and len(found) and i - found[-1] > 3:
                break
            continue
        found.append(i)
    print('  frames %s: %d found (%s)' % (pre + 'NNNNN' + ext, len(found), (found[:3], found[-3:]) if found else '-'))
    if found:
        st, hd, b = get('%s%05d%s' % (pre, found[0], ext))
        print('  frame %d: %s, %d bytes' % (found[0], png_info(b), len(b)))


def show_storm(url, h):
    t = text_of(h)
    print('  title:', re.search(r'(?is)<title>(.*?)</title>', h).group(1).strip() if '<title>' in h.lower() else '-')
    specs = re.findall(r'(?m)^(.{2,40}?)\s*:?\s*\n?\s*(S_[^\n]+)$', t)
    for line in t.splitlines():
        if re.search(r'(?i)\b(radius of gyration|differential|mass bias|intermediate|coverstock|finish|durometer|symmetr|flare|weight block|core|line|rg|diff)\b', line) and len(line) < 140:
            print('  |', line)
    for k in ('Radius of Gyration', 'Differential', 'Mass Bias', 'Coverstock'):
        i = h.find(k)
        if i >= 0:
            print('  html around %r: %s' % (k, re.sub(r'\s+', ' ', h[max(0, i - 200):i + 300])))
    shown = []   # how the turntable script names its frames (its "${sku}"), and the downloads (tech sheet PDF)
    for k in ('Sequencing', 'sku', 'Reel', 'reel', 'Tech Sheet', 'Tech Data'):
        for m in re.finditer(re.escape(k), h):
            i = m.start()
            if any(abs(i - j) < 400 for j in shown) or len(shown) > 14:
                continue
            shown.append(i)
            print('  html around %r: %s' % (k, re.sub(r'\s+', ' ', h[max(0, i - 400):i + 400])))
    sku = re.search(r'itemprop="sku" content="([^"]+)"', h)
    if sku:   # the 30-frame turntable named by the SKU: which frames exist, and three of them as pictures
        base = 'https://stormproducts.nyc3.cdn.digitaloceanspaces.com/product_pages/Balls/Sequencing/%s/%s_' % (sku.group(1), sku.group(1))
        have = [i for i in range(40) if get('%s%05d.png' % (base, i), head=True)[0] == 200]
        print('  turntable %sNNNNN.png: frames %s' % (base, have))
        if have:
            try:
                import image_peek
                image_peek.main(['--max', '480'] + ['%s%05d.png' % (base, i) for i in (0, 4, 8, 15)])
            except Exception as e:
                print('  (no pictures: %s)' % e)
    for m in re.finditer(r'(?is)<script[^>]*application/ld\+json[^>]*>(.*?)</script>', h):
        print('  ld+json:', re.sub(r'\s+', ' ', m.group(1))[:800])
    for m in re.finditer(r'(?is)<iframe[^>]+src=["\']([^"\']+)', h):
        print('  iframe:', m.group(1))


def show_shopify(url):
    u = url.split('?')[0].rstrip('/')
    st, hd, b = get(u + '.json')
    print('  %s.json -> %s' % (u, st))
    if st != 200:
        return False
    p = json.loads(b.decode('utf-8', 'replace')).get('product', {})
    print('  title:', p.get('title'), '| vendor:', p.get('vendor'), '| type:', p.get('product_type'), '| tags:', p.get('tags'))
    for line in text_of(p.get('body_html') or '').splitlines():
        print('  |', line[:160])
    for im in p.get('images', []):
        print('  image %sx%s %s' % (im.get('width'), im.get('height'), im.get('src')))
    return True


def main():
    for url in sys.argv[1:]:
        print('=' * 100)
        print(url)
        st, hd, b = get(url)
        ctype = hd.get('Content-Type', hd.get('content-type', ''))
        print('  status %s, %s, %d bytes' % (st, ctype, len(b)))
        if st != 200:
            continue
        if 'image' in ctype:
            print('  ', png_info(b))
            storm_frames(url)
            continue
        h = b.decode('utf-8', 'replace')
        shopify = 'cdn.shopify.com' in h or 'Shopify.theme' in h
        print('  shopify:', shopify)
        if shopify:
            show_shopify(url)
        else:
            show_storm(url, h)
        ls = links(url, h)
        print('  %d picture / download / model links:' % len(ls))
        for u in ls[:80]:
            print('   ', u)
        for u in ls:
            if re.search(r'_\d{5}\.png$', u):
                storm_frames(u)
        pages = []   # the site's own ball pages linked from here (how its product addresses look)
        for m in re.finditer(r'''(?i)href\s*=\s*["']([^"'#]*ball[^"'#]*)["']''', h):
            u = urllib.parse.urljoin(url, html.unescape(m.group(1)))
            if u not in pages and not re.search(r'(?i)\.(png|jpe?g|webp|gif|pdf)(\?|$)', u):
                pages.append(u)
        if pages:
            print('  %d page links with "ball" in them: %s' % (len(pages), ' '.join(pages[:40])))
        if 'carousel' in url or len(h) < 20000:
            print('  --- page source (small page) ---')
            print(h[:12000])


if __name__ == '__main__':
    main()
