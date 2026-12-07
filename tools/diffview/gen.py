#!/usr/bin/env python3
"""BowlingPlus diff viewer: the data for one push (or one commit), for the web page in tools/diffview/site.

  python3 tools/diffview/gen.py --before SHA --after SHA --branch test --out DATA_DIR [--id ID]
  python3 tools/diffview/gen.py --backfill 20 --branch test --out DATA_DIR      (one entry per commit, oldest first)

For each push it writes DATA_DIR/pushes/<id>.json and puts a summary at the top of DATA_DIR/pushes/index.json:
  - the menu as it was after the push (tabs, cards, rows: read from src/Menu.mm, so it always matches the app),
  - for each menu row (a feature): the code that runs it (functions in the game code that read its setting, call its
    BF* functions, or are only reached from those) and the changes in this push that touch that code,
  - every other change, in plain-named groups of files (tests, Android menu, documentation...),
  - for each change: where it is (file, function), what that code does (the comment above it in the source), why it
    changed (the commit messages), and, if ANTHROPIC_API_KEY is set, a one-line plain-English description from Claude.
Only the standard library: it runs in GitHub Actions (.github/workflows/diffview.yml) and on any computer.
"""
import argparse, datetime, json, os, re, subprocess, sys, urllib.request

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), '..', '..'))
REPO_URL = 'https://github.com/NicholasBly/BowlingPlus'

# ---------------------------------------------------------------------------------------------------- the files

# Files of pictures and built-in data (huge, and not code to read): a change is listed, its lines aren't.
DATA_FILES = {'src/PinPresets.h', 'src/PinGuide.h', 'src/RampLayouts.h', 'src/Logo.h', 'src/PinMesh.h', 'src/PinMask.h'}

# Plain-named groups for every file, first match wins: (name, what it is, test).
GROUPS = [
    ('Game features', "The code that does what the menu's switches say, on both iPhone and Android: it runs every frame inside the game.",
     lambda p: p in ('src/Game.mm', 'android/native/Game.cpp', 'src/AudioOut.mm', 'android/native/AudioOut.cpp') or   # (AudioOut: 1.8.2 test builds)
     p.startswith('src/shared/') or
     (p.startswith('src/') and p.endswith('.h') and p not in DATA_FILES and p not in ('src/BFShared.h', 'src/Il2Cpp.h', 'src/BPConfigStore.h'))),
    ('Pictures & built-in data', 'Built-in pins, the pin guide, obstacle layouts and the logo, stored as data inside the app.',
     lambda p: p in DATA_FILES or p.startswith('pins/') or p.startswith('patterns/')),
    ('iPhone menu & Quick bar', "What you see and tap on iPhone: the shake menu, the Quick bar, pickers and the menu button.",
     lambda p: p in ('src/Menu.mm', 'src/OilUI.mm', 'src/MenuButton.mm', 'src/Shake.mm', 'src/OilCollection.mm', 'src/Theme.h', 'src/Theme.mm', 'src/PoppinsFont.h', 'src/POPPINS-OFL.txt')),
    ('Android menu & Quick bar', "What you see and tap on Android (the Java side of the app).",
     lambda p: p.startswith('android/java/')),
    ('Saving your settings', 'Loading and saving the settings file, and the list of every setting.',
     lambda p: p in ('src/Engine.mm', 'android/native/Engine.cpp', 'src/BFShared.h', 'android/native/BFShared.h',
                     'src/BPConfigStore.h', 'src/Backup.mm')),
    ('Connecting to the game', 'How BowlingPlus finds its way into the game (its classes and methods) and talks to it.',
     lambda p: p in ('src/Il2Cpp.h', 'src/Il2Cpp.mm', 'android/native/Il2Cpp.h', 'android/native/Il2Cpp.cpp', 'Tweak.xm',
                     'android/native/Jni.cpp', 'android/native/Hooks.cpp', 'src/Bridge.mm')),
    ('Start-up, logs & network', 'Start-up, the log behind Copy log, connection fixes (IPv4, DNS) and the privacy page.',
     lambda p: p in ('src/Log.mm', 'android/native/Log.cpp', 'src/Dns.mm', 'src/Privacy.mm', 'src/SavedDataWatch.mm', 'src/RingerSound.mm')
     or p.startswith('android/native/')),
    ('Automatic checks', 'The tests that run before every build: they try the logic without a phone and must all pass.',
     lambda p: p.startswith('tools/tests/')),
    ('Emulator test runs', "Runs the real Android game in GitHub's emulator and drives it, to test without a phone.",
     lambda p: p.startswith('tools/emu/') or p == '.github/workflows/emulator.yml'),
    ('This diff viewer', 'This page and what builds it.',
     lambda p: p.startswith('tools/diffview/') or p == '.github/workflows/diffview.yml'),
    ('Building & publishing', 'How the app is built, signed and sent to Signulous and GitHub.',
     lambda p: p.startswith('.github/') or p in ('Makefile', 'control', 'BowlingPlus.plist', 'android/build.sh') or
     p.startswith('android/tools/') or p in ('tools/inject_ipa.py', 'tools/signulous_upload.py')),
    ('Developer tools', 'Tools for looking inside the game and checking the code map.',
     lambda p: p.startswith('tools/')),
    ('Notes & documentation', 'Read-me, change log, code map, test plan and research notes.',
     lambda p: p.endswith('.md') or p.startswith('docs/') or p == 'LICENSE'),
    ('Everything else', 'Files outside the groups above.', lambda p: True),
]


def group_of(path):
    for i, (name, _, test) in enumerate(GROUPS):
        if test(path):
            return i
    return len(GROUPS) - 1


def git(*args, ok=False):
    r = subprocess.run(['git', '-C', ROOT] + list(args), capture_output=True, text=True, errors='replace')
    if r.returncode and not ok:
        raise SystemExit('git %s: %s' % (' '.join(args), r.stderr.strip()))
    return r.stdout if r.returncode == 0 else ''


