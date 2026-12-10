#!/usr/bin/env python3
"""Builds the generated half of CODEMAP.md: every function on both platforms (file, signature, one line from its
comment), every per-frame tick and what calls it, and every setting with its struct field and comment.

  python3 tools/codemap/gen.py           rewrite the part of CODEMAP.md between the GENERATED markers
  python3 tools/codemap/gen.py --check   exit 1 if that part is out of date, or if a tick or a public BF* function
                                         isn't named in the hand-written part (so the map can't drift)

Usage (from anywhere): the paths are relative to the repo root."""
import os, re, sys

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..'))
MAP = os.path.join(ROOT, 'CODEMAP.md')
BEGIN, END = '<!-- BEGIN GENERATED (tools/codemap/gen.py) -->', '<!-- END GENERATED -->'

# data headers: pictures, meshes and layouts as literals, no logic worth listing
SKIP = {'PinPresets.h', 'PinGuide.h', 'RampLayouts.h', 'PinMesh.h', 'PinMask.h', 'Logo.h'}
GROUPS = [
    ('Shared by both platforms (`src/shared/`)', 'src/shared', ('.inc',)),
    ('iOS (`src/`)', 'src', ('.mm', '.h', '.xm')),
    ('Android native (`android/native/`)', 'android/native', ('.cpp', '.h')),
    ('Android Java (`android/java/com/bowlingplus/`)', 'android/java/com/bowlingplus', ('.java',)),
    ('Host tools and checks (`tools/`)', None, None),
]
TOOL_FILES = ['tools/codemap/gen.py', 'tools/tests/common.py', 'tools/tests/static_checks.py', 'tools/tests/run_all.sh']
KEYWORDS = {'if', 'for', 'while', 'switch', 'return', 'catch', 'sizeof', 'else', 'do', 'synchronized', 'new', 'case'}


def read(rel):
    with open(os.path.join(ROOT, rel), encoding='utf-8', errors='replace') as f:
        return f.read()


def first_sentence(text):
    text = ' '.join(text.split())
    m = re.match(r'(.+?(?<!e\.g)(?<!i\.e)(?<!incl)(?<!etc)(?<! vs)[.!?:])(\s+(?=[A-Z(`"])|$)', text)
    s = m.group(1) if m else text
    s = s.rstrip(':')
    if len(s) > 140:
        s = s[:137].rstrip() + '...'
    return s.replace('|', '\\|')


def comment_above(lines, i):
    """The comment block right above line i (// lines, or a /* */ block), as text."""
    j = i - 1
    out = []
    while j >= 0 and lines[j].strip().startswith('//'):
        out.append(lines[j].strip().lstrip('/').strip())
        j -= 1
    if out:
        out.reverse()
        # a section banner (a line of dashes) titles the section, not this function
        if any(not x.strip('-= ') or BANNER.match('// ' + x) for x in out):
            return ''
        return ' '.join(out)
    if j >= 0 and lines[j].strip().endswith('*/'):
        k = j
        while k >= 0 and '/*' not in lines[k]:
            k -= 1
        block = ' '.join(l.strip().lstrip('/*').rstrip('*/').strip().lstrip('*').strip() for l in lines[k:j + 1])
        return block.replace('@param', '').strip()
    return ''


def trailing_comment(line):
    m = re.search(r'\)\s*(?:const\s*)?\{\s*//\s*(.+)$', line)
    return m.group(1).strip() if m else ''


C_DEF = re.compile(r'^(?!#|//|/\*|\}|struct\b|class\b|enum\b|typedef\b|namespace\b|union\b|@)'
                   r'([A-Za-z_][\w:<>,\*&\s]*?[\s\*&])?([A-Za-z_~][\w:]*)\s*\((.*)$')
OBJC_DEF = re.compile(r'^([-+])\s*\(([^)]*)\)\s*(.+?)\s*\{?\s*(//.*)?$')
JAVA_DEF = re.compile(r'^(\s{4}|\s{8})((?:public|private|protected|static|final|synchronized|abstract|native)\s+)*'
                      r'([\w<>\[\],.?]+(?:\s*<[^>]*>)?\s+)?(\w+)\s*\(([^)]*)\)\s*(?:throws [\w., ]+)?\s*\{')


def body_end(lines, i):
    """Index of the line holding the closing brace of the block opened on (or after) line i."""
    depth, seen = 0, False
    for k in range(i, min(len(lines), i + 20000)):
        s = re.sub(r'"(\\.|[^"\\])*"|\'(\\.|[^\'\\])*\'', '""', lines[k])
        s = s.split('//')[0]
        for ch in s:
            if ch == '{':
                depth += 1; seen = True
            elif ch == '}':
                depth -= 1
                if seen and depth == 0:
                    return k
    return i


