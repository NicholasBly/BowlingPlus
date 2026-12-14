#!/usr/bin/env python3
"""The ball texture pipeline (docs/BALL_LIBRARY.md): for each product link, does what the phone's import does and
saves every step, so a person or an AI agent can look at the result before a ball goes into the ready-made list.

  python3 tools/dev/balls/fetch_ball.py OUTDIR LINK [LINK ...]      (needs Pillow and tools/dev/balls/ballkit)

For each link, OUTDIR/<name>/ gets:
  page.txt         the page as fetched (a Shopify store's product: its .json, as the phone reads it)
  spec.json        what the import reads from it (ballkit parse: the specs, the game's numbers, the photo, the frames)
  photo.png        the maker's photo; frame_NN.png Storm's 360-degree frames when the ball has them
  sheet.png        the game's 512 texture sheet the phone would make (ballkit build)
  views.png        that sheet on the ball from 8 sides, the top and the bottom
  camera.png       each 5th turntable frame next to the sheet seen through the turntable's camera (they should match)
  contact.jpg      photo + views in one picture, for a quick look
  build.json       how it was made, the turntable's fitted camera and how far apart its frames still are (lower is better)
  fit.txt          the turntable's camera fitted from the frames (ballkit fit)
and OUTDIR/summary.json lists every ball. With --log, the job log also gets contact.jpg and camera.png as small
pictures (between "===== IMAGE ..." lines: python3 tools/dev/balls/fit_balls.py images LOG DIR cuts them out), and with
--log-frames N each turntable frame at N pixels (PNG with its cut-out) for working on the turntable code elsewhere. Runs in .github/workflows/balls.yml (the makers' sites can't be reached
from every machine). Nothing here ships with BowlingPlus: the phone fetches the maker's own pictures itself."""
import base64, io, json, os, re, struct, subprocess, sys, time, urllib.error, urllib.request

from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
KIT = os.environ.get('BALLKIT', os.path.join(HERE, 'ballkit'))
UA = 'Mozilla/5.0 (iPhone; CPU iPhone OS 18_0 like Mac OS X) AppleWebKit/605.1.15 (KHTML, like Gecko) Version/18.0 Mobile/15E148 Safari/604.1'


def get(url, tries=4):
    """The bytes at url, or None for a 404. A busy site (429, 5xx) is asked again after a pause, as the phone does."""
    for t in range(tries):
        try:
            req = urllib.request.Request(url, headers={'User-Agent': UA, 'Accept': '*/*'})
            with urllib.request.urlopen(req, timeout=60) as r:
                return r.read()
        except urllib.error.HTTPError as e:
            if e.code in (403, 404, 410):
                return None
            if t == tries - 1:
                raise
            time.sleep(2 + 3 * t)
        except Exception:
            if t == tries - 1:
                raise
            time.sleep(2 + 3 * t)


def save_rgba(data, path_png, path_rgba):
    im = Image.open(io.BytesIO(data)).convert('RGBA')
    im.save(path_png)
    with open(path_rgba, 'wb') as f:
        f.write(b'BPRGBA01' + struct.pack('<II', im.width, im.height) + im.tobytes())
    return im.size


def kit(*args):
    r = subprocess.run([KIT] + list(args), capture_output=True, text=True)
    return r.returncode, r.stdout.strip(), r.stderr.strip()


def slug(link):
    s = link.split('?')[0].rstrip('/').split('/')[-1]
    s = re.sub(r'(?i)-?bowling-ball$', '', s)
    return re.sub(r'[^A-Za-z0-9_-]+', '-', s).strip('-') or 'ball'