def show(sha, path):
    return git('show', '%s:%s' % (sha, path), ok=True)


# ---------------------------------------------------------------------------------------------------- reading code

KEYWORDS = {'if', 'for', 'while', 'switch', 'catch', 'return', 'sizeof', 'do', 'else', 'try', 'synchronized', 'new',
            'decltype', 'alignof', 'static_assert', 'defined', '__attribute__', 'operator', 'throw', 'delete'}


def clean(text):
    """The text with comments and string / char literals blanked (same length, newlines kept): braces and names in it
    are code."""
    out = list(text)
    i, n = 0, len(text)
    while i < n:
        c = text[i]
        if c == '/' and i + 1 < n and text[i + 1] == '/':
            j = text.find('\n', i)
            j = n if j < 0 else j
            for k in range(i, j): out[k] = ' '
            i = j
        elif c == '/' and i + 1 < n and text[i + 1] == '*':
            j = text.find('*/', i + 2)
            j = n if j < 0 else j + 2
            for k in range(i, j):
                if out[k] != '\n': out[k] = ' '
            i = j
        elif c == '"' or (c == "'" and not (i > 0 and (text[i - 1].isalnum() or text[i - 1] == '_'))):
            q = c
            j = i + 1
            while j < n and text[j] != q and text[j] != '\n':
                j += 2 if text[j] == '\\' else 1
            j = min(j + 1, n)
            for k in range(i + 1, j - 1):
                if out[k] != '\n': out[k] = ' '
            i = j
        else:
            i += 1
    return ''.join(out)


SIG = re.compile(r'\b([A-Za-z_]\w*)\s*\(((?:[^;{}()]|\((?:[^;{}()]|\([^;{}()]*\))*\))*)\)\s*'
                 r'(?:const\s*|noexcept\s*|override\s*|throws\s+[\w.,\s]+)*\{')
OBJC = re.compile(r'^[-+][ \t]*\([^)]*\)[ \t]*(\w+)[^;{]*\{', re.M)
SECTION = re.compile(r'^// ----+ (.+?)(?: -+)?\s*$')
IDENT = re.compile(r'[A-Za-z_]\w*')


def line_starts(text):
    starts = [0]
    for m in re.finditer('\n', text):
        starts.append(m.end())
    return starts


def line_of(starts, pos):
    lo, hi = 0, len(starts) - 1
    while lo < hi:
        mid = (lo + hi + 1) // 2
        if starts[mid] <= pos: lo = mid
        else: hi = mid - 1
    return lo + 1


def comment_above(lines, start):
    """The // comment block right above a 1-based line (joined, trimmed), or ''."""
    i = start - 2
    got = []
    while i >= 0 and lines[i].strip().startswith('//') and not SECTION.match(lines[i]):
        got.append(lines[i].strip()[2:].strip())
        i -= 1
    txt = ' '.join(reversed(got)).strip()
    txt = re.sub(r'\s+', ' ', re.sub(r'-{3,}', ' ', txt)).strip(' -')
    return txt[:420]


def functions_in(path, text):
    """Every function (C, C++, Objective-C method, Java method) in a file: name, first and last line, the comment above
    it, the section it's in, and the names it uses."""
    if not text:
        return []
    cl = clean(text)
    starts = line_starts(text)
    lines = text.split('\n')
    java = path.endswith('.java')
    # brace depth at every '{' and where it closes
    depth_at, close_of, stack = {}, {}, []
    for i, ch in enumerate(cl):
        if ch == '{':
            depth_at[i] = len(stack)
            stack.append(i)
        elif ch == '}' and stack:
            close_of[stack.pop()] = i
    want = (1, 2) if java else (0,)
    found = {}
    for m in SIG.finditer(cl):
        name = m.group(1)
        brace = m.end() - 1
        if name in KEYWORDS or depth_at.get(brace) not in want or brace not in close_of:
            continue
        found[brace] = (name, m.start(1))
    if path.endswith('.mm') or path.endswith('.xm'):
        for m in OBJC.finditer(cl):
            brace = m.end() - 1
            if depth_at.get(brace) == 0 and brace in close_of:
                found[brace] = (m.group(1), m.start())
    # sections
    sec_lines = [(i + 1, SECTION.match(l).group(1).strip(' -')) for i, l in enumerate(lines) if SECTION.match(l)]
    out = []
    for brace, (name, at) in sorted(found.items()):
        first = line_of(starts, at)
        # a signature that starts a line or two above (the return type on its own line)
        while first > 1 and lines[first - 2].strip() and not lines[first - 2].rstrip().endswith((';', '}', '{', '*/')) \
                and not lines[first - 2].strip().startswith(('//', '#', '@')) and first > line_of(starts, at) - 2:
            first -= 1
        last = line_of(starts, close_of[brace])
        sec = ''
        for ln, t in sec_lines:
            if ln <= first: sec = t
            else: break
        body = cl[at:close_of[brace] + 1]
        out.append({'name': name, 'file': path, 'start': first, 'end': last, 'what': comment_above(lines, first),
                    'section': sec, 'idents': set(IDENT.findall(body)), 'gbf': set(re.findall(r'\bgBF\.(\w+)', body))})
    return out


# ---------------------------------------------------------------------------------------------------- the menu

def objc_string(s):
    """The text of an Objective-C string literal body (\\n, \\", \\u escapes)."""
    s = s.replace('\\"', '"').replace('\\n', ' ').replace('\\\\', '\\')
    s = re.sub(r'\\u([0-9A-Fa-f]{4})', lambda m: chr(int(m.group(1), 16)), s)
    s = re.sub(r'\\U([0-9A-Fa-f]{8})', lambda m: chr(int(m.group(1), 16)), s)
    return s


