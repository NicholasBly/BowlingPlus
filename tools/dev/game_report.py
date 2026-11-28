#!/usr/bin/env python3
"""A report of the game's own names for BowlingPlus work, read from the decrypted game IPA (or APK): the IL2CPP classes
(fields and methods) and the scene / prefab objects (with their UI layout and line renderers) whose names match the
keywords, and the line renderers with their materials, shaders and textures. The iOS build workflow runs it on the
game it downloads when started by hand with "game report" ticked: the report is printed into the log (between the
GAME REPORT lines; `gh run view <id> --log`) and uploaded as the "game-report" artifact, so facts can be looked up
without the game on hand.

  python3 tools/dev/game_report.py Game.ipa report.txt [keyword ...]

Scene objects need UnityPy (pip install UnityPy); without it only the classes are listed."""
import os, re, sys, tempfile, time, zipfile

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import il2cpp_meta  # noqa: E402

DEFAULT_KEYS = ['traject', 'trail', 'aimline', 'guide', 'arrow', 'replay', 'score', 'selectshot', 'select shot',
                'safearea', 'notch', 'topbar', 'toppanel', 'header']


def classes(z, out, keys):
    name = next((n for n in z.namelist() if n.endswith('global-metadata.dat')), None)
    if not name:
        out.write('no global-metadata.dat\n'); return
    d, ver, S, meth, field, typ = il2cpp_meta.load(z.read(name))
    sizes = il2cpp_meta.find_sizes(d, S, meth, field, typ)
    out.write(f'== IL2CPP classes (metadata v{ver}) whose name, a field or a method matches {keys}\n\n')
    for t in il2cpp_meta.types(d, S, meth, field, typ, sizes):
        hay = (t['ns'] + '.' + t['name']).lower()
        hit_name = any(k.replace(' ', '') in hay for k in keys)
        hit_f = [f for f in t['fields'] if any(k.replace(' ', '') in f.lower() for k in keys)]
        hit_m = [m for m in t['methods'] if any(k.replace(' ', '') in m.lower() for k in keys)]
        if not (hit_name or hit_f or hit_m):
            continue
        full = (t['ns'] + '.' if t['ns'] else '') + t['name']
        if full.startswith(('System.', 'Mono.', 'Unity.', 'TMPro.', 'Facebook', 'Firebase', 'Google', 'AppsFlyer')):
            continue
        out.write(f'{full}\n')
        if hit_name:
            out.write('  fields: ' + ', '.join(t['fields']) + '\n')
            out.write('  methods: ' + ', '.join(t['methods']) + '\n')
        else:
            if hit_f: out.write('  matching fields: ' + ', '.join(hit_f) + '\n')
            if hit_m: out.write('  matching methods: ' + ', '.join(hit_m) + '\n')
    out.write('\n')


def scenes(z, out, keys, budget=900):
    try:
        import UnityPy
    except ImportError:
        out.write('== scene objects: UnityPy is not installed (pip install UnityPy)\n'); return
    tmp = tempfile.mkdtemp()
    want = [n for n in z.namelist() if re.search(r'/Data/(level\d+|sharedassets\d+\.assets|globalgamemanagers)(\.resS)?$', n)
            or re.search(r'/Data/Raw/AssetBundles/prefabs$', n)]
    if not want:
        want = [n for n in z.namelist() if re.search(r'assets/bin/Data/(level\d+|sharedassets\d+\.assets)$', n)]   # APK
    for n in want:
        z.extract(n, tmp)
    files = [os.path.join(tmp, n) for n in want]
    out.write(f'== scene and prefab objects whose path matches {keys} (files: {", ".join(os.path.basename(f) for f in files)})\n\n')
    t0 = time.time()

    def path_of(tr):
        names = []
        for _ in range(40):
            try:
                go = tr.m_GameObject.read()
                names.append(go.m_Name)
                if not tr.m_Father or tr.m_Father.path_id == 0: break
                tr = tr.m_Father.read()
            except Exception:
                break
        return '/'.join(reversed(names))

    for f in files:
        if time.time() - t0 > budget:
            out.write('(time budget used up)\n'); break
        try:
            env = UnityPy.load(f)
        except Exception as e:
            out.write(f'{os.path.basename(f)}: {e}\n'); continue
        lines_seen = 0
        for obj in env.objects:
            tn = obj.type.name
            if tn not in ('RectTransform', 'Transform', 'LineRenderer', 'TrailRenderer'):
                continue
            try:
                if tn in ('RectTransform', 'Transform'):
                    tr = obj.read()
                    p = path_of(tr)
                    if not any(k.replace(' ', '') in p.lower().replace(' ', '') for k in keys):
                        continue
                    comps = []
                    try:
                        go = tr.m_GameObject.read()
                        for c in go.m_Components:
                            pc = c.component if hasattr(c, 'component') else (c[1] if isinstance(c, tuple) else c)
                            try: comps.append(pc.type.name)
                            except Exception: pass
                    except Exception:
                        pass
                    extra = ''
                    if tn == 'RectTransform':
                        g = lambda v: '(%.3g, %.3g)' % (v.x, v.y)
                        extra = (f' anchorMin={g(tr.m_AnchorMin)} anchorMax={g(tr.m_AnchorMax)} pos={g(tr.m_AnchoredPosition)}'
                                 f' size={g(tr.m_SizeDelta)} pivot={g(tr.m_Pivot)}')
                    out.write(f'{os.path.basename(f)}: {p} [{", ".join(comps)}]{extra}\n')
                else:                                      # every line / trail renderer, whatever its name
                    lines_seen += 1
                    tree = obj.read_typetree()
                    go = obj.read().m_GameObject.read()
                    tr = go.m_Transform.read() if hasattr(go, 'm_Transform') else None
                    p = path_of(tr) if tr else go.m_Name
                    par = tree.get('m_Parameters', {})
                    keep = {k: par.get(k) for k in ('widthMultiplier', 'widthCurve', 'colorGradient', 'numCornerVertices',
                                                    'numCapVertices', 'alignment', 'textureMode') if k in par}
                    mats = []
                    for m in tree.get('m_Materials', []):
                        try: mats.append(env.assets[0].files.get(m.get('m_PathID')) and '')
                        except Exception: pass
                    out.write(f'{os.path.basename(f)}: {tn} at {p}: {str(keep)[:900]} materials={tree.get("m_Materials")}\n')
            except Exception as e:
                out.write(f'{os.path.basename(f)}: {tn} (unreadable: {str(e)[:120]})\n')
        out.write(f'{os.path.basename(f)}: {lines_seen} line/trail renderers\n')
    out.write('\n')


