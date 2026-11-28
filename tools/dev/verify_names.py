#!/usr/bin/env python3
"""Checks every game name BowlingPlus looks up against the game's own code: each FindClass, Meth / XM (name and
argument count), FieldOffset / Off and StaticField in the sources, against dump.cs from Il2CppDumper (net6 release)
run on the same game. Unity strips methods a game never calls, so a lookup that isn't in dump.cs returns null on a
device: the feature behind it has to have a fallback or it switches itself off.

  python3 tools/dev/verify_names.py dump.cs src/Game.mm android/native/Game.cpp ... > names.txt

Each lookup is resolved to its class when the expression it uses was assigned from FindClass in the same file
(`k = FindClass("UnityEngine", "LineRenderer")`, `N.Texture2D = FindClass(...)`); methods and fields are looked for in
that class and its base classes. Exit code 0 always: it's a report (the iOS build prints it with the game report)."""
import re, sys
from collections import defaultdict


def split_params(s):
    s = s.strip()
    if not s:
        return 0
    depth, n = 0, 1
    for ch in s:
        if ch in '<([':
            depth += 1
        elif ch in '>)]':
            depth -= 1
        elif ch == ',' and depth == 0:
            n += 1
    return n


def parse_dump(path):
    classes = {}                                   # full name ("UnityEngine.LineRenderer") -> info
    by_short = defaultdict(list)
    ns, cur = '', None
    head = re.compile(r'^(?:\[.*\]\s*)?(?:(?:public|internal|private|protected|sealed|abstract|static|readonly)\s+)*'
                      r'(class|struct|enum|interface) (.+?)(?: : (.+?))?\s*// TypeDefIndex')
    field = re.compile(r'^\t(?:\[.*\]\s*)?[^(]*?\s([\w<>`]+)(?: = [^;]*)?; // ')
    meth = re.compile(r'^\t(?:\[.*\]\s*)?[^=]*?\s([\w.<>`|]+)\((.*)\) \{ \}')
    for line in open(path, encoding='utf-8', errors='replace'):
        if line.startswith('// Namespace:'):
            ns = line.split(':', 1)[1].strip()
            continue
        m = head.match(line)
        if m:
            name = re.sub(r'<.*', '', m.group(2).strip())
            full = f'{ns}.{name}' if ns else name
            bases = [re.sub(r'<.*', '', b.strip()) for b in (m.group(3) or '').split(',') if b.strip()]
            cur = {'ns': ns, 'name': name, 'bases': bases, 'fields': set(), 'methods': defaultdict(set)}
            classes[full] = cur
            by_short[name].append(full)
            continue
        if cur is None:
            continue
        mm = meth.match(line)
        if mm:
            cur['methods'][mm.group(1)].add(split_params(mm.group(2)))
            continue
        mf = field.match(line)
        if mf:
            cur['fields'].add(mf.group(1))
    return classes, by_short


def chain(classes, by_short, full):
    seen, out = set(), []
    while full and full not in seen and full in classes:
        seen.add(full)
        out.append(classes[full])
        b = classes[full]['bases']
        nxt = None
        for cand in b[:1]:
            if cand in classes:
                nxt = cand
            else:
                ns = classes[full]['ns']
                for f in by_short.get(cand.split('.')[-1], []):
                    if f.endswith(cand) or classes[f]['ns'] in (ns, 'UnityEngine', 'System', ''):
                        nxt = f
                        break
        full = nxt
    return out


def main():
    dump, srcs = sys.argv[1], sys.argv[2:]
    classes, by_short = parse_dump(dump)
    print(f'== game names: {len(classes)} classes in {dump}')
    any_method = defaultdict(set)
    any_field = set()
    for c in classes.values():
        for k, v in c['methods'].items():
            any_method[k] |= v
        any_field |= c['fields']

    def find_class(ns, name):
        name = re.sub(r'`\d+$', '', name).replace('/', '.')
        full = f'{ns}.{name}' if ns else name
        return full if full in classes else None

    bad, ok, loose = [], 0, 0
    for src in srcs:
        text = open(src, encoding='utf-8', errors='replace').read()
        lines = text.split('\n')
        # assignments from FindClass: (line, expression, (ns, name)); function starts (column-0 lines ending in "{")
        assigns = []
        for i, line in enumerate(lines, 1):
            for m in re.finditer(r'([\w.\[\]>-]+)\s*=\s*FindClass\(\s*"([^"]*)"\s*,\s*"([^"]+)"\s*\)', line):
                assigns.append((i, m.group(1).split('->')[-1], (m.group(2), m.group(3))))
        starts = [i for i, line in enumerate(lines, 1)
                  if re.match(r'^[A-Za-z_].*\)\s*(const\s*)?\{\s*(//.*)?$', line) and not re.match(r'^(struct|enum|class|namespace)\b', line)]

        def resolve(key, at):
            import bisect as bs
            j = bs.bisect_right(starts, at) - 1
            fstart = starts[j] if j >= 0 else 0
            glob = '.' in key or re.match(r'^[sg][A-Z]', key) is not None
            best = None
            for ln, k, cls in assigns:
                if ln > at:
                    break
                if k == key and (ln >= fstart or glob):
                    best = cls
            return best

        for i, line in enumerate(lines, 1):
            if line.lstrip().startswith('//'):
                continue
            for m in re.finditer(r'FindClass\(\s*"([^"]*)"\s*,\s*"([^"]+)"\s*\)', line):
                if find_class(m.group(1), m.group(2)):
                    ok += 1
                else:
                    bad.append(f'{src}:{i}: class {m.group(1)}.{m.group(2)} not in the game')
            looks = [(m.group(2), m.group(3), int(m.group(4)), 'method') for m in
                     re.finditer(r'\b(XM|Meth)\(\s*([^,()]+?)\s*,\s*"([^"]+)"\s*,\s*(\d+)', line)]
            looks += [(m.group(2), m.group(3), None, 'field') for m in
                      re.finditer(r'\b(FieldOffset|Off|StaticField)\(\s*([^,()]+?)\s*,\s*"([^"]+)"\s*\)', line)]
            for e, name, argc, kind in looks:
                key = e.strip().lstrip('*&').split('->')[-1]
                cls = resolve(key, i)
                full = find_class(*cls) if cls else None
                if full:
                    found = False
                    for c in chain(classes, by_short, full):
                        if kind == 'method' and argc in c['methods'].get(name, ()):
                            found = True
                        if kind == 'field' and name in c['fields']:
                            found = True
                        if found:
                            break
                    where = full
                else:
                    loose += 1
                    found = (argc in any_method.get(name, ())) if kind == 'method' else (name in any_field)
                    where = f'(any class: {key} not resolved)'
                if found:
                    ok += 1
                else:
                    what = f'{name}({argc} args)' if kind == 'method' else name
                    bad.append(f'{src}:{i}: {kind} {what} not in {where}')
    print(f'{ok} found ({loose} checked against every class: their class expression was not a FindClass result)')
    print(f'{len(bad)} not in the game (null on a device: each needs a fallback or switches its feature off):')
    for b in bad:
        print('  ' + b)


if __name__ == '__main__':
    main()