def balanced(text, i):
    """From text[i] == '[' or '(' to its closing bracket (strings skipped): the end index (exclusive)."""
    pairs = {'[': ']', '(': ')', '{': '}'}
    stack = []
    j = i
    while j < len(text):
        c = text[j]
        if c == '"':
            j += 1
            while j < len(text) and text[j] != '"':
                j += 2 if text[j] == '\\' else 1
        elif c in pairs:
            stack.append(pairs[c])
        elif stack and c == stack[-1]:
            stack.pop()
            if not stack:
                return j + 1
        j += 1
    return len(text)


SYNONYMS = {'color': {'hue', 'colour'}, 'colour': {'hue', 'color'}, 'skins': {'texture'}, 'connection': {'unstick'},
            'pins': {'pin'}, 'background': {'bg'}, 'frame': {'fps'}, 'menu': {'menu'}}
ROW = re.compile(r'\[self row:@"((?:[^"\\]|\\.)*)" help:(?:@"((?:[^"\\]|\\.)*)"|nil)\s+control:')
GROUP = re.compile(r'\[self card:\[self group:@"((?:[^"\\]|\\.)*)" icon:@"((?:[^"\\]|\\.)*)" key:@"(\w+)" open:(YES|NO)')
TABS = re.compile(r'initWithItems:@\[\s*((?:@"[^"]*"\s*,?\s*)+)\]')


def config_keys(engine_text):
    """gBF field -> its key in the settings file (src/Engine.mm: if (d[@"key"]) gBF.field = ...)."""
    return {m.group(2): m.group(1) for m in re.finditer(r'd\[@"(\w+)"\]\)\s*gBF\.(\w+)\s*=', engine_text or '')}


def slug(s):
    return re.sub(r'[^a-z0-9]+', '-', s.lower()).strip('-') or 'row'


def parse_menu(text):
    """The menu from src/Menu.mm: tabs, cards (title, icon, tab) and their rows (title, help, and the names their
    control uses: settings fields, BF functions, the control's own variable and action), in the order shown."""
    tabs = ['Play', 'Oil', 'Look', 'Setup']
    m = TABS.search(text)
    if m:
        tabs = re.findall(r'@"([^"]*)"', m.group(1))
    # statements "Type *name = EXPR;" (and "self.name = EXPR;"): what each variable holds
    assign = {}
    for am in re.finditer(r'(?m)^\s*(?:[A-Z]\w+\s*\*\s*|self\.)(\w+)\s*=\s*', text):
        end = text.find(';\n', am.end())
        if end > 0:
            assign.setdefault(am.group(1), (am.end(), end))
    methods = {}
    for mm in re.finditer(r'(?m)^- \([^)]*\)(\w+)[^{]*\{', text):
        b = mm.end() - 1
        methods[mm.group(1)] = text[b:balanced(text, b)]
    rows_at = []
    for rm in ROW.finditer(text):
        cstart = rm.end()
        cend = cstart
        depth = 0
        while cend < len(text):          # the control expression runs to the row's closing ']'
            c = text[cend]
            if c in '[(':
                depth += 1
            elif c in '])':
                if depth == 0: break
                depth -= 1
            cend += 1
        control = text[cstart:cend].strip()
        rows_at.append({'pos': rm.start(), 'title': objc_string(rm.group(1)), 'help': objc_string(rm.group(2) or ''),
                        'control': control})

    lines_all = text.split('\n')

    def seeds(control, card_key='', title='', card_title=''):
        """Names a row's control leads to: its variable, its creation and the statements that wire it (addTarget...),
        its action methods' bodies. Settings named where the control is made win over those its action also touches
        (one action often syncs its neighbours)."""
        names, made, acts, seen = set(), [control], [], set()

        def follow(var):
            if var in seen or not (var in assign or ('self.' + var) in text):
                return
            seen.add(var)
            names.add(var)
            if var in assign:
                a, b = assign[var]
                made.append(text[a:b])
            for ln in lines_all:          # statements that wire it: [self.x addTarget:self action:@selector(y)...]
                if re.search(r'\b%s\b' % re.escape(var), ln) and '@selector(' in ln:
                    made.append(ln)
        for v in re.findall(r'self\.(\w+)|\b([a-z]\w*)\b', control):
            follow(v[0] or v[1])
        for t_ in list(made):
            for v in re.findall(r'self\.(\w+)', t_):
                follow(v)
        for t_ in made:
            for sel in re.findall(r'@selector\((\w+)', t_):
                names.add(sel)
                if sel in methods: acts.append(methods[sel])
        words = set(w.lower() for w in re.findall(r'[A-Za-z]{3,}', title))
        words -= set(w.lower() for w in re.findall(r'[A-Za-z]{3,}', card_title + ' ' + card_key))   # "oil" in Oil
        for w in list(words): words |= SYNONYMS.get(w, set())

        def named(fields):                # settings whose name has a word of the row's title
            return {f_ for f_ in fields if any(w in f_.lower() for w in words)}
        gbf = set(re.findall(r'\bgBF\.(\w+)', '\n'.join(made)))
        act_gbf = set(re.findall(r'\bgBF\.(\w+)', '\n'.join(acts)))
        if not gbf:
            gbf = named(act_gbf)
        if not gbf and title:             # no control to follow: a setting of this card named like the row
            gbf = {f_ for f_ in named(set(re.findall(r'\bgBF\.(\w+)', text)))
                   if card_key and f_.lower().startswith(card_key.lower()[:3])}
        if not gbf and len(act_gbf) <= 2:
            gbf = act_gbf
        bf = set(re.findall(r'\b(BF[A-Z]\w+)\s*\(', '\n'.join(made + acts))) - {'BFSaveConfig', 'BFLog', 'BFMenuVisible'}
        mj = '\n'.join(made)                 # what the control is, for the page to draw it
        bm = re.search(r'button:@"((?:[^"\\]|\\.)*)"', mj)
        if 'switchOn:' in mj: ctl = {'kind': 'switch'}
        elif 'UISlider' in mj or 'slider' in control.lower(): ctl = {'kind': 'slider'}
        elif bm: ctl = {'kind': 'button', 'text': objc_string(bm.group(1))}
        elif 'button' in mj.lower(): ctl = {'kind': 'button', 'text': ''}
        else: ctl = {'kind': 'none'}
        return sorted(gbf), sorted(bf), sorted(names), ctl

    # cards: the statement, the variables its cells use (followed through assignments), the rows they hold
    def refs(expr, depth=0, seen=None):
        seen = set() if seen is None else seen
        out = []
        expr = re.sub(r'@?"(?:[^"\\]|\\.)*"', '""', expr)      # not the words inside help texts
        for v in re.findall(r'\b([a-z]\w*)\b', expr):
            if v in assign and v not in seen and depth < 4:
                seen.add(v)
                out.append(v)
                a, b = assign[v]
                out += refs(text[a:b], depth + 1, seen)
        return out

    buttons_at = [{'pos': b.start(), 'title': objc_string(b.group(1)), 'sel': b.group(2)}
                  for b in re.finditer(r'\[self button:@"((?:[^"\\]|\\.)*)" filled:\w+ small:\w+ action:@selector\((\w+)', text)]
    in_rows = [(r['pos'], r['pos'] + len(r['control']) + 400) for r in rows_at]
    cards = []
    used = set()
    for gm in GROUP.finditer(text):
        s = gm.start()
        e = text.find(' in:stack];', s)
        stmt = text[s:e if e > 0 else s + 4000]
        tm = re.search(r'\]\s*tab:(\d+)', stmt)
        tab = int(tm.group(1)) if tm else 0
        spans = [(s, s + len(stmt))]
        for v in refs(stmt[gm.end() - s:]):
            spans.append(assign[v])
        rows = []
        for r in rows_at:
            if r['pos'] in used: continue
            if any(a <= r['pos'] < b for a, b in spans):
                rows.append(r)
                used.add(r['pos'])

        def order(r):                     # in the order the card's cells mention them
            for k, (a, b) in enumerate(spans):
                if a <= r['pos'] < b: return (k, r['pos'])
            return (99, r['pos'])
        rows.sort(key=order)
        out_rows = []
        for r in rows:
            gbf, bf, names, ctl = seeds(r['control'], gm.group(3), r['title'], objc_string(gm.group(1)))
            out_rows.append({'id': slug(r['title']), 'title': r['title'], 'help': r['help'], 'kind': 'row',
                             'gbf': gbf, 'bf': bf, 'names': names, 'ctl': ctl})
        if not out_rows:                  # a card of plain buttons (Help & diagnostics, Backup): each button a row
            for b in buttons_at:
                if b['pos'] in used or not any(a <= b['pos'] < e for a, e in spans): continue
                used.add(b['pos'])
                gbf, bf, names, _ = seeds('@selector(%s)' % b['sel'])
                out_rows.append({'id': slug(b['title']), 'title': b['title'], 'help': '', 'kind': 'button',
                                 'gbf': gbf, 'bf': bf, 'names': names + [b['sel']], 'ctl': {'kind': 'wide'}})
        cards.append({'title': objc_string(gm.group(1)), 'icon': objc_string(gm.group(2)), 'key': gm.group(3),
                      'open': gm.group(4) == 'YES', 'tab': tab, 'rows': out_rows})
    # one id per row
    seen_ids = {}
    for c in cards:
        for r in c['rows']:
            n = seen_ids.get(r['id'], 0)
            seen_ids[r['id']] = n + 1
            if n: r['id'] += '-%d' % (n + 1)
    return {'tabs': tabs, 'cards': cards}