BANNER = re.compile(r'^\s*// -{3,} ?(.+?) ?-{2,}\s*$')
RULE = re.compile(r'^\s*// ?[-=]{10,}\s*$')


def section_at(lines, i, current):
    """A section banner starting on line i ('// ---- Title ----', or a '// -----' rule with the title on the next line)."""
    m = BANNER.match(lines[i])
    if m and m.group(1).strip('-= '):
        return m.group(1).strip()
    if RULE.match(lines[i]) and i + 1 < len(lines) and lines[i + 1].strip().startswith('//') and not RULE.match(lines[i + 1]):
        t = lines[i + 1].strip().lstrip('/').strip()
        if t:
            return t
    return current


def functions(rel):
    """[(name, signature, description, first line, last line, section)] for a source file."""
    lines = read(rel).split('\n')
    out = []
    java = rel.endswith('.java')
    section = ''
    i = 0
    while i < len(lines):
        line = lines[i]
        section = section_at(lines, i, section)
        name = sig = None
        if java:
            m = JAVA_DEF.match(line)
            if m and m.group(4) not in KEYWORDS:
                name = m.group(4)
                sig = line.strip().rstrip('{').strip()
        elif (line.startswith(('-', '+')) and OBJC_DEF.match(line) and not line.startswith(('--', '++'))
              and ('{' in line.split('//')[0] or (i + 1 < len(lines) and lines[i + 1].strip().startswith('{')))):
            m = OBJC_DEF.match(line)
            head = m.group(3).split('{')[0]
            sel = re.sub(r'\([^)]*\)\s*\w+', '', head).replace(' ', '')
            name = sel or head
            sig = (m.group(1) + ' (' + m.group(2) + ')' + m.group(3)).split('{')[0].strip()
        else:
            m = C_DEF.match(line)
            if m and m.group(2) not in KEYWORDS and m.group(1) is not None:
                # the signature may run over a few lines; it must end in '{' before any ';'
                k, text = i, line
                while '{' not in text.split('//')[0] and ';' not in text.split('//')[0] and k < i + 6:
                    k += 1
                    if k >= len(lines): break
                    text += ' ' + lines[k].strip()
                head = text.split('//')[0]
                if '{' in head and ';' not in head.split('{')[0] and '=' not in head.split('(')[0]:
                    name = m.group(2)
                    sig = ' '.join(head.split('{')[0].split())
        if name:
            desc = trailing_comment(line) or comment_above(lines, i)
            end = body_end(lines, i)
            out.append((name, sig, first_sentence(desc) if desc else '', i, end, first_sentence(section)[:90]))
            if not java:
                i = max(i, end)
        i += 1
    return out


def source_files():
    files = []
    for title, d, exts in GROUPS:
        if d is None:
            files.append((title, [f for f in TOOL_FILES if os.path.exists(os.path.join(ROOT, f))]))
            continue
        names = sorted(f for f in os.listdir(os.path.join(ROOT, d)) if f.endswith(exts) and f not in SKIP)
        files.append((title, [d + '/' + f for f in names]))
    return files


def py_functions(rel):
    lines = read(rel).split('\n')
    out = []
    for i, l in enumerate(lines):
        m = re.match(r'^def (\w+)\((.*)\):', l)
        if m:
            doc = ''
            if i + 1 < len(lines) and lines[i + 1].strip().startswith('"""'):
                doc = lines[i + 1].strip().strip('"')
            out.append((m.group(1), 'def ' + m.group(1) + '(' + m.group(2) + ')', first_sentence(doc), i, i, ''))
    return out


def settings():
    eng = read('android/native/Engine.cpp')
    region = eng[eng.index('bool BFConfigSet('):eng.index('void BFLoadConfig(void) {')]
    pairs = re.findall(r'k == "(\w+)"\)\s*(?:gBF\.(\w+)|\{\})', region)
    shared = read('src/BFShared.h')
    rows = []
    for key, field in pairs:
        comment = ''
        if field:
            m = re.search(r'\b' + re.escape(field) + r'\b[^;]*;\s*//\s*(.+)', shared)
            if not m:
                m = re.search(r'\b' + re.escape(field) + r'\b[^;]*;\s*//\s*(.+)', read('android/native/BFShared.h'))
            comment = m.group(1).strip() if m else ''
        rows.append((key, field or '(marker)', first_sentence(comment) if comment else ''))
    return rows


