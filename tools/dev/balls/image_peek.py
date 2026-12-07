#!/usr/bin/env python3
"""Prints small copies of pictures as base64, so a machine that can't reach the sites can still look at them (a ball's
product photo, a maker's performance badge, one frame of a turntable sequence). Research for the custom ball import;
run by .github/workflows/research.yml. Needs Pillow.

  python3 tools/dev/balls/image_peek.py [--max 640] URL [URL ...]

Each picture comes out between "===== IMAGE <n> <url> <w>x<h> <mode>" and "===== IMAGE END", as a JPEG (PNG when it
has transparency, which a ball photo's cut-out usually does) no bigger than --max pixels a side. To look at one:
  python3 tools/dev/balls/fit_balls.py images LOG OUTDIR       (cuts them out of a saved run log)"""
import base64, io, sys, urllib.request

from PIL import Image

UA = 'Mozilla/5.0 (iPhone; CPU iPhone OS 18_0 like Mac OS X) AppleWebKit/605.1.15 (KHTML, like Gecko) Version/18.0 Mobile/15E148 Safari/604.1'


def main(args):
    biggest = 640
    if args[:1] == ['--max']:
        biggest, args = int(args[1]), args[2:]
    for n, url in enumerate(args):
        try:
            req = urllib.request.Request(url, headers={'User-Agent': UA, 'Accept': '*/*'})
            with urllib.request.urlopen(req, timeout=60) as r:
                data = r.read()
            im = Image.open(io.BytesIO(data))
            w, h, mode = im.width, im.height, im.mode
            alpha = mode in ('RGBA', 'LA') or (mode == 'P' and 'transparency' in im.info)
            im = im.convert('RGBA' if alpha else 'RGB')
            im.thumbnail((biggest, biggest))
            out = io.BytesIO()
            im.save(out, 'PNG' if alpha else 'JPEG', **({} if alpha else {'quality': 85}))
            print('===== IMAGE %d %s %dx%d %s -> %dx%d %s' % (n, url, w, h, mode, im.width, im.height, 'png' if alpha else 'jpg'))
            b = base64.b64encode(out.getvalue()).decode()
            for i in range(0, len(b), 120):
                print(b[i:i + 120])
            print('===== IMAGE END')
        except Exception as e:
            print('===== IMAGE %d %s failed: %s' % (n, url, e))
        sys.stdout.flush()


if __name__ == '__main__':
    main(sys.argv[1:])