# ---------------------------------------------------------------------------------------------------- features

GAME_CODE = lambda p: group_of(p) == 0
UI_CODE = lambda p: group_of(p) in (2, 3)
REPORTS = re.compile(r'(Debug|Text$|Status|Report|Json|Diag|Snapshot|^BFSaveConfig|^BFLoadConfig|^BFConfigSet|'
                     r'^LoadConfig|^SaveConfig|^ApplyState|^Bp\d+Log$|Lines?$|Summary)')


def feature_code(funcs, menu, rename=None):
    """Which features each game function belongs to: it reads the row's setting or calls / is one of its BF functions
    (direct), or, with none of its own, is only reached from (or shares its private variables with) such functions."""
    rows = [r for c in menu['cards'] for r in c['rows']]
    by_name = {}
    for f in funcs:
        by_name.setdefault(f['name'], []).append(f)
    debug_row = next((r['id'] for r in rows if r['title'].lower().startswith('copy debug info')), None)
    for f in funcs:
        f['features'], f['how'] = set(), {}
        if REPORTS.search(f['name']):
            if debug_row:
                f['features'].add(debug_row)
                f['how'][debug_row] = 'direct'
            continue
        for r in rows:
            if (set(r['gbf']) & f['gbf']) or (set(r['bf']) & (f['idents'] | {f['name']})):
                f['features'].add(r['id'])
                f['how'][r['id']] = 'direct'
        if len(f['features']) > 4:        # a hub (it builds or syncs the whole menu): no feature of its own
            f['features'], f['how'] = set(), {}
    # who calls whom, and the private variables (sXxx used by few functions)
    callers = {f_id: [] for f_id in range(len(funcs))}
    names = set(by_name)
    for i, f in enumerate(funcs):
        for n in f['idents'] & names:
            if n == f['name']: continue
            for j, g in enumerate(funcs):
                if g['name'] == n: callers[j].append(i)
    users = {}
    for i, f in enumerate(funcs):
        for v in f['idents']:
            if re.match(r's[A-Z]\w*$', v): users.setdefault(v, set()).add(i)
    # a dispatcher (it calls several functions that have features of their own) doesn't take its callees' features
    direct = {i for i, f in enumerate(funcs) if f['features']}
    calls = {i: set() for i in range(len(funcs))}
    for j, cs in callers.items():
        for c in cs: calls[c].add(j)
    dispatch = {i for i in range(len(funcs)) if len(calls[i] & direct) >= 3}
    for _ in range(3):
        changed = False
        for i, f in enumerate(funcs):
            if f['features'] or REPORTS.search(f['name']) or i in dispatch:
                continue
            cs = [c for c in callers[i] if not REPORTS.search(funcs[c]['name']) and c not in dispatch]
            got = set()
            if 1 <= len(cs) <= 3:
                for c in cs: got |= funcs[c]['features']
            if not got:
                for v in f['idents']:
                    us = users.get(v, ())
                    if 2 <= len(us) <= 4:
                        for u in us:
                            if u != i and not REPORTS.search(funcs[u]['name']) and u not in dispatch:
                                got |= funcs[u]['features']
            if got and len(got) <= 4:
                f['features'] = set(got)
                f['how'] = {g: 'reached' for g in got}
                changed = True
        if not changed:
            break
    if rename:                            # the old code's rows, as the new menu calls them
        for f in funcs:
            f['features'] = {rename.get(x, x) for x in f['features']}
            f['how'] = {rename.get(k, k): v for k, v in f['how'].items()}