def one(outdir, link):
    d = os.path.join(outdir, slug(link))
    os.makedirs(d, exist_ok=True)
    res = {'link': link, 'dir': os.path.basename(d)}
    rc, out, err = kit('readymade', link)   # a ready-made ball with its own numbers and photos of its sides: no page
    page = b''
    if rc == 0:
        spec = json.loads(out)
        views = spec.pop('views', [])
        with open(os.path.join(d, 'views.json'), 'w') as f:
            json.dump(views, f, indent=1)
        came = 0
        for i, v in enumerate(views):
            data = get(v['url'], tries=3)
            if data:
                save_rgba(data, os.path.join(d, 'view_%02d.png' % i), os.path.join(d, 'view_%02d.rgba' % i))
                came += 1
        res['views'] = '%d of %d' % (came, len(views))
    else:
        rc, fetch_url, _ = kit('fetchurl', link)
        page = get(fetch_url)
        if page is None:
            res['error'] = 'page not found'
            return res
        with open(os.path.join(d, 'page.txt'), 'wb') as f:
            f.write(page)
        rc, out, err = kit('parse', link, os.path.join(d, 'page.txt'))
        try:
            spec = json.loads(out)
        except ValueError:
            res['error'] = 'parse failed: ' + (err or out)[:200]
            return res
    if spec.get('weightsUrl'):   # Storm-family: every weight's RG from the store's product search, as the phone does
        try:
            req = urllib.request.Request(spec['weightsUrl'], data=spec['weightsBody'].encode(), headers={
                'User-Agent': 'Mozilla/5.0', 'Content-Type': 'application/json', 'X-Requested-With': 'XMLHttpRequest'})
            with open(os.path.join(d, 'weights.json'), 'wb') as f:
                f.write(urllib.request.urlopen(req, timeout=30).read())
            rc, out, err = kit('parse', link, os.path.join(d, 'page.txt'), os.path.join(d, 'weights.json'))
            spec = json.loads(out)
        except Exception as e:
            print('weights for %s: %s' % (link, e))
    if not os.path.exists(os.path.join(d, 'views.json')):   # a read page's ready-made photos (Venom Shock's front and back)
        rc3, vout, _ = kit('views', link)
        views = json.loads(vout) if rc3 == 0 and vout.strip() else []
        if views:
            with open(os.path.join(d, 'views.json'), 'w') as f:
                json.dump(views, f, indent=1)
            came = 0
            for i, v in enumerate(views):
                data = get(v['url'], tries=3)
                if data:
                    save_rgba(data, os.path.join(d, 'view_%02d.png' % i), os.path.join(d, 'view_%02d.rgba' % i))
                    came += 1
            res['views'] = '%d of %d' % (came, len(views))
    with open(os.path.join(d, 'spec.json'), 'w') as f:
        json.dump(spec, f, indent=1)
    print('===== WEIGHTS %s: %s lb, RG %s, diff %s, asym %s, from the store: %s, hook %s, length %s, %s' % (
        spec.get('name'), spec.get('specLb'), spec.get('rg'), spec.get('diff'), spec.get('asym'), spec.get('weightsUsed'),
        spec.get('hook'), spec.get('length'), spec.get('cover')))
    if os.environ.get('BALLS_SHOW_LINES') and page[:1] == b'{':   # the parser's view of a Shopify description (to fix a parse)
        rc2, lines, _ = kit('lines', os.path.join(d, 'page.txt'))
        print('===== LINES %s' % os.path.basename(d))
        print('\n'.join(lines.splitlines()[:120]))
        print('===== LINES END')
    res.update({k: spec.get(k) for k in ('brand', 'name', 'coverstock', 'finish', 'hook', 'length', 'error')})
    if not spec.get('ok'):
        return res
    if spec.get('image'):
        data = get(spec['image'])
        if data:
            res['photo'] = '%dx%d' % save_rgba(data, os.path.join(d, 'photo.png'), os.path.join(d, 'photo.rgba'))
    frames = 0
    if spec.get('spinBase'):
        for i in range(30):   # Storm's viewer: 30 frames, <base>00000.png .. 00029.png
            data = get('%s%05d.png' % (spec['spinBase'], i), tries=3)
            if data is None:
                break
            save_rgba(data, os.path.join(d, 'frame_%02d.png' % i), os.path.join(d, 'frame_%02d.rgba' % i))
            frames += 1
        with open(os.path.join(d, 'frames.txt'), 'w') as f:
            f.write('%d\n' % frames)
    res['frames'] = frames
    rc, out, err = kit('build', d)
    try:
        res['build'] = json.loads(out)
    except ValueError:
        res['build'] = {'ok': False, 'error': (err or out)[:300]}
    with open(os.path.join(d, 'build.json'), 'w') as f:
        json.dump(res['build'], f, indent=1)
    if frames >= 4:
        rc, out, err = kit('fit', d)
        with open(os.path.join(d, 'fit.txt'), 'w') as f:
            f.write(out + ('\n' + err if err else '') + '\n')
        res['fit'] = out.splitlines()[1:4]
    # a quick look: the photo and the views, smaller PNGs for the rest
    for name in ('sheet.png', 'views.png', 'camera.png', 'icon.png'):
        p = os.path.join(d, name)
        if os.path.exists(p):
            Image.open(p).save(p)
    if os.path.exists(os.path.join(d, 'views.png')):
        v = Image.open(os.path.join(d, 'views.png')).convert('RGB')
        sheet = Image.new('RGB', (v.width + v.height, v.height), (40, 40, 40))
        if os.path.exists(os.path.join(d, 'photo.png')):
            ph = Image.open(os.path.join(d, 'photo.png')).convert('RGBA')
            ph.thumbnail((v.height, v.height))
            sheet.paste(ph, (0, 0), ph)
        sheet.paste(v, (v.height, 0))
        sheet.save(os.path.join(d, 'contact.jpg'), quality=85)
    return res


