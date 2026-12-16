#!/usr/bin/env python3
"""The game's balls, measured from its files (numbers only, nothing copied): how a ball's texture sheet wraps the
ball (the ball meshes' UVs against direction), the sheets' sizes and formats, the text tables the game builds its
ball-on-oil friction from, and the LoadDLCContentTexture components' half-sheet offsets. Research for the custom
ball import. Needs UnityPy and numpy.

  python3 tools/dev/balls/ball_assets.py Game.ipa

Run by .github/workflows/research.yml (the game comes from the GAME_IPA_URL secret)."""
import math, os, re, sys, tempfile, zipfile

import numpy as np


def extract(ipa):
    z = zipfile.ZipFile(ipa)
    tmp = tempfile.mkdtemp()
    want = [n for n in z.namelist() if re.search(r'/Data/(level1|sharedassets\d+\.assets|resources\.assets|globalgamemanagers(\.assets)?)(\.resS|\.resource)?$', n)
            or re.search(r'/Data/Raw/AssetBundles/(balls/[^/]+|data|prefabs)$', n)]
    for n in want:
        z.extract(n, tmp)
    return tmp, [os.path.join(tmp, n) for n in want if not n.endswith(('.resS', '.resource'))]


def mesh_uv_report(name, obj_text):
    V, T, F = [], [], []
    for l in obj_text.splitlines():
        if l.startswith('v '):
            V.append([float(x) for x in l.split()[1:4]])
        elif l.startswith('vt '):
            T.append([float(x) for x in l.split()[1:3]])
        elif l.startswith('f '):
            F.append([tuple(int(p) if p else 0 for p in c.split('/')[:2]) for c in l.split()[1:]])
    V, T = np.array(V), np.array(T)
    if not len(V) or not len(T):
        print(f'  {name}: {len(V)} vertices, {len(T)} uvs - skipped')
        return
    # pair each face corner's position with its uv (OBJ indices are 1-based)
    P, U = [], []
    for f in F:
        for vi, ti in f:
            if vi and ti:
                P.append(V[vi - 1]); U.append(T[ti - 1])
    P, U = np.array(P), np.array(U)
    c = (V.max(0) + V.min(0)) / 2
    r = np.linalg.norm(V - c, axis=1)
    print(f'  {name}: {len(V)} vertices, {len(T)} uvs, {len(F)} faces, centre {np.round(c, 4).tolist()}, '
          f'radius {r.min():.4f}..{r.max():.4f}, bounds {np.round(V.min(0), 4).tolist()}..{np.round(V.max(0), 4).tolist()}')
    print(f'    uv range u {U[:, 0].min():.4f}..{U[:, 0].max():.4f}  v {U[:, 1].min():.4f}..{U[:, 1].max():.4f}')
    D = (P - c) / np.maximum(np.linalg.norm(P - c, axis=1, keepdims=True), 1e-9)
    best = None
    for ax in range(3):
        lat = np.degrees(np.arcsin(np.clip(D[:, ax], -1, 1)))
        for comp in range(2):
            cc = abs(np.corrcoef(lat, U[:, comp])[0, 1]) if U[:, comp].std() > 0 else 0
            if best is None or cc > best[0]:
                best = (cc, ax, comp)
    cc, ax, vcomp = best
    ucomp = 1 - vcomp
    o1, o2 = [a for a in range(3) if a != ax]
    lat = np.degrees(np.arcsin(np.clip(D[:, ax], -1, 1)))
    lon = (np.degrees(np.arctan2(D[:, o2], D[:, o1])) + 360) % 360
    print(f'    pole axis {"xyz"[ax]} (latitude vs uv.{"uv"[vcomp]}: r={cc:.3f}); longitude = atan2({"xyz"[o2]}, {"xyz"[o1]})')
    print('    mean uv per latitude (rows, deg) x longitude (columns, deg): u,v')
    lons = list(range(0, 360, 30))
    print('    lat\\lon ' + ' '.join(f'{x:>11d}' for x in lons))
    for la in range(-75, 90, 15):
        row = []
        for lo in lons:
            m = (np.abs(lat - la) < 7.5) & (np.abs(((lon - lo + 180) % 360) - 180) < 15)
            row.append(f'{U[m, 0].mean():.3f},{U[m, 1].mean():.3f}' if m.any() else '      -    ')
        print(f'    {la:>7d} ' + ' '.join(f'{x:>11s}' for x in row))
    # along the equator, u against longitude: how many turns of the sheet per turn of the ball, and where the seam is
    m = np.abs(lat) < 10
    if m.sum() > 8:
        lo, uu = lon[m], U[m, ucomp]
        order = np.argsort(lo)
        lo, uu = lo[order], uu[order]
        fit = np.polyfit(lo, uu, 1)
        print(f'    equator: uv.{"uv"[ucomp]} = {fit[0] * 360:.4f} per turn x longitude/360 + {fit[1]:.4f}  (seam where it jumps:',
              ', '.join(f'{lo[i]:.0f}deg {uu[i]:.3f}->{uu[i + 1]:.3f}' for i in range(len(uu) - 1) if abs(uu[i + 1] - uu[i]) > 0.25)[:300] + ')')