def renames(old_menu, new_menu):
    """Old row id -> new row id for rows renamed between two menus (same card, same place in it)."""
    new_ids = {r['id'] for c in new_menu['cards'] for r in c['rows']}
    new_cards = {c['title']: c['rows'] for c in new_menu['cards']}
    out = {}
    for c in old_menu['cards']:
        for i, r in enumerate(c['rows']):
            if r['id'] in new_ids: continue
            nr = new_cards.get(c['title'])
            if nr and i < len(nr): out[r['id']] = nr[i]['id']
    return out


# ---------------------------------------------------------------------------------------------------- the diff

HUNK = re.compile(r'^@@ -(\d+)(?:,(\d+))? \+(\d+)(?:,(\d+))? @@ ?(.*)$')


def parse_diff(text):
    files, cur, hunk = [], None, None
    for line in text.split('\n'):
        if line.startswith('diff --git '):
            m = re.match(r'diff --git a/(.*) b/(.*)$', line)
            cur = {'old': m.group(1), 'path': m.group(2), 'status': 'modified', 'hunks': [], 'binary': False}
            files.append(cur)
            hunk = None
        elif cur is None:
            continue
        elif line.startswith('new file mode'):
            cur['status'] = 'added'
        elif line.startswith('deleted file mode'):
            cur['status'] = 'deleted'
        elif line.startswith('rename from '):
            cur['status'] = 'renamed'
        elif line.startswith('Binary files'):
            cur['binary'] = True
        elif line.startswith('@@'):
            m = HUNK.match(line)
            hunk = {'oldStart': int(m.group(1)), 'newStart': int(m.group(3)), 'context': m.group(5).strip(), 'lines': []}
            cur['hunks'].append(hunk)
        elif hunk is not None and line[:1] in (' ', '+', '-'):
            hunk['lines'].append([line[0], line[1:]])
        elif hunk is not None and line.startswith('\\'):
            pass
    return files


def hunk_lines(h):
    """(changed new-file line numbers, changed old-file line numbers, added, removed)."""
    o, n = h['oldStart'], h['newStart']
    new_ch, old_ch, add, rem = [], [], 0, 0
    for t, _ in h['lines']:
        if t == '+':
            new_ch.append(n); n += 1; add += 1
        elif t == '-':
            old_ch.append(o); o += 1; rem += 1
        else:
            o += 1; n += 1
    return new_ch, old_ch, add, rem


def split_hunk(h, gap=8):
    """A long hunk cut where it has a run of at least `gap` unchanged lines (3 kept on each side), so each piece sits in
    one place in the code."""
    lines = h['lines']
    pos, o, n = [], h['oldStart'], h['newStart']
    for t_, _ in lines:                       # the old / new line number of each line
        pos.append((o, n))
        if t_ != '+': o += 1
        if t_ != '-': n += 1
    cuts, i = [], 0
    while i < len(lines):
        if lines[i][0] == ' ':
            j = i
            while j < len(lines) and lines[j][0] == ' ': j += 1
            if j - i >= gap and i > 0 and j < len(lines):
                cuts.append((i + 3, j - 3))
            i = j
        else:
            i += 1
    if not cuts:
        return [h]
    out, start = [], 0
    for end, nxt in cuts + [(len(lines), None)]:
        o0, n0 = pos[start]
        out.append({'oldStart': o0, 'newStart': n0, 'context': h['context'], 'lines': lines[start:end]})
        if nxt is not None: start = nxt
    return out


def func_at(funcs, line):
    best = None
    for f in funcs:
        if f['start'] <= line <= f['end'] and (best is None or f['end'] - f['start'] < best['end'] - best['start']):
            best = f
    return best


def func_after(funcs, line, within=40):
    best = None
    for f in funcs:
        if line < f['start'] <= line + within and (best is None or f['start'] < best['start']):
            best = f
    return best


# ---------------------------------------------------------------------------------------------------- descriptions

def first_sentence(s, cap=200):
    s = s.strip()
    m = re.match(r'(.+?[.!?:])(\s|$)', s)
    s = m.group(1) if m else s
    return s if len(s) <= cap else s[:cap - 1].rstrip() + '...'


