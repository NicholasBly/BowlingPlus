#!/usr/bin/env python3
"""Checks that need no compiler: the code both platforms share (src/shared) is included by both, every setting is read, saved and
reachable the same way on iOS and Android, the version is the same everywhere, the workflows parse and point at
files that exist, and every Python tool compiles.
Usage (from the repo root):  python3 tools/tests/static_checks.py"""
import glob, os, re, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from common import ROOT, IOS, ANDROID, read, region, Checks

c = Checks()
ios, android = read('src/Game.mm'), read('android/native/Game.cpp')

# ---- shared code: src/shared/*.inc, each included once by both Game files (what used to be byte-identical blocks)
ios_raw, and_raw = open(IOS).read(), open(ANDROID).read()
for p in sorted(glob.glob(os.path.join(ROOT, 'src', 'shared', '*.inc'))):
    rel = 'shared/' + os.path.basename(p)
    line = '#include "%s"' % rel
    n_i, n_a = ios_raw.count(line), and_raw.count(line)
    c.ok(n_i == 1 and n_a == 1, f'shared code {rel} included once by each platform' + ('' if n_i == n_a == 1 else f' (iOS {n_i}, Android {n_a})'))
    txt = open(p).read()
    objc = re.search(r'@"|\bNSString\b|\[\w+ \w+:|@try|@autoreleasepool', re.sub(r'//[^\n]*', '', txt))
    c.ok(not objc, f'shared code {rel} is plain C++ (no Objective-C)' + (f': {objc.group(0)!r}' if objc else ''))
ios_inc = re.findall(r'#include "(shared/[\w.]+)"', ios_raw)
c.ok(ios_inc == re.findall(r'#include "(shared/[\w.]+)"', and_raw), 'both platforms include the shared code in the same order')

# ---- settings
eng_ios, eng_and = read('src/Engine.mm'), read('android/native/Engine.cpp')
ios_load = set(re.findall(r'd\[@"(\w+)"\]', region(eng_ios, 'void BFLoadConfig(void) {', 'void BFSaveConfig(void) {')))
ios_save = set(re.findall(r'@"(\w+)":\s*@', region(eng_ios, 'void BFSaveConfig(void) {', '[[NSUserDefaults standardUserDefaults] setObject:d')))
and_save = set(re.findall(r'd\.set\("(\w+)"', region(eng_and, 'Json BFConfigJson(void) {', 'static void Clamp() {')))
and_set = set(re.findall(r'k == "(\w+)"', region(eng_and, 'bool BFConfigSet(', 'void BFLoadConfig(void) {')))
java = ''.join(read(p) for p in glob.glob(os.path.join(ROOT, 'android/java/com/bowlingplus/*.java')))
java_keys = set(re.findall(r'Config\.(?:b|d|i|set)\("(\w+)"', java)) | set(re.findall(r'toggle\(\w+, "(\w+)"', java))
for arr in re.findall(r'String\[\] keys = \{([^}]*)\}', read('android/java/com/bowlingplus/Menu.java')):   # the obstacle kinds' switches
    java_keys |= set(re.findall(r'"(\w+)"', arr))
LEGACY_IOS = {'privacy'}                     # read once to carry an old setting over, never saved
ANDROID_ONLY = {'logHosts', 'fbWebLogin'}    # Android-only features
IOS_ONLY = {'ringerOff'}                     # iPhone-only (the ringer switch)
c.ok(ios_save <= ios_load, 'iOS: every saved setting is read back' + ('' if ios_save <= ios_load else f' (not read: {sorted(ios_save - ios_load)})'))
c.ok(ios_load - LEGACY_IOS <= ios_save, 'iOS: every setting read is saved' + ('' if ios_load - LEGACY_IOS <= ios_save else f' (not saved: {sorted(ios_load - LEGACY_IOS - ios_save)})'))
c.ok(and_save <= and_set, 'Android: every saved setting is read back' + ('' if and_save <= and_set else f' (not read: {sorted(and_save - and_set)})'))
c.ok(and_set <= and_save, 'Android: every setting the menu can set is saved' + ('' if and_set <= and_save else f' (not saved: {sorted(and_set - and_save)})'))
c.ok(java_keys <= and_set, f'Android: every setting the Java side uses ({len(java_keys)}) reaches the native side' + ('' if java_keys <= and_set else f' (unknown to native: {sorted(java_keys - and_set)})'))
c.ok(ios_save - IOS_ONLY == and_save - ANDROID_ONLY, f'the same {len(ios_save - IOS_ONLY)} settings on both platforms' + ('' if ios_save - IOS_ONLY == and_save - ANDROID_ONLY else f' (iOS only: {sorted(ios_save - IOS_ONLY - and_save)}, Android only: {sorted(and_save - ANDROID_ONLY - ios_save)})'))
fields = lambda s: re.findall(r'^\s+(?:bool|float|int|uint16_t|uint32_t|int32_t)\s+([\w, ]+);', region(s, 'typedef struct {', '} BFConfig;'), re.M)
fi, fa = fields(read('src/BFShared.h')), fields(read('android/native/BFShared.h'))
fa = [f for f in fa if f not in ('logHosts', 'fbWebLogin')]   # (the Android-only settings)
c.ok(fi == fa, f'BFConfig has the same {len(fi)} fields, in the same order, on both platforms' + ('' if fi == fa else f' (iOS {fi} vs Android {fa})'))

