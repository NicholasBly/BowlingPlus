#!/usr/bin/env python3
"""The game's own recorded sounds, measured (not copied): reads the game package (.ipa, .apk, .apks or .xapk), lists
every AudioClip, and for the ones whose names look like pins, balls and hits decodes them (UnityPy, with the FMOD it
brings) to a temporary WAV and measures it with tools/dev/sound_report.py. Only the numbers are printed (between the
GAME AUDIO lines in the log); the temporary files are deleted. Used to tune BowlingPlus's pin sounds (PinAudio.h,
on the branch research-pin-sounds: docs/PIN_SOUNDS.md) against the real pins the game's sound designers recorded.

  python3 tools/dev/audio_report.py game.apks [keyword ...]"""
import io, os, re, shutil, sys, tempfile, zipfile

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import sound_report  # noqa: E402

KEYS = ['keg', 'pin', 'hit', 'strike', 'ball', 'roll', 'crash', 'bowl', 'impact', 'knock', 'spare', 'gutter', 'lane', 'wall']


def data_files(path, tmp):
    """Every Unity data file in the package (nested .apk files too), written flat into tmp."""
    n = 0
    def walk(z):
        nonlocal n
        for e in z.namelist():
            if e.endswith('.apk'):
                walk(zipfile.ZipFile(io.BytesIO(z.read(e))))
            elif re.search(r'(^|/)Data/(?!Managed/|il2cpp)', e) and not e.endswith('/'):
                dst = os.path.join(tmp, os.path.basename(e))
                with open(dst, 'wb') as f:
                    f.write(z.read(e))
                n += 1
    walk(zipfile.ZipFile(path))
    return n


def icall_names(path):
    """The engine's own names for the audio functions it still has (Unity strips unused ones from libunity.so /
    UnityFramework): whether BowlingPlus can read a clip's samples (AudioClip::GetData) or set a source's pitch."""
    found = set()
    def walk(z):
        for e in z.namelist():
            if e.endswith('.apk'):
                walk(zipfile.ZipFile(io.BytesIO(z.read(e))))
            elif e.endswith('libunity.so') and 'arm64' in e or e.endswith('UnityFramework.framework/UnityFramework'):
                data = z.read(e)
                for m in re.finditer(rb'UnityEngine\.Audio(?:Clip|Source|Listener|Settings)[A-Za-z_]*::[A-Za-z_]+(?:\([^)\x00]{0,200}\))?', data):
                    found.add(m.group(0).decode('latin1'))
    walk(zipfile.ZipFile(path))
    print(f'engine audio functions still there ({len(found)}):')
    for n in sorted(found):
        print('  ' + n)


def main():
    path, keys = sys.argv[1], [k.lower() for k in sys.argv[2:]] or KEYS
    icall_names(path)
    import UnityPy
    tmp = tempfile.mkdtemp(); wavs = tempfile.mkdtemp()
    try:
        print(f'{data_files(path, tmp)} data files')
        env = UnityPy.load(tmp)
        clips = []
        for obj in env.objects:
            if obj.type.name != 'AudioClip':
                continue
            try:
                c = obj.read()
                clips.append(c)
            except Exception as e:
                print(f'(an AudioClip unreadable: {e})')
        print(f'{len(clips)} AudioClips:')
        for c in sorted(clips, key=lambda c: c.m_Name.lower()):
            print(f'  {c.m_Name}: {getattr(c, "m_Length", 0):.2f} s, {getattr(c, "m_Channels", "?")} ch, {getattr(c, "m_Frequency", "?")} Hz, '
                  f'format {getattr(c, "m_CompressionFormat", "?")}, load type {getattr(c, "m_LoadType", "?")} (0 decompress on load, 1 compressed in memory, 2 streaming), '
                  f'preload {getattr(c, "m_PreloadAudioData", "?")}, in background {getattr(c, "m_LoadInBackground", "?")}')
        picked = [c for c in clips if any(k in c.m_Name.lower() for k in keys)][:60]
        print(f'\nmeasured ({len(picked)} whose names have {keys}):')
        for c in sorted(picked, key=lambda c: c.m_Name.lower()):
            try:
                samples = c.samples   # {name: wav bytes}
            except Exception as e:
                print(f'{c.m_Name}: not decoded ({e})'); continue
            for name, data in samples.items():
                p = os.path.join(wavs, re.sub(r'[^\w.-]', '_', name) + ('' if name.endswith('.wav') else '.wav'))
                with open(p, 'wb') as f:
                    f.write(data)
                try:
                    sound_report.report(p)
                except Exception as e:
                    print(f'{name}: not measured ({e})')
                os.remove(p)
    finally:
        shutil.rmtree(tmp, ignore_errors=True); shutil.rmtree(wavs, ignore_errors=True)


if __name__ == '__main__':
    main()