def auto_desc(h):
    add, rem = h['added'], h['removed']
    where = h.get('func') or h.get('section') or os.path.basename(h['file'])
    if h.get('replaced'): verb = 'Replaced %s with %s (%d added, %d removed)' % (h['replaced'], h['func'], add, rem)
    elif h.get('newFunc'): verb = 'New code: %s' % h['func']
    elif h.get('goneFunc'): verb = 'Removed: %s' % h['func']
    elif add and not rem: verb = 'Added %d line%s in %s' % (add, 's' * (add != 1), where)
    elif rem and not add: verb = 'Removed %d line%s from %s' % (rem, 's' * (rem != 1), where)
    else: verb = 'Changed %s (%d added, %d removed)' % (where, add, rem)
    return verb


def note_from_commits(h, commits):
    """The sentence of the change's commit messages that's about this change: it names its function or file, or the
    names in its changed lines. '' when none does."""
    changed = ' '.join(s for t_, s in h.get('lines', []) if t_ != ' ')
    names = {n for n in IDENT.findall(changed) if len(n) > 4 and (n[0].isupper() or re.search(r'[a-z][A-Z]', n))}
    func, base = h.get('func') or '', os.path.splitext(os.path.basename(h['file']))[0]
    best, score = '', 0
    for c in commits:
        if h.get('commits') and c['sha'] not in h['commits']: continue
        text = re.sub(r'\s*\n\s*', ' ', c['body'])
        parts = re.split(r'(?<=[.!?:])\s+(?=[A-Z(])|\s+- ', text)
        for s in parts:
            s = s.strip(' -')
            if len(s) < 20: continue
            words = set(IDENT.findall(s))
            sc = (5 if func and func in words else 0) + (2 if base in words or h['file'] in s else 0) + len(words & names)
            if sc > score: best, score = s, sc
    if score < 2: return ''
    return best if len(best) <= 320 else best[:317].rstrip() + '...'


def ai_describe(hunks, commits, key, cap=80):
    """One plain sentence per change from Claude (only with ANTHROPIC_API_KEY). Failures leave the change without one."""
    msgs = '\n'.join('- ' + c['subject'] for c in commits)[:1500]
    done = 0
    for h in hunks:
        if done >= cap or h.get('data'):
            continue
        diff = '\n'.join(t + s for t, s in h['lines'])[:3500]
        prompt = ("You explain code changes to someone who uses the app BowlingPlus (a mod for a bowling game) but "
                  "doesn't read code. In one short plain sentence (under 30 words, no code names unless needed), say "
                  "what this change does for the app. Commit messages of this push:\n%s\n\nFile: %s\nPart of the code: %s"
                  " (%s)\n\nThe change:\n%s" % (msgs, h['file'], h.get('func') or h.get('section') or '-',
                                                 h.get('what') or '', diff))
        body = json.dumps({'model': os.environ.get('DIFFVIEW_MODEL', 'claude-haiku-5-5'), 'max_tokens': 120,
                           'messages': [{'role': 'user', 'content': prompt}]}).encode()
        req = urllib.request.Request('https://api.anthropic.com/v1/messages', data=body, headers={
            'x-api-key': key, 'anthropic-version': '2023-06-01', 'content-type': 'application/json'})
        try:
            with urllib.request.urlopen(req, timeout=40) as r:
                out = json.load(r)
            h['ai'] = ''.join(b.get('text', '') for b in out.get('content', []) if b.get('type') == 'text').strip()
            done += 1
        except Exception as e:  # noqa: BLE001 (a description is optional)
            print('  (no AI description: %s)' % e, file=sys.stderr)
            return


# ---------------------------------------------------------------------------------------------------- one push

MAX_LINES_PER_FILE = 4000


def commits_between(before, after):
    rng = after if not before else '%s..%s' % (before, after)
    out = git('log', '--reverse', '--format=%H%x1f%an%x1f%aI%x1f%s%x1f%b%x1e', rng, ok=True)
    cs = []
    for rec in out.split('\x1e'):
        rec = rec.strip('\n')
        if not rec: continue
        sha, an, date, subj, body = (rec.split('\x1f') + [''] * 5)[:5]
        body = re.sub(r'\n?(Co-Authored-By|Claude-Session):.*', '', body).strip()
        cs.append({'sha': sha, 'author': an, 'date': date, 'subject': subj, 'body': body})
    return cs


CODE_EXT = ('.mm', '.m', '.cpp', '.cc', '.c', '.h', '.hpp', '.xm', '.java', '.inc')


def md_sections(text):
    """Markdown headings as pseudo-functions (a change in a document says which section)."""
    lines = text.split('\n')
    heads = [(i + 1, l.lstrip('#').strip()) for i, l in enumerate(lines) if re.match(r'#{1,4} ', l)]
    out = []
    for k, (ln, title) in enumerate(heads):
        end = heads[k + 1][0] - 1 if k + 1 < len(heads) else len(lines)
        out.append({'name': title[:80], 'file': '', 'start': ln, 'end': end, 'what': '', 'section': '', 'idents': set(),
                    'gbf': set(), 'features': set(), 'how': {}})
    return out


def py_defs(text):
    """Python / shell functions as pseudo-functions (by indentation / closing brace)."""
    lines = text.split('\n')
    out = []
    for i, l in enumerate(lines):
        m = re.match(r'(\s*)def (\w+)\(', l) or re.match(r'()(\w+)\(\)\s*\{', l)
        if not m: continue
        ind = len(m.group(1))
        end = i + 1
        while end < len(lines) and (not lines[end].strip() or len(lines[end]) - len(lines[end].lstrip()) > ind):
            end += 1
        out.append({'name': m.group(2), 'file': '', 'start': i + 1, 'end': end, 'what': '', 'section': '',
                    'idents': set(), 'gbf': set(), 'features': set(), 'how': {}})
    return out


def places(path, text):
    """Where things are in any file: functions for code, headings for documents, defs for scripts."""
    if not text: return []
    if path.endswith('.md'): return md_sections(text)
    if path.endswith(CODE_EXT): return functions_in(path, text)
    if path.endswith(('.py', '.sh')): return py_defs(text)
    return []