# ---- the sound packs' names: the Java menu's fallback list (it asks the native side) = src/PinSoundCfg.h
cfg_names = re.findall(r'"([^"]+)"', re.search(r'BP_PINSOUND_NAMES\[[^]]*\] = \{([^}]*)\}', read('src/PinSoundCfg.h')).group(1))
m = re.search(r'static String\[\] soundPacks = \{([^}]*)\}', read('android/java/com/bowlingplus/Menu.java'))
java_names = re.findall(r'"([^"]+)"', m.group(1)) if m else []
c.ok(cfg_names and cfg_names == java_names, f'the {len(cfg_names)} sound pack names are the same in the Android menu' + ('' if cfg_names == java_names else f' (PinSoundCfg.h {cfg_names} vs Menu.java {java_names})'))

# ---- version
v = re.search(r'^Version:\s*(\S+)', read('control'), re.M).group(1)
found = {
    'control': v,
    'src/BFShared.h': re.search(r'#define BF_VERSION_C "([^"]+)"', read('src/BFShared.h')).group(1),
    'android/native/BFShared.h': re.search(r'#define BF_VERSION "([^"]+)"', read('android/native/BFShared.h')).group(1),
    'BF.java': re.search(r'VERSION = "([^"]+)"', read('android/java/com/bowlingplus/BF.java')).group(1),
    'CHANGELOG.md (newest)': re.search(r'^## \[([^\]]+)\]', read('CHANGELOG.md'), re.M).group(1),
}
c.ok(len(set(found.values())) == 1, 'version ' + ', '.join(f'{k} {x}' for k, x in found.items()))
c.ok(f'**{v}:**' in read('README.md'), f'README has a line for {v}')

# ---- workflows: they parse, and the scripts and files they run exist
try:
    import yaml
except ImportError:
    yaml = None
for wf in sorted(glob.glob(os.path.join(ROOT, '.github/workflows/*.yml'))):
    name = os.path.relpath(wf, ROOT)
    text = read(wf)
    if yaml:
        try:
            doc = yaml.safe_load(text)
            c.ok(isinstance(doc, dict) and 'jobs' in doc, f'{name} parses')
        except Exception as e:
            c.ok(False, f'{name} does not parse: {e}')
    refs = set(re.findall(r'(?<![\w/.-])((?:tools|android|src|layout|Port)/[\w./-]+\.(?:py|sh|json|plist|mm|cpp|html|h))(?![\w])', text))
    missing = sorted(r for r in refs if not os.path.exists(os.path.join(ROOT, r)))
    c.ok(not missing, f'{name}: the {len(refs)} repo files it names exist' + (f' (missing: {missing})' if missing else ''))
if not yaml: print('  (PyYAML not installed: workflow parsing skipped)')

# ---- builds wait for the checks: the checks workflow can be called, and every build job needs it
checks_text = read('.github/workflows/checks.yml')
c.ok(re.search(r'^\s*workflow_call:', checks_text, re.M) is not None, 'checks.yml can be called by the build workflows (workflow_call)')
for wf in ('.github/workflows/build.yml', '.github/workflows/build-android.yml'):
    text = read(wf)
    calls = re.search(r'^  (\w[\w-]*):\s*\n\s+uses:\s*\./\.github/workflows/checks\.yml', text, re.M)
    if not calls:
        c.ok(False, f'{wf} runs the checks first (a job that uses ./.github/workflows/checks.yml)'); continue
    job = calls.group(1)
    jobs = re.findall(r'^  (\w[\w-]*):\s*$', text[text.index('\njobs:'):], re.M)
    waiting = [j for j in jobs if j != job]
    body = text[text.index('\njobs:'):]
    ok = all(re.search(r'^  ' + re.escape(j) + r':\s*\n(?:    .*\n)*?    needs:\s*\[?[^\n]*\b' + re.escape(job) + r'\b', body, re.M) for j in waiting)
    c.ok(bool(waiting) and ok, f'{wf}: every build job waits for the checks ({", ".join(waiting) or "no jobs"} needs {job})')

# ---- every Python tool compiles
bad = []
for p in glob.glob(os.path.join(ROOT, 'tools/**/*.py'), recursive=True):
    if '__pycache__' in p: continue
    try: compile(read(p), p, 'exec')
    except SyntaxError: bad.append(os.path.relpath(p, ROOT))
c.ok(not bad, 'every Python tool compiles' + (f' (not: {bad})' if bad else ''))

sys.exit(c.done('static checks'))
