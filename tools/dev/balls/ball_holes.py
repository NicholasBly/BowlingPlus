#!/usr/bin/env python3
"""Where the game's 3D ball has its finger holes, and where its own balls' pictures put the pin (the small dot) and
the logo against them: numbers only, nothing of the game copied. Research for lining custom balls up the way the
game's own are (2.0.1: Venom Shock's Motiv logo came out under the finger holes).

  python3 tools/dev/balls/ball_holes.py Game.ipa

Prints, in the measuring tool's OBJ frame (`BPBallDirAt` in src/BallTexture.h: x = -Unity x):
  - every object drawing the mesh `bowling_ball`: its place in the scene or prefab, its parent's and its own other
    children (mesh, material, local position / rotation / scale), so the holes' object shows if there is one;
  - the bowling_ball mesh's vertices off its sphere (holes cut into it), grouped, and any other mesh in those trees;
  - for each half of every ball sheet: the strongest small round dot (the pin, found by its ring of even colour), and
    where the picture has the most detail (the logo), as directions; then both against the holes, all sheets together.
Run by .github/workflows/research.yml ("holes": true)."""
import math, os, re, sys, tempfile, zipfile

import numpy as np

R_UV, CU, CA, CB = 0.2467, 0.752, 0.753, 0.245   # the sheet's two hemisphere discs (BPBallDirAt)


def extract(ipa):
    z = zipfile.ZipFile(ipa)
    tmp = tempfile.mkdtemp()
    want = [n for n in z.namelist() if re.search(r'/Data/(level1|sharedassets\d+\.assets|resources\.assets|globalgamemanagers(\.assets)?)(\.resS|\.resource)?$', n)
            or re.search(r'/Data/Raw/AssetBundles/(balls/[^/]+|prefabs)$', n)]
    for n in want:
        z.extract(n, tmp)
    return [os.path.join(tmp, n) for n in want if not n.endswith(('.resS', '.resource'))]


def dir_at(um, v):
    """BPBallDirAt: the direction a texel (mesh uv, u in 0.5..1) shows, or None off both discs."""
    dxa, dya, dyb = um - CU, v - CA, v - CB
    ra, rb = math.hypot(dxa, dya), math.hypot(dxa, dyb)
    if min(ra, rb) > R_UV * 1.06:
        return None
    a = ra < rb
    rho = min(ra if a else rb, R_UV) / R_UV * math.pi / 2
    lon = math.atan2(dya, -dxa) if a else math.atan2(dyb, dxa)
    return np.array([-math.cos(rho) if a else math.cos(rho), math.sin(rho) * math.cos(lon), math.sin(rho) * math.sin(lon)])


def quat_mat(q):
    x, y, z, w = q
    return np.array([[1 - 2 * (y * y + z * z), 2 * (x * y - z * w), 2 * (x * z + y * w)],
                     [2 * (x * y + z * w), 1 - 2 * (x * x + z * z), 2 * (y * z - x * w)],
                     [2 * (x * z - y * w), 2 * (y * z + x * w), 1 - 2 * (x * x + y * y)]])


def v3(d):
    return np.array([d.get('x', 0.0), d.get('y', 0.0), d.get('z', 0.0)])


def to_obj(p):   # Unity (left-handed) to the OBJ frame UnityPy exports in
    return np.array([-p[0], p[1], p[2]])


def fmt(v):
    return '(' + ', '.join(f'{x:.3f}' for x in v) + ')'


def obj_mesh(text):
    V, T, F = [], [], []
    for l in text.splitlines():
        if l.startswith('v '):
            V.append([float(x) for x in l.split()[1:4]])
        elif l.startswith('vt '):
            T.append([float(x) for x in l.split()[1:3]])
        elif l.startswith('f '):
            F.append([tuple(int(p) if p else 0 for p in c.split('/')[:2]) for c in l.split()[1:]])
    return np.array(V), np.array(T), F


def angle(a, b):
    return math.degrees(math.acos(max(-1.0, min(1.0, float(np.dot(a, b) / (np.linalg.norm(a) * np.linalg.norm(b) + 1e-12))))))