def main_place(fs):
    """The place most of a change's lines are in."""
    if not fs: return None
    count = {}
    for f in fs: count[id(f)] = count.get(id(f), 0) + 1
    best = max(count, key=count.get)
    return next(f for f in fs if id(f) == best)


def build(before, after, branch, ident=None):
    if not before or set(before) == {'0'}:
        parent = git('rev-parse', '%s^' % after, ok=True).strip()
        before = parent or None
    commits = commits_between(before, after)
    menu = parse_menu(show(after, 'src/Menu.mm'))
    keys = config_keys(show(after, 'src/Engine.mm'))
    rows = {r['id']: r for c in menu['cards'] for r in c['rows']}
    for r in rows.values():
        r['keys'] = sorted(keys[g] for g in r['gbf'] if g in keys)
    diff_args = ['diff', '--no-color', '-M', '-U3', '%s..%s' % (before, after)] if before else \
        ['show', '--no-color', '-M', '-U3', '--format=', after]
    files = parse_diff(git(*diff_args))
    paths_after = [p for p in git('ls-tree', '-r', '--name-only', after).split('\n') if p]

    # all the code after the push (the feature map is whole), and before it (the files changed)
    all_after, at_after, at_before = [], {}, {}
    for p in paths_after:
        if p.endswith(CODE_EXT) and p not in DATA_FILES and not p.startswith(('Port/', 'tools/', 'docs/')):
            fs = functions_in(p, show(after, p))
            at_after[p] = fs
            all_after += fs
    feature_code(all_after, menu)
    if before:
        old_menu = parse_menu(show(before, 'src/Menu.mm'))
        old_game = []
        for fd in files:
            if fd['old'].endswith(CODE_EXT) and fd['old'] not in DATA_FILES and fd['status'] != 'added' and \
                    not fd['old'].startswith(('Port/', 'tools/', 'docs/')):
                fs = functions_in(fd['old'], show(before, fd['old']))
                at_before[fd['old']] = fs
                old_game += fs
        # the feature map needs the whole old game code to follow calls: the files not changed are the same as after
        whole = old_game + [f for p, fs in at_after.items() if p not in at_before for f in fs]
        feature_code(whole, old_menu, renames(old_menu, menu))
    for fd in files:                      # every other file: where things are, for the descriptions
        if fd['path'] not in at_after and not fd['binary'] and fd['path'] not in DATA_FILES and fd['status'] != 'deleted':
            at_after[fd['path']] = places(fd['path'], show(after, fd['path']))
        if before and fd['old'] not in at_before and not fd['binary'] and fd['old'] not in DATA_FILES and fd['status'] != 'added':
            at_before[fd['old']] = places(fd['old'], show(before, fd['old']))

    # per commit: which files / places it touched (to say why a change was made)
    why = []
    for c in commits:
        touched = set()
        for fd in parse_diff(git('show', '--no-color', '-U0', '--format=', c['sha'], ok=True)):
            touched.add((fd['path'], None))
            for hh in fd['hunks']:
                nc, oc, _, _ = hunk_lines(hh)
                for ln in nc[:80]:
                    f = func_at(at_after.get(fd['path'], []), ln)
                    if f: touched.add((fd['path'], f['name']))
                for ln in oc[:80]:
                    f = func_at(at_before.get(fd['old'], []), ln)
                    if f: touched.add((fd['path'], f['name']))
        why.append((c['sha'], touched))

    hunks, groups = [], [{'name': g[0], 'what': g[1], 'files': [], 'changes': []} for g in GROUPS]
    features = {rid: {'changes': [], 'code': []} for rid in rows}
    for fd in files:
        path = fd['path']
        gi = group_of(path)
        add = sum(1 for h in fd['hunks'] for t_, _ in h['lines'] if t_ == '+')
        rem = sum(1 for h in fd['hunks'] for t_, _ in h['lines'] if t_ == '-')
        entry = {'path': path, 'old': fd['old'], 'status': fd['status'], 'added': add, 'removed': rem,
                 'data': path in DATA_FILES or fd['binary']}
        groups[gi]['files'].append(entry)
        if entry['data']:
            hid = len(hunks)
            hunks.append({'id': hid, 'file': path, 'group': gi, 'data': True, 'added': add, 'removed': rem,
                          'lines': [], 'features': [], 'desc': '%s %s (built-in data: %d lines added, %d removed)' % (
                              {'added': 'New file', 'deleted': 'Removed file'}.get(fd['status'], 'Updated'),
                              os.path.basename(path), add, rem), 'commits': [c['sha'] for c in commits]})
            groups[gi]['changes'].append(hid)
            continue
        fa, fb = at_after.get(path, []), at_before.get(fd['old'], [])
        names_a, names_b = {f['name'] for f in fa}, {f['name'] for f in fb}
        shown = 0
        for big in fd['hunks']:
            for h in split_hunk(big):
                nc, oc, a, r = hunk_lines(h)
                if shown > MAX_LINES_PER_FILE:
                    h['lines'] = h['lines'][:3] + [[' ', '... (%d more lines in this change: open the file)' % len(h['lines'])]]
                shown += len(h['lines'])
                rec = {'id': len(hunks), 'file': path, 'group': gi, 'oldStart': h['oldStart'], 'newStart': h['newStart'],
                       'lines': h['lines'], 'added': a, 'removed': r, 'features': []}
                new_fs = [f for f in (func_at(fa, ln) for ln in nc) if f]
                old_fs = [f for f in (func_at(fb, ln) for ln in oc) if f]
                new_main, old_main = main_place(new_fs), main_place(old_fs)
                if not new_main and not old_main and (nc or oc):     # between functions: the one right below
                    new_main = func_after(fa, nc[0]) if nc else None
                    old_main = None if new_main else (func_after(fb, oc[0]) if oc else None)
                main = new_main or old_main
                feats = set()
                for f in (new_fs + old_fs) or [m for m in (new_main, old_main) if m]:
                    feats |= f.get('features', set())
                if main:
                    rec['func'] = main['name']
                    rec['what'] = main['what']
                    if main.get('section'): rec['section'] = main['section']
                    if new_main and old_main and new_main['name'] != old_main['name'] and old_main['name'] not in names_a:
                        rec['replaced'] = old_main['name']
                    elif new_main and new_main['name'] not in names_b and fd['status'] != 'added' and before and \
                            sum(1 for f in new_fs if f is new_main) >= (new_main['end'] - new_main['start']) * 0.8:
                        rec['newFunc'] = True
                    elif old_main and not new_main and old_main['name'] not in names_a:
                        rec['goneFunc'] = True
                elif h.get('context'):
                    rec['func'] = h['context'][:60]
                changed = ' '.join(s for t_, s in h['lines'] if t_ != ' ')
                toks = set(IDENT.findall(changed))
                def names_row(rid):           # the changed lines name this row: its setting, title, saved name, BF calls
                    row = rows[rid]
                    return bool(set(row['gbf']) & toks or set(row['bf']) & toks or
                                any(('"%s"' % k) in changed for k in row['keys']) or ('"%s"' % row['title']) in changed or
                                (path == 'src/Menu.mm' and set(row['names']) & toks))
                if UI_CODE(path):                 # a menu file: the rows its changed lines name
                    feats |= {rid for rid in rows if names_row(rid)}
                if len(feats) > 1:                # the changed lines name some of the features: those
                    named = {rid for rid in feats if rid in rows and names_row(rid)}
                    if named: feats = named
                rec['features'] = sorted(f for f in feats if f in rows)
                rec['commits'] = [sha for sha, touched in why if (path, rec.get('func')) in touched] or \
                                 [sha for sha, touched in why if (path, None) in touched]
                rec['desc'] = auto_desc(rec)
                note = note_from_commits(rec, commits)
                if note: rec['note'] = note
                hunks.append(rec)
                if rec['features']:
                    for rid in rec['features']: features[rid]['changes'].append(rec['id'])
                else:
                    groups[gi]['changes'].append(rec['id'])

    # the code that runs each feature (as of this push), direct first
    for rid in features:
        code = []
        for f in all_after:
            if rid in f['features']:
                code.append({'file': f['file'], 'name': f['name'], 'start': f['start'], 'end': f['end'],
                             'what': f['what'], 'section': f['section'], 'how': f['how'].get(rid, 'reached')})
        code.sort(key=lambda c: (group_of(c['file']) != 0, c['how'] != 'direct',
                                 not c['file'].startswith(('src/Game.mm', 'src/shared')), c['file'], c['start']))
        features[rid]['code'] = code[:40]

    key = os.environ.get('ANTHROPIC_API_KEY')
    if key:
        ai_describe([h for h in hunks if not h.get('data')], commits, key)

    date = commits[-1]['date'] if commits else datetime.datetime.utcnow().isoformat()
    ident = ident or '%s-%s' % (re.sub(r'[^0-9]', '', date)[:12], after[:7])
    badges = {rid: len(v['changes']) for rid, v in features.items() if v['changes']}
    for r in rows.values():
        for k in ('names', 'bf'): r.pop(k, None)
    return {
        'id': ident, 'branch': branch, 'before': before, 'after': after, 'date': date, 'repo': REPO_URL,
        'commits': commits, 'menu': menu, 'features': features, 'hunks': hunks,
        'groups': [dict(g, index=i) for i, g in enumerate(groups) if g['files']],
        'badges': badges,
        'summary': {'files': len(files), 'added': sum(h['added'] for h in hunks), 'removed': sum(h['removed'] for h in hunks),
                    'features': len(badges), 'other': sum(len(g['changes']) for g in groups)},
    }