def ticks(all_funcs):
    """[(tick, file, callers)]: every *Tick function and the functions (same platform) whose body calls it."""
    out = []
    native = [r for r in all_funcs if not r.endswith(('.java', '.py', '.sh'))]
    bodies = {}
    for rel in native:
        lines = read(rel).split('\n')
        for f in all_funcs[rel]:
            text = '\n'.join(lines[f[3]:f[4] + 1])
            bodies.setdefault(rel.split('/')[0], []).append((f[0], text[text.find('{') + 1:] if '{' in text else ''))
    for rel in native:
        for f in all_funcs[rel]:
            name = f[0]
            if not name.endswith('Tick'):
                continue
            pat = re.compile(r'(?<![\w.>])' + re.escape(name) + r'\s*\(')
            callers = sorted({n2 for n2, body in bodies[rel.split('/')[0]] if n2 != name and pat.search(body)})
            out.append((name, rel, callers))
    return out


def generate():
    groups = source_files()
    all_funcs = {}
    parts = [BEGIN, '', '## Generated index', '',
             'Rebuilt by `python3 tools/codemap/gen.py`; `--check` (in `tools/tests/run_all.sh`) fails when it is out of date. '
             'A function with no comment shows "-": give new functions a one-line comment above them.', '']
    parts += ['### Settings (key -> `BFConfig` field)', '', '| Key | Field | What it is |', '|---|---|---|']
    for key, field, comment in settings():
        parts.append(f'| `{key}` | `{field}` | {comment or "-"} |')
    parts.append('')
    for title, files in groups:
        for rel in files:
            all_funcs[rel] = py_functions(rel) if rel.endswith('.py') else ([] if rel.endswith('.sh') else functions(rel))
    parts += ['### Per-frame ticks (who calls each)', '', '| Tick | File | Called from |', '|---|---|---|']
    for name, rel, callers in sorted(ticks(all_funcs), key=lambda t: (t[1], t[0])):
        parts.append(f'| `{name}` | `{rel}` | {", ".join("`" + c + "`" for c in callers) or "-"} |')
    parts.append('')
    for title, files in groups:
        parts += [f'### {title}', '']
        for rel in files:
            funcs = all_funcs[rel]
            if not funcs:
                continue
            parts += [f'#### `{rel}` ({len(funcs)})', '', '| Function | What it does |', '|---|---|']
            last = None
            for name, sig, desc, a, b, sec in funcs:
                if sec and sec != last:
                    parts.append(f'| **{sec}** | |')
                    last = sec
                s = sig.replace('|', '\\|')
                if len(s) > 110:
                    s = s[:107] + '...'
                parts.append(f'| `{s}` | {desc or "-"} |')
            parts.append('')
    parts.append(END)
    return '\n'.join(parts) + '\n', all_funcs


def public_bf_names():
    names = set()
    for rel in ('src/BFShared.h', 'android/native/BFShared.h'):
        names |= set(re.findall(r'^\s*[\w\s\*<>]+?\b(BF[A-Z]\w+)\s*\(', read(rel), re.M))
    return names


def main():
    gen, all_funcs = generate()
    text = read('CODEMAP.md') if os.path.exists(MAP) else ''
    if BEGIN in text and END in text:
        hand = text[:text.index(BEGIN)]
        tail = text[text.index(END) + len(END):].lstrip('\n')
        current = text[text.index(BEGIN):text.index(END) + len(END)] + '\n'
    else:
        hand, tail, current = text, '', ''
    if '--check' in sys.argv:
        bad = []
        if not text:
            bad.append('CODEMAP.md is missing')
        elif current != gen:
            bad.append('the generated index is out of date: run python3 tools/codemap/gen.py')
        names = {t[0] for t in ticks(all_funcs)} | public_bf_names()
        missing = sorted(n for n in names if not re.search(r'\b' + re.escape(n) + r'\b', hand))
        if text and missing:
            bad.append('not described in the hand-written part of CODEMAP.md: ' + ', '.join(missing))
        for b in bad:
            print('  FAIL ' + b)
        if not bad:
            print(f'  ok   CODEMAP.md is current ({sum(len(v) for v in all_funcs.values())} functions, '
                  f'{len(names)} ticks and public functions described)')
        return 1 if bad else 0
    with open(MAP, 'w', encoding='utf-8') as f:
        f.write(hand.rstrip('\n') + '\n\n' + gen + (('\n' + tail) if tail else ''))
    print(f'CODEMAP.md: {sum(len(v) for v in all_funcs.values())} functions indexed')
    return 0


if __name__ == '__main__':
    sys.exit(main())