def thumb_cut(reader, V, F):
    """2.0.1's "no thumb hole" (CbThumblessMesh): the phone folds away every triangle with a corner more than 0.6 of the
    way towards the thumb (y / r in the mesh's own frame, before its transform). Checks the rule on the real mesh: the
    triangles it takes, where their corners point, and how near the corners it leaves come; and whether the mesh is
    readable on the phone (an unreadable mesh gives the phone no vertices)."""
    try:
        readable = reader.read_typetree().get('m_IsReadable')   # (the object reader's, not the Mesh's)
    except Exception as e:
        readable = f'? ({e})'
    rr = np.linalg.norm(V, axis=1) + 1e-12
    yr = V[:, 1] / rr
    tri = [[c[0] - 1 for c in f] for f in F]
    cut = [t for t in tri if any(yr[i] > 0.6 for i in t)]
    kept = [t for t in tri if not any(yr[i] > 0.6 for i in t)]
    cv = sorted({i for t in cut for i in t})
    kv = sorted({i for t in kept for i in t})
    print(f'    no thumb hole: readable {readable}; {len(cut)} of {len(tri)} triangles cut; their corners y/r '
          f'{yr[cv].min() if cv else 0:.3f}..{yr[cv].max() if cv else 0:.3f}, mean direction '
          f'{fmt(np.mean(V[cv] / rr[cv, None], axis=0)) if cv else "-"}; the corners kept y/r up to '
          f'{yr[kv].max() if kv else 0:.3f}')


