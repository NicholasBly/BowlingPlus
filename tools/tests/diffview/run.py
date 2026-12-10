#!/usr/bin/env python3
"""Diff viewer: runs tools/diffview/gen.py's pieces against the real menu and small samples: the menu read from
src/Menu.mm (rows, their settings, controls), functions found in code, hunks cut at long unchanged runs, files put in
plain groups, renamed rows followed, the commit sentence picked for a change, and one real push built end to end."""
import os, sys, json
ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), '..', '..', '..'))
sys.path.insert(0, os.path.join(ROOT, 'tools', 'diffview'))
import gen  # noqa: E402

checks = bad = 0


def check(ok, what):
    global checks, bad
    checks += 1
    if not ok: bad += 1
    print('  %s %s' % ('ok  ' if ok else 'FAIL', what))


menu = gen.parse_menu(open(os.path.join(ROOT, 'src', 'Menu.mm')).read())
rows = {r['title']: r for c in menu['cards'] for r in c['rows']}
cards = {c['title']: c for c in menu['cards']}
check(menu['tabs'] == ['Play', 'Oil', 'Look', 'Setup'], 'menu: the four tabs')
check(rows.get('Keep my board', {}).get('gbf') == ['keepBoard'], 'menu: Keep my board -> gBF.keepBoard')
check(rows.get('Oil color', {}).get('gbf') == ['oilHue'], "menu: Oil color -> oilHue (not every oil setting its picker syncs)")
check(rows.get('Double physics rate (experimental)', {}).get('gbf') == ['pinRate2x'], 'menu: a switch made with its setting wins over its action')
check([r['title'] for r in cards.get('Your shot', {}).get('rows', [])] == ['Keep my board', 'Camera stays at the line', 'Skip the pinsetter'],
      'menu: a card\'s rows in order')
check('Tuck it away' in [r['title'] for r in cards.get('Quick bar', {}).get('rows', [])], 'menu: rows built earlier, placed through a variable')
check(any(r['title'] == 'Copy debug info' and r['ctl']['kind'] == 'wide' for r in cards.get('Help & diagnostics', {}).get('rows', [])),
      'menu: a card of buttons shows them')
check(not any('Back up' in r['title'] for r in cards.get('Help & diagnostics', {}).get('rows', [])), "menu: words in help texts aren't variables")
check(rows.get('Keep my board', {}).get('ctl', {}).get('kind') == 'switch' and rows.get('Re-oil the lane', {}).get('ctl', {}).get('text') == 'Re-oil now',
      'menu: controls (switch, labelled button)')

src = '''// adds one
static int Add(int a) {
    return a + 1;   // "}" in a string and { in a comment
}

- (void)tapped:(UIButton *)b { gBF.keepBoard = !gBF.keepBoard; }
'''
fs = gen.functions_in('x.mm', src)
check([(f['name'], f['start'], f['end']) for f in fs] == [('Add', 2, 4), ('tapped', 6, 6)], 'code: a function and an ObjC method, first and last lines')
check(fs[0]['what'] == 'adds one' and fs[1]['gbf'] == {'keepBoard'}, 'code: the comment above, the settings read')
check(gen.clean('a("x{y}") // {') == 'a("    ")     ', "code: strings and comments aren't code")

h = {'oldStart': 1, 'newStart': 1, 'context': '', 'lines': [['+', 'a']] + [[' ', 'x']] * 12 + [['-', 'b']]}
parts = gen.split_hunk(h)
check(len(parts) == 2 and parts[1]['oldStart'] == 10 and parts[1]['newStart'] == 11, 'diff: a hunk cut at a long unchanged run, numbers right')
check(gen.GROUPS[gen.group_of('android/java/com/bowlingplus/Menu.java')][0] == 'Android menu & Quick bar' and
      gen.GROUPS[gen.group_of('tools/tests/x/run.py')][0] == 'Automatic checks' and
      gen.GROUPS[gen.group_of('src/PinPresets.h')][0] == 'Pictures & built-in data', 'files: plain groups')

old = {'cards': [{'title': 'Practice fun', 'rows': [{'id': 'backup-ball'}, {'id': 'spare'}]}]}
new = {'cards': [{'title': 'Practice fun', 'rows': [{'id': 'left-handed'}, {'id': 'spare'}]}]}
check(gen.renames(old, new) == {'backup-ball': 'left-handed'}, 'menu: a renamed row is followed (same card, same place)')

hk = {'file': 'src/Game.mm', 'func': 'HandTick', 'lines': [['+', 'sHand = GameSettingGet(12);']], 'commits': ['a']}
cm = [{'sha': 'a', 'subject': 's', 'body': 'Something else entirely here.\nHandTick caches the game value for any thread.'}]
check(gen.note_from_commits(hk, cm) == 'HandTick caches the game value for any thread.', "descriptions: the commit's sentence about this change")

head = gen.git('rev-parse', 'HEAD').strip()
par = gen.git('rev-parse', '--verify', '-q', 'HEAD~1', ok=True).strip()   # (a clone with one commit has no parent)
if not par:
    print('  (no parent commit in this clone: the last-push checks are skipped)')
else:
    d = json.loads(json.dumps(gen.build(par, head, 'test'), default=list))
    check(set(d['features']) == {r['id'] for c in d['menu']['cards'] for r in c['rows']}, 'a push: one entry per menu row')
    check(all('desc' in x and 'file' in x for x in d['hunks']), 'a push: every change described and placed')
    check(sum(len(v['changes']) for v in d['features'].values()) + d['summary']['other'] >= len([x for x in d['hunks']]) - 0,
          'a push: every change on a feature or in a group')
print('diff viewer: %d/%d passed' % (checks - bad, checks))
sys.exit(1 if bad else 0)
