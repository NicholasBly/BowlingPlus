#!/usr/bin/env python3
"""Turn the screenshots in a saved emulator-trial log (tools/emu/run.sh) back into pictures.

    gh run view <id> --log > emu.log
    python3 tools/emu/shots.py emu.log out_dir      # out_dir/t30.jpg, t60.jpg, ...
"""
import base64
import os
import re
import sys


def main():
    log, out = sys.argv[1], sys.argv[2]
    os.makedirs(out, exist_ok=True)
    label, chunks, n = None, [], 0
    for line in open(log, encoding='utf-8', errors='replace'):
        line = re.sub(r'^.*?\d{4}-\d\d-\d\dT[0-9:.]+Z ', '', line.rstrip('\n'))   # the job log's own prefix
        m = re.match(r'===== SHOT (\S+) (BEGIN|END)$', line)
        if m and m.group(2) == 'BEGIN':
            label, chunks = m.group(1), []
        elif m and label:
            with open(os.path.join(out, label + '.jpg'), 'wb') as f:
                f.write(base64.b64decode(''.join(chunks)))
            n += 1
            label = None
        elif label:
            chunks.append(line.strip())
    print(f'{n} pictures in {out}')


if __name__ == '__main__':
    main()