_shown = [0]


def show(path, name, biggest, kind):
    """A picture into the log, in tools/dev/balls/image_peek.py's form (fit_balls.py images cuts it out)."""
    if not os.path.exists(path):
        return
    im = Image.open(path)
    w, h, mode = im.width, im.height, im.mode
    im = im.convert('RGBA' if kind == 'png' else 'RGB')
    im.thumbnail((biggest, biggest))
    out = io.BytesIO()
    im.save(out, 'PNG' if kind == 'png' else 'JPEG', **({} if kind == 'png' else {'quality': 85}))
    print('===== IMAGE %d %s %dx%d %s -> %dx%d %s' % (_shown[0], name, w, h, mode, im.width, im.height, kind))
    b = base64.b64encode(out.getvalue()).decode()
    for i in range(0, len(b), 120):
        print(b[i:i + 120])
    print('===== IMAGE END')
    _shown[0] += 1


def main(argv):
    if len(argv) < 2:
        sys.exit(__doc__)
    log, frames_px = False, 0
    while argv and argv[0].startswith('--'):
        if argv[0] == '--log':
            log, argv = True, argv[1:]
        elif argv[0] == '--log-frames':
            log, frames_px, argv = True, int(argv[1]), argv[2:]
        else:
            sys.exit('unknown option ' + argv[0])
    outdir, links = argv[0], argv[1:]
    os.makedirs(outdir, exist_ok=True)
    allres = []
    for link in links:
        try:
            r = one(outdir, link)
        except Exception as e:
            r = {'link': link, 'error': '%s: %s' % (type(e).__name__, e)}
        allres.append(r)
        print(json.dumps(r))
        if log and r.get('dir'):
            d = os.path.join(outdir, r['dir'])
            show(os.path.join(d, 'contact.jpg'), r['dir'] + '__contact', 1280, 'jpg')
            show(os.path.join(d, 'camera.png'), r['dir'] + '__camera', 640, 'jpg')
            for i in range(r.get('frames', 0) if frames_px else 0):
                show(os.path.join(d, 'frame_%02d.png' % i), r['dir'] + '__frame_%02d' % i, frames_px, 'png')
    with open(os.path.join(outdir, 'summary.json'), 'w') as f:
        json.dump(allres, f, indent=1)


if __name__ == '__main__':
    main(sys.argv[1:])