def save(data, out):
    os.makedirs(os.path.join(out, 'pushes'), exist_ok=True)
    with open(os.path.join(out, 'pushes', data['id'] + '.json'), 'w') as f:
        json.dump(data, f, separators=(',', ':'), default=list)
    idx_path = os.path.join(out, 'pushes', 'index.json')
    try:
        idx = json.load(open(idx_path))
    except (OSError, ValueError):
        idx = []
    idx = [e for e in idx if e['id'] != data['id']]
    idx.append({'id': data['id'], 'branch': data['branch'], 'date': data['date'], 'before': data['before'],
                'after': data['after'], 'commits': [{'sha': c['sha'], 'subject': c['subject']} for c in data['commits']],
                'badges': data['badges'], 'summary': data['summary']})
    idx.sort(key=lambda e: e['date'], reverse=True)
    with open(idx_path, 'w') as f:
        json.dump(idx, f, indent=0)
    print('%s: %d commits, %d files, %d features changed, %d other changes' % (
        data['id'], len(data['commits']), data['summary']['files'], data['summary']['features'], data['summary']['other']))


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--before', default='')
    ap.add_argument('--after', default='HEAD')
    ap.add_argument('--branch', default='test')
    ap.add_argument('--out', required=True)
    ap.add_argument('--id')
    ap.add_argument('--backfill', type=int, default=0, help='one entry per commit for the last N commits of --after')
    a = ap.parse_args()
    after = git('rev-parse', a.after).strip()
    if a.backfill:
        shas = git('log', '--format=%H', '-n', str(a.backfill), after).split()
        for sha in reversed(shas):
            save(build(None, sha, a.branch), a.out)
        return
    before = git('rev-parse', a.before).strip() if a.before and set(a.before) != {'0'} else ''
    save(build(before, after, a.branch, a.id), a.out)


if __name__ == '__main__':
    main()