def main():
    import UnityPy
    tmp, files = extract(sys.argv[1])
    print('files:', ', '.join(os.path.relpath(f, tmp).split('/Data/')[-1] for f in files))
    env = UnityPy.load(*files)
    by_type = {}
    for obj in env.objects:
        by_type.setdefault(obj.type.name, []).append(obj)
    print('objects:', ', '.join(f'{k} {len(v)}' for k, v in sorted(by_type.items(), key=lambda kv: -len(kv[1]))[:25]))

    print('\n== text assets (ball / oil / friction tables)')
    for obj in by_type.get('TextAsset', []):
        try:
            d = obj.read()
        except Exception as e:
            continue
        name = getattr(d, 'm_Name', '') or getattr(d, 'name', '')
        raw = d.m_Script
        txt = raw if isinstance(raw, str) else bytes(raw).decode('utf-8', 'replace')
        nums = len(re.findall(r'-?\d+\.\d+', txt[:4000]))
        if re.search(r'(?i)oil|ball|fric|grit|polish|surface', name) or (nums > 60 and len(txt) < 20000):
            print(f'-- {name} ({len(txt)} chars, {nums} decimals in the first 4000)')
            for l in txt.splitlines()[:40]:
                print('   ', l[:220])

    print('\n== ball meshes')
    seen = set()
    for obj in by_type.get('Mesh', []):
        try:
            d = obj.read()
        except Exception:
            continue
        name = d.m_Name
        if not re.search(r'(?i)ball|sphere|shar', name) or name in seen:
            continue
        seen.add(name)
        try:
            mesh_uv_report(name, d.export())
        except Exception as e:
            print(f'  {name}: export failed: {e}')

    print('\n== ball texture sheets (balls/fulltextures and others named like balls)')
    shown = 0
    sizes = {}
    for obj in by_type.get('Texture2D', []):
        try:
            d = obj.read()
        except Exception:
            continue
        name = d.m_Name
        if not re.search(r'(?i)^(text?_|ball|black_pearl)', name):
            continue
        key = (d.m_Width, d.m_Height, str(d.m_TextureFormat))
        sizes[key] = sizes.get(key, 0) + 1
        if shown < 12 or re.search(r'(?i)matchuppearl|pitch', name):
            shown += 1
            line = f'  {name}: {d.m_Width}x{d.m_Height} {d.m_TextureFormat} mips={getattr(d, "m_MipCount", "?")} readable={getattr(d, "m_IsReadable", "?")}'
            try:   # where the picture is (alpha / brightness by column band), to see the two halves
                im = np.asarray(d.image.convert('RGBA'), dtype=np.float32)
                cols = im.shape[1]
                bands = [im[:, int(cols * b / 8):int(cols * (b + 1) / 8)] for b in range(8)]
                line += ' | column bands: brightness ' + ' '.join(f'{x[..., :3].mean():.0f}' for x in bands)
                line += ' | alpha ' + ' '.join(f'{x[..., 3].mean():.0f}' for x in bands)
                rows = [im[int(im.shape[0] * b / 8):int(im.shape[0] * (b + 1) / 8)] for b in range(8)]
                line += ' | row bands: brightness ' + ' '.join(f'{x[..., :3].mean():.0f}' for x in rows)
            except Exception as e:
                line += f' (no pixels: {e})'
            print(line)
    print('  sizes:', ', '.join(f'{w}x{h} {f}: {n}' for (w, h, f), n in sorted(sizes.items(), key=lambda kv: -kv[1])))

    print('\n== ball materials: the shader and its numbers (how shiny a ball is; whether the sheet\'s alpha counts)')
    shader_names = {}
    def shader_name(pptr):
        pid = pptr.get('m_PathID') if isinstance(pptr, dict) else None
        if not pid:
            return '?'
        if pid in shader_names:
            return shader_names[pid]
        nm = '?'
        for o in by_type.get('Shader', []):
            if o.path_id == pid:
                try:
                    d = o.read()
                    pf = getattr(d, 'm_ParsedForm', None)
                    nm = getattr(pf, 'm_Name', None) or getattr(d, 'm_Name', None) or '?'
                except Exception as e:
                    nm = f'? ({e})'
                break
        else:
            nm = f'(in another file, path {pid})'
        shader_names[pid] = nm
        return nm
    shown = 0
    for obj in by_type.get('Material', []):
        try:
            tt = obj.read_typetree()
        except Exception:
            continue
        name = tt.get('m_Name', '')
        if not re.search(r'(?i)ball|sphere|shar|bowl|arsenal|returner', name):
            continue
        sp = tt.get('m_SavedProperties', {})
        def pairs(key):
            v = sp.get(key, [])
            return [(p[0], p[1]) if isinstance(p, (list, tuple)) else (p.get('first'), p.get('second')) for p in v]
        floats = ', '.join(f'{k}={v:.3g}' for k, v in pairs('m_Floats') if isinstance(v, (int, float)))
        colors = ', '.join(f"{k}=({v.get('r', 0):.2f},{v.get('g', 0):.2f},{v.get('b', 0):.2f},{v.get('a', 0):.2f})" for k, v in pairs('m_Colors') if isinstance(v, dict))
        texs = ', '.join(k for k, v in pairs('m_TexEnvs') if isinstance(v, dict) and (v.get('m_Texture') or {}).get('m_PathID'))
        kw = tt.get('m_ShaderKeywords') or ' '.join(tt.get('m_ValidKeywords') or [])
        print(f'  {name}: shader {shader_name(tt.get("m_Shader"))} | floats {floats} | colours {colors} | textures {texs} | keywords {kw}')
        shown += 1
        if shown > 60:
            break
    # 2.0.3: every shader in these files (names only), and which ones are see-through (for a clear ball's shell:
    # a shader that blends, or whose name says so), with the materials that use each
    print('\n== shaders in the game files (names; see-through ones marked) and how many materials use each')
    uses = {}
    for obj in by_type.get('Material', []):
        try:
            tt = obj.read_typetree()
        except Exception:
            continue
        uses.setdefault(shader_name(tt.get('m_Shader')), []).append(tt.get('m_Name', ''))
    for o in by_type.get('Shader', []):
        try:
            d = o.read()
            pf = getattr(d, 'm_ParsedForm', None)
            nm = getattr(pf, 'm_Name', None) or getattr(d, 'm_Name', None) or '?'
        except Exception:
            continue
        clear = bool(re.search(r'(?i)transparent|alpha|blend|fade|glass|additive|particle|unlit/trans', nm))
        try:   # the shader's own blend state, when its parsed form is there
            for sub in getattr(pf, 'm_SubShaders', []) or []:
                for pas in getattr(sub, 'm_Passes', []) or []:
                    st = getattr(pas, 'm_State', None)
                    rt = getattr(st, 'rtBlend0', None) if st else None
                    if rt and getattr(getattr(rt, 'srcBlend', None), 'val', 1) not in (1, None):
                        clear = True
        except Exception:
            pass
        mats = uses.get(nm, [])
        print(f'  {"[see-through] " if clear else ""}{nm}: {len(mats)} materials' + (f' (e.g. {", ".join(m for m in mats[:4])})' if mats else ''))

    # the 3D ball's own material: every MeshFilter with the mesh bowling_ball, its GameObject's renderer's materials
    print('  renderers drawing the mesh bowling_ball (the 3D ball) and their materials:')
    meshes = {o.path_id: o for o in by_type.get('Mesh', [])}
    gos = {o.path_id: o for o in by_type.get('GameObject', [])}
    rend_by_go = {}
    for o in by_type.get('MeshRenderer', []):
        try:
            t = o.read_typetree()
            rend_by_go.setdefault(t['m_GameObject']['m_PathID'], []).append(t)
        except Exception:
            pass
    mats = {o.path_id: o for o in by_type.get('Material', [])}
    seen_r = 0
    for o in by_type.get('MeshFilter', []):
        try:
            t = o.read_typetree()
            mo = meshes.get(t['m_Mesh']['m_PathID'])
            if not mo or mo.read().m_Name != 'bowling_ball':
                continue
            gid = t['m_GameObject']['m_PathID']
            gname = gos[gid].read().m_Name if gid in gos else '?'
            for r in rend_by_go.get(gid, []):
                for mp in r.get('m_Materials', []):
                    mobj = mats.get(mp.get('m_PathID'))
                    if not mobj:
                        print(f'    {gname}: material in another file (path {mp.get("m_PathID")}, file {mp.get("m_FileID")})')
                        continue
                    mt = mobj.read_typetree()
                    sp = mt.get('m_SavedProperties', {})
                    def pairs(key):
                        v = sp.get(key, [])
                        return [(p[0], p[1]) if isinstance(p, (list, tuple)) else (p.get('first'), p.get('second')) for p in v]
                    cols = ', '.join(f"{k}=({v.get('r', 0):.2f},{v.get('g', 0):.2f},{v.get('b', 0):.2f},{v.get('a', 0):.2f})" for k, v in pairs('m_Colors') if isinstance(v, dict))
                    texs = ', '.join(k for k, v in pairs('m_TexEnvs') if isinstance(v, dict) and (v.get('m_Texture') or {}).get('m_PathID'))
                    print(f'    {gname}: material {mt.get("m_Name")} shader {shader_name(mt.get("m_Shader"))} | colours {cols} | textures {texs}')
            seen_r += 1
            if seen_r > 30:
                break
        except Exception as e:
            print(f'    (a MeshFilter: {e})')
    print('  shaders in the game named like a lit or reflective look:')
    for o in by_type.get('Shader', []):
        try:
            d = o.read()
            pf = getattr(d, 'm_ParsedForm', None)
            nm = getattr(pf, 'm_Name', None) or getattr(d, 'm_Name', '')
            props = [p.m_Name for p in getattr(getattr(pf, 'm_PropInfo', None), 'm_Props', [])] if pf else []
        except Exception:
            continue
        if re.search(r'(?i)ball|spec|reflect|gloss|shin|cube|matcap|standard|mobile', nm or ''):
            print(f'    {nm}: properties {", ".join(props)[:400]}')

    print('\n== LoadDLCContentTexture components (the half-sheet offset)')
    scripts = {}
    for obj in by_type.get('MonoScript', []):
        try:
            d = obj.read()
            scripts[obj.path_id] = d.m_ClassName
        except Exception:
            pass
    n = 0
    for obj in by_type.get('MonoBehaviour', []):
        try:
            raw = bytes(obj.get_raw_data())
        except Exception:
            continue
        # header: m_GameObject (PPtr 12), m_Enabled (4, aligned), m_Script (PPtr 12), m_Name (string)
        if len(raw) < 32:
            continue
        sid = int.from_bytes(raw[20:28], 'little', signed=True)
        if scripts.get(sid) not in ('LoadDLCContentTexture',):
            continue
        p = 28
        ln = int.from_bytes(raw[p:p + 4], 'little'); p += 4 + ln; p = (p + 3) & ~3
        print(f'  path {obj.path_id}: after the name: {raw[p:p + 72].hex(" ", 4)}')
        cnt = int.from_bytes(raw[p:p + 4], 'little')
        if 0 <= cnt < 64 and p + 4 + 12 * cnt + 16 <= len(raw):
            q = p + 4 + 12 * cnt
            ox, oy = np.frombuffer(raw[q:q + 8], dtype='<f4')
            ids = np.frombuffer(raw[q + 8:q + 16], dtype='<i4')
            print(f'    if the renderer list comes first: {cnt} renderers, offset ({ox:.4f}, {oy:.4f}), dlcIDToLoad {ids[0]}, objectID {ids[1]}')
        n += 1
        if n > 30:
            break


if __name__ == '__main__':
    main()
