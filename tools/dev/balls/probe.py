#!/usr/bin/env python3
"""Research helper: fetches each address in request.json's "probe" list and prints the text round each match of
its patterns (request.json "probe_patterns", regexes), to find where a maker's page gets data its scripts fill in
(Storm's per-weight RG carousel). Output lines start with "===== PROBE"."""
import json, os, re, sys, urllib.request

req = json.load(open('tools/dev/balls/request.json'))
pats = [re.compile(p.encode(), re.I) for p in req.get('probe_patterns', [])]
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
for url in req.get('probe', []):
    post = None
    if isinstance(url, dict) and 'image' in url:   # {"image": ...}: the picture into the log (fit_balls.py images)
        import fetch_ball
        data = fetch_ball.get(url['image'])
        if not data:
            print('===== PROBE %s: no picture' % url['image']); continue
        path = '/tmp/probe_%d.img' % fetch_ball._shown[0]
        open(path, 'wb').write(data)
        fetch_ball.show(path, url.get('name', url['image'].rsplit('/', 1)[-1]), int(url.get('size', 900)), 'jpg')
        continue
    if isinstance(url, dict) and 'lines' in url:   # {"lines": ...}: the page as the import's parser reads it
        import fetch_ball
        data = fetch_ball.get(url['lines'])
        if not data:
            print('===== PROBE %s: no page' % url['lines']); continue
        open('/tmp/probe_page.txt', 'wb').write(data)
        rc, out, err = fetch_ball.kit('lines', '/tmp/probe_page.txt')
        print('===== PROBE LINES %s (%d bytes)' % (url['lines'], len(data)))
        print('\n'.join(out.splitlines()[:int(url.get('max', 400))]))
        print('===== PROBE LINES END')
        continue
    if isinstance(url, dict):   # {"url": ..., "post": {...}}: a JSON POST (Storm's /api/product_search), its reply printed
        post, url = json.dumps(url['post']).encode(), url['url']
    try:
        import fetch_ball
        hdr = {'User-Agent': fetch_ball.UA if req.get('probe_phone_ua') else 'Mozilla/5.0', 'Accept': '*/*'}
        if post: hdr.update({'Content-Type': 'application/json', 'X-Requested-With': 'XMLHttpRequest'})
        r = urllib.request.urlopen(urllib.request.Request(url, data=post, headers=hdr), timeout=30)
        body = r.read()
        print('===== PROBE %s: %d bytes, %s' % (url, len(body), r.headers.get('Content-Type')))
    except Exception as e:
        extra = e.read()[:2000].decode('utf-8', 'replace') if hasattr(e, 'read') else ''
        print('===== PROBE %s: failed: %s %s' % (url, e, extra)); continue
    if post:
        print('===== PROBE REPLY %s' % body[:int(req.get('probe_reply', 20000))].decode('utf-8', 'replace'))
        continue
    if not pats:
        print('===== PROBE BODY %s' % re.sub(rb'\s+', b' ', body[:3000]).decode('utf-8', 'replace'))
    for p in pats:
        for m in list(p.finditer(body))[:int(req.get('probe_hits', 6))]:
            ctx = re.sub(rb'\s+', b' ', body[max(0, m.start() - 400):m.start() + int(req.get('probe_after', 600))]).decode('utf-8', 'replace')
            print('===== PROBE HIT %s [%s] at %d: %s' % (url.rsplit('/', 1)[-1][:40], p.pattern.decode(), m.start(), ctx))
