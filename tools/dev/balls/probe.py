#!/usr/bin/env python3
"""Research helper: fetches each address in request.json's "probe" list and prints the text round each match of
its patterns (request.json "probe_patterns", regexes), to find where a maker's page gets data its scripts fill in
(Storm's per-weight RG carousel). Output lines start with "===== PROBE"."""
import json, re, sys, urllib.request

req = json.load(open('tools/dev/balls/request.json'))
pats = [re.compile(p.encode(), re.I) for p in req.get('probe_patterns', [])]
for url in req.get('probe', []):
    post = None
    if isinstance(url, dict):   # {"url": ..., "post": {...}}: a JSON POST (Storm's /api/product_search), its reply printed
        post, url = json.dumps(url['post']).encode(), url['url']
    try:
        hdr = {'User-Agent': 'Mozilla/5.0', 'Accept': '*/*'}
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