def main():
    import UnityPy
    from PIL import Image, ImageFilter
    files = extract(sys.argv[1])
    env = UnityPy.load(*files)
    by_type = {}
    for obj in env.objects:
        by_type.setdefault(obj.type.name, []).append(obj)
    meshes = {o.path_id: o for o in by_type.get('Mesh', [])}
    gos = {o.path_id: o for o in by_type.get('GameObject', [])}
    trs = {o.path_id: o for o in by_type.get('Transform', [])}
    mfs, mrs = {}, {}
    for o in by_type.get('MeshFilter', []):
        try:
            t = o.read_typetree(); mfs[t['m_GameObject']['m_PathID']] = t['m_Mesh']['m_PathID']
        except Exception:
            pass
    for kind in ('MeshRenderer', 'SkinnedMeshRenderer'):
        for o in by_type.get(kind, []):
            try:
                t = o.read_typetree(); mrs[t['m_GameObject']['m_PathID']] = (kind, t)
            except Exception:
                pass
    mats = {o.path_id: o for o in by_type.get('Material', [])}
    tr_of_go = {}
    for pid, o in trs.items():
        try:
            t = o.read_typetree(); tr_of_go[t['m_GameObject']['m_PathID']] = (pid, t)
        except Exception:
            pass

    def go_name(gid):
        try:
            return gos[gid].read().m_Name
        except Exception:
            return '?'

    def mesh_name(gid):
        mp = mfs.get(gid)
        if gid in mrs and mrs[gid][0] == 'SkinnedMeshRenderer':
            mp = mrs[gid][1].get('m_Mesh', {}).get('m_PathID')
        try:
            return meshes[mp].read().m_Name if mp in meshes else None
        except Exception:
            return None

    def mat_names(gid):
        out = []
        for mp in (mrs.get(gid, (None, {}))[1].get('m_Materials', []) if gid in mrs else []):
            try:
                out.append(mats[mp['m_PathID']].read().m_Name if mp.get('m_PathID') in mats else f'(file {mp.get("m_FileID")})')
            except Exception:
                out.append('?')
        return out

    def path_of(tid):
        names, seen = [], set()
        while tid in trs and tid not in seen:
            seen.add(tid)
            t = trs[tid].read_typetree()
            names.append(go_name(t['m_GameObject']['m_PathID']))
            tid = t['m_Father']['m_PathID']
        return '/'.join(reversed(names))

    def local(t):   # a Transform's local matrix (Unity frame, 4x4)
        m = np.eye(4)
        m[:3, :3] = quat_mat([t['m_LocalRotation'][k] for k in 'xyzw']) * v3(t['m_LocalScale'])
        m[:3, 3] = v3(t['m_LocalPosition'])
        return m

    def to_root(tid):   # this transform's matrix in its root's frame
        m, seen = np.eye(4), set()
        while tid in trs and tid not in seen:
            seen.add(tid)
            t = trs[tid].read_typetree()
            m = local(t) @ m
            tid = t['m_Father']['m_PathID']
        return m

    print('== objects drawing the mesh bowling_ball, and what is next to them')
    ball_gos = [g for g in set(mfs) | set(mrs) if mesh_name(g) == 'bowling_ball']
    shown_paths, others = set(), {}
    for g in ball_gos:
        if g not in tr_of_go:
            continue
        tid, t = tr_of_go[g]
        p = path_of(tid)
        key = re.sub(r'\d+', '#', p)
        if key in shown_paths or len(shown_paths) >= 8:
            continue
        shown_paths.add(key)
        ball_m = to_root(tid)
        inv = np.linalg.inv(ball_m)
        print(f'-- {p}: local pos {fmt(v3(t["m_LocalPosition"]))} rot {fmt([t["m_LocalRotation"][k] for k in "xyzw"])} '
              f'scale {fmt(v3(t["m_LocalScale"]))} | materials {mat_names(g)}')
        father = t['m_Father']['m_PathID']
        group = []
        if father in trs:
            ft = trs[father].read_typetree()
            group += [('sibling', c['m_PathID']) for c in ft['m_Children'] if c['m_PathID'] != tid]
        group += [('child', c['m_PathID']) for c in t['m_Children']]
        for rel, cid in group[:40]:
            if cid not in trs:
                continue
            ct = trs[cid].read_typetree()
            cg = ct['m_GameObject']['m_PathID']
            mn = mesh_name(cg)
            # where it sits in the ball mesh's own frame (then the OBJ frame)
            pos = (inv @ to_root(cid))[:3, 3]
            print(f'   {rel} {go_name(cg)}: mesh {mn} materials {mat_names(cg)} local pos {fmt(v3(ct["m_LocalPosition"]))} '
                  f'rot {fmt([ct["m_LocalRotation"][k] for k in "xyzw"])} scale {fmt(v3(ct["m_LocalScale"]))} | '
                  f'in the ball mesh frame {fmt(to_obj(pos))} (OBJ)')
            for gc in ct['m_Children'][:12]:
                if gc['m_PathID'] in trs:
                    gt = trs[gc['m_PathID']].read_typetree()
                    gg = gt['m_GameObject']['m_PathID']
                    gp = (inv @ to_root(gc['m_PathID']))[:3, 3]
                    print(f'      under it {go_name(gg)}: mesh {mesh_name(gg)} materials {mat_names(gg)} at {fmt(to_obj(gp))} (ball mesh frame, OBJ)')
                    if mesh_name(gg):
                        others.setdefault(mesh_name(gg), (inv @ to_root(gc['m_PathID'])))
            if mn and mn != 'bowling_ball':
                others.setdefault(mn, inv @ to_root(cid))

    print('\n== the bowling_ball mesh: vertices off its sphere (holes cut into it)')
    for o in by_type.get('Mesh', []):
        try:
            d = o.read()
        except Exception:
            continue
        if d.m_Name != 'bowling_ball':
            continue
        V, T, F = obj_mesh(d.export())
        c = (V.max(0) + V.min(0)) / 2
        r = np.linalg.norm(V - c, axis=1)
        R = np.median(r)
        print(f'  {len(V)} vertices, centre {fmt(c)}, radius median {R:.4f}, min {r.min():.4f}, max {r.max():.4f}')
        off = np.where(np.abs(r - R) > 0.01 * R)[0]
        print(f'  {len(off)} vertices more than 1% off the sphere')
        groups = []
        for i in off:
            d0 = (V[i] - c) / max(r[i], 1e-9)
            for gidx, g in enumerate(groups):
                if angle(g[0], d0) < 25:
                    g[1].append(i); break
            else:
                groups.append([d0, [i]])
        for g in groups[:10]:
            idx = np.array(g[1])
            dm = ((V[idx] - c) / r[idx, None]).mean(0)
            print(f'   group of {len(idx)}: direction {fmt(dm / np.linalg.norm(dm))}, radius {r[idx].min():.4f}..{r[idx].max():.4f}')
        break

    hole_dirs = []
    print('\n== other meshes next to the ball (in the ball mesh frame, OBJ)')
    for name, m in list(others.items())[:12]:
        mo = next((o for o in by_type.get('Mesh', []) if o.read().m_Name == name), None)
        if not mo:
            continue
        try:
            V, T, F = obj_mesh(mo.read().export())
        except Exception as e:
            print(f'  {name}: export failed: {e}'); continue
        if not len(V):
            continue
        # OBJ (x flipped) back to Unity, through the transform, then to OBJ again
        U = np.c_[-V[:, 0], V[:, 1], V[:, 2], np.ones(len(V))] @ m.T
        P = np.c_[-U[:, 0], U[:, 1], U[:, 2]]
        cen = P.mean(0)
        rr = np.linalg.norm(P, axis=1)
        print(f'  {name}: {len(V)} vertices, centroid {fmt(cen)} (direction {fmt(cen / (np.linalg.norm(cen) + 1e-12))}), '
              f'distance from the ball centre {rr.min():.4f}..{rr.max():.4f}, bounds {fmt(P.min(0))}..{fmt(P.max(0))}')
        # several holes in one mesh: group its vertices by direction
        groups = []
        for p in P:
            dd = p / (np.linalg.norm(p) + 1e-12)
            for g in groups:
                if angle(g[0], dd) < 12:
                    g[1].append(dd); break
            else:
                groups.append([dd, [dd]])
        for g in sorted(groups, key=lambda g: -len(g[1]))[:6]:
            dm = np.mean(g[1], axis=0)
            print(f'    part of {len(g[1])} vertices toward {fmt(dm / np.linalg.norm(dm))}')
            if re.search(r'(?i)hole|finger|thumb|grip|insert', name) or len(groups) <= 4:
                hole_dirs.append(dm / np.linalg.norm(dm))
        if name in ('ball_holes', 'cut_holes'):
            thumb_cut(mo, V, F)

    # ---- the game's ball pictures: the pin (a small round dot with an even ring round it) and the logo (detail)
    print('\n== the ball sheets: each half\'s strongest small round dot (the pin?) and its most detailed area (the logo?)')
    S = 256
    grid = {}
    for py in range(S):   # each sheet pixel (at 256) of the right half -> direction
        for px in range(S // 2, S):
            d = dir_at((px + 0.5) / S, 1 - (py + 0.5) / S)
            if d is not None:
                grid[(px, py)] = d
    pins, logos, n = [], [], 0
    for obj in by_type.get('Texture2D', []):
        try:
            d = obj.read()
        except Exception:
            continue
        name = d.m_Name
        if not re.search(r'(?i)^(text?_|ball|black_pearl)', name) or d.m_Width < 256:
            continue
        try:
            im = d.image.convert('RGB').resize((S, S), Image.BILINEAR)
        except Exception:
            continue
        for half in (0, 1):   # the left half is shown shifted by -0.504 (texc 0), the right as is (texc 1)
            if half == 0:
                h = Image.new('RGB', (S, S)); h.paste(im.crop((0, 0, S // 2 + 2, S)), (S // 2 - 1, 0))
            else:
                h = im
            a = np.asarray(h, dtype=np.float32)
            blur = lambda img, r: np.asarray(img.filter(ImageFilter.BoxBlur(r)), dtype=np.float32)
            m2, m5 = blur(h, 2), blur(h, 5)
            sq = Image.fromarray(np.clip(np.sqrt(((a - m5) ** 2).sum(2)), 0, 255).astype(np.uint8))
            detail = np.asarray(sq.filter(ImageFilter.BoxBlur(10)), dtype=np.float32)
            # a dot: its middle (5x5) unlike the ring round it (11x11 minus 5x5), which is even
            ring = (m5 * 121 - m2 * 25) / 96
            ringdev = np.asarray(sq.filter(ImageFilter.BoxBlur(5)), dtype=np.float32)
            score = np.sqrt(((m2 - ring) ** 2).sum(2)) / (8 + ringdev)
            best, bestS = None, 0
            for (px, py), dd in grid.items():
                if score[py, px] > bestS:
                    best, bestS = (px, py), score[py, px]
            if best is None or bestS < 1.5:
                continue
            dbest = grid[best]
            lp = max(grid, key=lambda k: detail[k[1], k[0]])
            pins.append((name, half, dbest, float(bestS)))
            logos.append((name, half, grid[lp]))
            n += 1
            if n <= 400:
                print(f'  {name} [{"left" if half == 0 else "right"}]: dot {fmt(dbest)} score {bestS:.1f} | most detail toward {fmt(grid[lp])}')
    print(f'  {n} halves with a dot')

    def table(title, dirs, axis):
        """dirs against the axis: how far from it (rows of 20 degrees) and round it (columns of 45 degrees)."""
        axis = axis / np.linalg.norm(axis)
        ref = np.array([1.0, 0, 0]) if abs(axis[0]) < 0.9 else np.array([0, 1.0, 0])
        e1 = ref - axis * np.dot(ref, axis); e1 /= np.linalg.norm(e1)
        e2 = np.cross(axis, e1)
        cnt = np.zeros((9, 8), int)
        for dd in dirs:
            th = angle(dd, axis)
            ph = (math.degrees(math.atan2(np.dot(dd, e2), np.dot(dd, e1))) + 360) % 360
            cnt[min(8, int(th // 20)), int(ph // 45) % 8] += 1
        print(f'  {title} (axis {fmt(axis)}, round it from {fmt(e1)} towards {fmt(e2)})')
        print('    from the axis \\ round it: ' + ' '.join(f'{x:>4d}' for x in range(0, 360, 45)))
        for i in range(9):
            print(f'    {i * 20:>3d}-{i * 20 + 20:<3d} deg            ' + ' '.join(f'{x:>4d}' for x in cnt[i]))

    pin_dirs = [p[2] for p in pins if p[3] > 3]
    logo_dirs = [l[2] for l in logos]
    axes = [('the OBJ x axis (the sheet discs\' poles)', np.array([1.0, 0, 0])), ('OBJ +z (BowlingPlus\'s guess: opposite the photo\'s front)', np.array([0, 0, 1.0]))]
    if hole_dirs:
        hm = np.mean(hole_dirs, axis=0)
        axes.insert(0, ('the holes (their mean direction)', hm))
        for i, hd in enumerate(hole_dirs):
            print(f'  hole part {i}: {fmt(hd)}')
    for title, ax in axes:
        table(f'dots (score > 3, {len(pin_dirs)}) against {title}', pin_dirs, ax)
        table(f'most detail ({len(logo_dirs)}) against {title}', logo_dirs, ax)


if __name__ == '__main__':
    main()