def materials(z, out, budget=600):
    """The trajectory lines' materials: shader, textures (size, average color, alpha along the line), colors; and the
    TrajectoryHolder's _data list (Type, Width, Material) read from its raw bytes. All files are loaded together so
    references between them resolve."""
    try:
        import UnityPy, struct
    except ImportError:
        out.write('== materials: UnityPy is not installed\n'); return
    tmp = tempfile.mkdtemp()
    want = [n for n in z.namelist() if re.search(r'/Data/(level\d+|sharedassets\d+\.assets|globalgamemanagers|globalgamemanagers\.assets|resources\.assets|unity default resources|Resources/unity_builtin_extra)(\.resS)?$', n)]
    for n in want:
        z.extract(n, tmp)
    data_dir = os.path.dirname([os.path.join(tmp, n) for n in want if n.endswith('level1')][0])
    env = UnityPy.load(*[os.path.join(tmp, n) for n in want])
    out.write('== trajectory materials (files: %s)\n\n' % ', '.join(os.path.basename(n) for n in want))
    t0 = time.time()

    def tex_info(tex):
        try:
            t = tex.read()
            s = f'{t.m_Name} {t.m_Width}x{t.m_Height} fmt={t.m_TextureFormat}'
            try:
                im = t.image.convert('RGBA')
                w, h = im.size
                px = im.load()
                tot = [0, 0, 0, 0]; n = 0
                for y in range(0, h, max(1, h // 16)):
                    for x in range(0, w, max(1, w // 64)):
                        r, g, b, a = px[x, y]
                        if a > 8:
                            tot[0] += r; tot[1] += g; tot[2] += b; n += 1
                        tot[3] += a
                avg = tuple(round(c / max(n, 1)) for c in tot[:3])
                along = [px[int(x * (w - 1) / 8), h // 2] for x in range(9)]
                across = [px[w // 2, int(y * (h - 1) / 6)] for y in range(7)]
                s += f' avgRGB(opaque)={avg} along-x(mid row)={along} across-y(mid col)={across}'
            except Exception as e:
                s += f' (no pixels: {str(e)[:80]})'
            return s
        except Exception as e:
            return f'(texture unreadable: {str(e)[:80]})'

    def mat_info(pp):
        try:
            m = pp.read()
        except Exception as e:
            return f'(material unreadable: {str(e)[:100]})'
        try:
            tree = pp.read_typetree() if hasattr(pp, 'read_typetree') else None
        except Exception:
            tree = None
        sh = '?'
        try:
            shobj = m.m_Shader.read()
            sh = getattr(shobj, 'm_Name', '') or ''
            try:
                sh = shobj.m_ParsedForm.m_Name or sh
            except Exception:
                pass
        except Exception as e:
            sh = f'(shader unreadable: {str(e)[:60]})'
        lines = [f'material "{m.m_Name}" shader="{sh}" keywords={getattr(m, "m_ShaderKeywords", None) or getattr(m, "m_ValidKeywords", None)} renderQueue={getattr(m, "m_CustomRenderQueue", None)}']
        try:
            sp = m.m_SavedProperties
            for name, te in (sp.m_TexEnvs.items() if isinstance(sp.m_TexEnvs, dict) else sp.m_TexEnvs):
                ti = tex_info(te.m_Texture) if te.m_Texture and te.m_Texture.m_PathID else 'none'
                lines.append(f'    tex {getattr(name, "name", name)}: {ti} scale=({te.m_Scale.x:.3g},{te.m_Scale.y:.3g}) offset=({te.m_Offset.x:.3g},{te.m_Offset.y:.3g})')
            for name, c in (sp.m_Colors.items() if isinstance(sp.m_Colors, dict) else sp.m_Colors):
                lines.append(f'    color {getattr(name, "name", name)}: ' + str(tuple(round(getattr(c, k, -1), 3) for k in "rgba")))
            fl = sp.m_Floats.items() if isinstance(sp.m_Floats, dict) else sp.m_Floats
            lines.append('    floats ' + ', '.join(f'{getattr(k, "name", k)}={v:.3g}' for k, v in fl))
        except Exception as e:
            lines.append(f'    (properties unreadable: {str(e)[:100]})')
        return '\n'.join(lines)

    seen = set()
    for obj in env.objects:
        if time.time() - t0 > budget:
            out.write('(time budget used up)\n'); break
        tn = obj.type.name
        try:
            if tn in ('LineRenderer', 'TrailRenderer'):
                r = obj.read()
                go = r.m_GameObject.read()
                tree = obj.read_typetree()
                par = tree.get('m_Parameters', {})
                out.write(f'{tn} "{go.m_Name}" textureMode={par.get("textureMode")} alignment={par.get("alignment")} '
                          f'caps={par.get("numCapVertices")} corners={par.get("numCornerVertices")} useWorld={tree.get("m_UseWorldSpace")} '
                          f'loop={tree.get("m_Loop")} positions={len(tree.get("m_Positions", []))} enabled={tree.get("m_Enabled")}\n')
                for mp in r.m_Materials:
                    out.write('  ' + mat_info(mp).replace('\n', '\n  ') + '\n')
                    seen.add((mp.m_FileID, mp.m_PathID))
            elif tn == 'Material':
                m = obj.read()
                nm = (m.m_Name or '').lower()
                if any(k in nm for k in ('traj', 'line', 'trail', 'aim', 'guide', 'arrow', 'path', 'oil', 'lane', 'road')):
                    out.write('named ' + mat_info(obj).replace('\n', '\n  ') + '\n')
            elif tn == 'MonoBehaviour':
                try:
                    mb = obj.parse_monobehaviour_head()
                    go = mb.m_GameObject.read()
                except Exception:
                    continue
                if go.m_Name != 'TrajectoryHolder':
                    continue
                from UnityPy.classes import PPtr
                raw = bytes(obj.get_raw_data())
                out.write(f'TrajectoryHolder MonoBehaviour raw ({len(raw)} bytes): {raw[:400].hex()}\n')
                # head: GameObject PPtr (4+8), enabled (1, aligned to 4), script PPtr (4+8), name (len + chars, aligned)
                o = 12 + 4 + 12
                ln = struct.unpack_from('<i', raw, o)[0]; o += 4 + ln; o = (o + 3) & ~3
                pp = []
                for i in range(4):
                    pp.append(struct.unpack_from('<iq', raw, o)); o += 12
                out.write(f'  _ballThrow/_ballRunUp/_ballStrike/_runUpCorridor = {pp}\n')
                cnt = struct.unpack_from('<i', raw, o)[0]; o += 4
                out.write(f'  _data count = {cnt}\n')
                for i in range(max(0, min(cnt, 16))):
                    typ, wid, fid, pid = struct.unpack_from('<ifiq', raw, o); o += 20
                    out.write(f'  _data[{i}] Type={typ} Width={wid:.4g} Material=(file {fid}, path {pid})\n')
                    try:
                        ref = PPtr(m_FileID=fid, m_PathID=pid, assetsfile=obj.assets_file)
                        out.write('    ' + mat_info(ref).replace('\n', '\n    ') + '\n')
                    except Exception as e:
                        out.write(f'    (lookup failed: {str(e)[:100]})\n')
                out.write(f'  rest from offset {o}: {raw[o:o+200].hex()}\n')
        except Exception as e:
            out.write(f'{tn} (unreadable: {str(e)[:160]})\n')
    out.write('\n')


def main():
    if len(sys.argv) < 3:
        sys.exit(__doc__)
    keys = [k.lower() for k in sys.argv[3:]] or DEFAULT_KEYS
    z = zipfile.ZipFile(sys.argv[1])
    with open(sys.argv[2], 'w') as out:
        out.write(f'BowlingPlus game report: {os.path.basename(sys.argv[1])}\n\n')
        try:
            classes(z, out, keys)
        except Exception as e:
            out.write(f'classes failed: {e}\n')
        try:
            materials(z, out)
        except Exception as e:
            import traceback
            out.write(f'materials failed: {e}\n{traceback.format_exc()[-1500:]}\n')
        try:
            scenes(z, out, keys)
        except Exception as e:
            out.write(f'scenes failed: {e}\n')
    print('wrote', sys.argv[2])


if __name__ == '__main__':
    main()
