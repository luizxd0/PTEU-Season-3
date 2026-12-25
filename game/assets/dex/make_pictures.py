"""Draws the Dex pictures from the files of the game client.

    python make_pictures.py <client folder> [name filter]     (needs numpy and pillow)

Monsters and NPCs: reads every model named in db/GameDB.sql, poses it in its idle animation
and writes <client>/game/images/dex/<monster or npc>_<folder>_<model>.png.
Maps: writes a small copy of every mini map as map_<name>.png, because some originals are huge.
Nothing else in the client is changed. Run it again after adding models or maps. The Dex shows
an empty plate for a missing picture.
"""
import re
import struct
import sys
from concurrent.futures import ProcessPoolExecutor
from pathlib import Path

import numpy as np
from PIL import Image

ROOT = Path(__file__).resolve().parents[3]
SIZE, SS = 192, 2  # Final size and supersampling
TURN = 28          # Degrees away from a frontal view

# Mini maps with a black background instead of a transparent one, and very dark.
DARK = {"seab"}

# Offsets follow RawSMDObject, RawSMDMaterial and RawINXFile in game/game.
OBJECT, MATERIAL, INX = 2236, 320, 95268


def find(client, name):
    """Windows ignores case, and models keep the folders of the machine that made them."""
    path = client / name.replace("\\", "/")
    return path if path.is_file() else None


def cstr(data):
    return data.split(b"\0")[0].decode("latin1")


def model_names():
    text = (ROOT / "db/GameDB.sql").read_text("utf-8-sig", errors="replace")
    found = {}
    for name in re.findall(r"char\\(?:monster|npc)\\[^'\r\n]+?\.in[ix]", text, re.I):
        found.setdefault(name.lower(), name)
    return sorted(found.values(), key=str.lower)


def portrait_name(model):
    """Keep in step with PortraitFile in game/game/Dex.cpp."""
    parts = model.lower().replace("/", "\\").rsplit(".", 1)[0].split("\\")
    return "_".join(parts[1:]) + ".png"


def matrix_i(data, at):
    return np.frombuffer(data, "<i4", 16, at).reshape(4, 4) / 256.0


class Mesh:
    pass


def read_smd(path):
    data = path.read_bytes()
    count, materials, material_at = struct.unpack_from("<3i", data, 24)
    meshes = []
    for i in range(count):
        info = 556 + i * 40
        at = struct.unpack_from("<i", data, info + 36)[0]
        m = Mesh()
        ptr = struct.unpack_from("<5I", data, at)
        links = ptr[3]
        m.nv, m.nf, m.nl = struct.unpack_from("<3i", data, at + 84)
        m.name = cstr(data[at + 172:at + 204]).lower()
        m.parent = cstr(data[at + 204:at + 236]).lower()
        m.tm = matrix_i(data, at + 240)
        m.inverse = matrix_i(data, at + 304)
        m.rotate = matrix_i(data, at + 432)
        m.offset = np.array(struct.unpack_from("<3i", data, at + 656 - 12 + 12)) / 256.0
        m.nr, m.np, m.ns = struct.unpack_from("<3i", data, at + 684)
        m.groups = [np.frombuffer(data, "<i4", 128, at + 696 + k * 512).reshape(32, 4) for k in range(3)]
        m.frames = struct.unpack_from("<i", data, at + 2232)[0]
        p = at + OBJECT
        m.v = np.frombuffer(data, "<i4", m.nv * 6, p).reshape(-1, 6)[:, :3] / 256.0
        p += m.nv * 24
        face = np.dtype([("v", "<u2", 3), ("m", "<u2"), ("uv", "<f4", 6), ("link", "<u4")])
        m.f = np.frombuffer(data, face, m.nf, p)
        p += m.nf * 36
        link = np.dtype([("u", "<f4", 3), ("v", "<f4", 3), ("k", "<i4"), ("next", "<u4")])
        m.l = np.frombuffer(data, link, m.nl, p)
        m.first = (m.f["link"].astype(np.int64) - links) // 32
        p += m.nl * 32
        rot = np.dtype([("t", "<i4"), ("q", "<f4", 4)])
        m.rot = np.frombuffer(data, rot, m.nr, p)
        p += m.nr * 20
        pos = np.dtype([("t", "<i4"), ("p", "<f4", 3)])
        m.pos = np.frombuffer(data, pos, m.np, p)
        p += m.np * 16 + m.ns * 16
        m.accumulated = np.frombuffer(data, "<f4", m.nr * 16, p).reshape(-1, 4, 4)
        p += m.nr * 64
        m.bones = None
        if ptr[4] and not m.name.startswith("bip"):
            m.bones = [cstr(data[p + k * 32:p + k * 32 + 32]).lower() for k in range(m.nv)]
        meshes.append(m)
    textures = []
    if materials > 0:
        n = struct.unpack_from("<I", data, material_at + 8)[0]
        p = material_at + 88
        for _ in range(n):
            used, count = struct.unpack_from("<2i", data, p)
            alpha, _, blend, _, sided = struct.unpack_from("<5i", data, p + 108)
            faded = struct.unpack_from("<f", data, p + 144)[0]
            name = ""
            p += MATERIAL
            if used:
                size = struct.unpack_from("<i", data, p)[0]
                extra = data[p + 4:p + 4 + size]
                name = cstr(extra) if count else ""
                if not count and size > 2:
                    name = cstr(extra)
                p += 4 + size
            textures.append((name, alpha, blend, sided, faded))
    return meshes, textures


def read_texture(path):
    data = bytearray(path.read_bytes())
    if data[:2] in (b"A8", b"G8"):
        # The client's own light scrambling of the first bytes.
        end = 14 if data[:2] == b"A8" else 18
        data[:2] = b"BM" if end == 14 else b"\0\0"
        for i in range(2, end):
            data[i] = (data[i] - i * i) & 255
    import io
    kind = "TGA" if path.suffix.lower() == ".tga" and data[:2] != b"\x89P" else None
    image = Image.open(io.BytesIO(bytes(data)), formats=[kind] if kind else None)
    has_alpha = image.mode == "RGBA"
    return np.asarray(image.convert("RGBA"), np.float32) / 255, has_alpha


def animate(meshes, frame):
    """World matrices of the bones. Same steps as EXEMesh::Animate, without blending keys."""
    by_name = {m.name: m for m in meshes}
    done = {}

    def group(m, kind):
        for start, end, first, count in m.groups[kind][:m.frames]:
            if count > 0 and start <= frame < end:
                return first, count
        return None

    def key(times, span):
        first, count = span
        at = first + int(np.searchsorted(times[first:first + count], frame, "right")) - 1
        return max(first, min(at, len(times) - 1))

    def world(m):
        if m.name in done:
            return done[m.name]
        parent = by_name.get(m.parent) if m.parent and m.parent != m.name else None
        spin = group(m, 0) if m.frames else ((0, m.nr) if m.nr else None)
        move = group(m, 1) if m.frames else ((0, m.np) if m.np else None)
        if spin or move:
            local = np.eye(4)
            if spin and m.nr:
                local[:3, :3] = m.accumulated[key(m.rot["t"], spin)][:3, :3]
            else:
                local[:3, :3] = m.rotate[:3, :3]
            local[3, :3] = m.pos["p"][key(m.pos["t"], move)] if move and m.np else m.offset
        else:
            local = m.tm @ parent.inverse if parent else m.tm
        done[m.name] = local @ world(parent) if parent else local
        return done[m.name]

    for m in meshes:
        world(m)
    return done


def idle_frames(inx, bones):
    """Start of the first idle animation in the units of the keys, then poses to fall back on."""
    count = struct.unpack_from("<I", inx, 396 + 512 * 172)[0]
    for i in range(10, min(count, 512)):
        kind, k1, s, k2, _ = struct.unpack_from("<5i", inx, 396 + i * 172)
        if kind != 0x40:
            continue
        start = (s & 0xFF) << 24 | s & 0xFF0000 | (k1 & 0xFF0000) >> 8 | k1 & 0xFF
        sub = struct.unpack_from("<i", inx, 396 + i * 172 + 168)[0]
        frame = (start + 2) * 160
        if sub > 0:
            frame += int(bones[0].groups[0][sub - 1][0]) if bones else 0
        return [frame, (start + 2) * 160, 0]
    return [0]


def sane(pose):
    """A few models have keys that throw a limb far away in one of their animations."""
    return all(np.abs(m[3, :3]).max() < 1000 for m in pose.values())


def triangles(client, model):
    path = find(client, model.rsplit(".", 1)[0] + ".inx")
    if not path:
        return None
    inx = path.read_bytes()
    if len(inx) != INX:
        return None
    names = [cstr(inx[k:k + 64]) for k in (0, 64)]
    wanted = [cstr(inx[196 + 16 * k:212 + 16 * k]).lower() for k in range(4)]
    smd = find(client, names[0].rsplit(".", 1)[0] + ".smd")
    if not smd:
        return None
    meshes, materials = read_smd(smd)
    bones = []
    if names[1]:
        smb = find(client, names[1].rsplit(".", 1)[0] + ".smb")
        if smb:
            bones = read_smd(smb)[0]
    pose = {}
    if bones:
        poses = [animate(bones, frame) for frame in idle_frames(inx, bones)]
        pose = next((p for p in poses if sane(p)), poses[0])
    still = animate(meshes, 0) if not bones else {}
    names = {m.name for m in meshes}
    keep = [w for w in wanted if w in names]
    cache, out = {}, []
    for m in meshes:
        if not m.nf or (keep and m.name not in keep):
            continue
        v = np.c_[m.v, np.ones(m.nv)]
        if m.bones and pose:
            world = np.zeros((m.nv, 3))
            order = np.array(m.bones)
            for bone in set(m.bones):
                hit = order == bone
                world[hit] = (v[hit] @ pose.get(bone, np.eye(4)))[:, :3]
        else:
            world = (v @ still.get(m.name, m.tm))[:, :3]
        for face, first in zip(m.f, m.first):
            if face["m"] >= len(materials):
                continue
            name, alpha, blend, sided, faded = materials[face["m"]]
            if name not in cache:
                file = find(client, name) or find(smd.parent, name.replace("/", "\\").rsplit("\\", 1)[-1])
                cache[name] = read_texture(file) if name and file else None
            uv = face["uv"].reshape(3, 2)
            if 0 <= first < m.nl:
                uv = np.c_[m.l[first]["u"], m.l[first]["v"]]
            out.append((world[face["v"]], uv, cache[name], alpha, blend, faded))
    return out


def draw(faces):
    side = SIZE * SS
    points = np.concatenate([f[0] for f in faces])
    a = np.radians(TURN)
    turn = np.array([[np.cos(a), np.sin(a), 0], [-np.sin(a), np.cos(a), 0], [0, 0, 1]])
    tilt = np.radians(8)
    lean = np.array([[1, 0, 0], [0, np.cos(tilt), np.sin(tilt)], [0, -np.sin(tilt), np.cos(tilt)]])
    view = turn @ lean
    q = points @ view
    # A broken bone key can throw single corners far away. Leave those faces out.
    low, high = np.percentile(q, 5, 0), np.percentile(q, 95, 0)
    reach = (high - low).max()
    near = ((q > low - reach) & (q < high + reach)).all(1)
    faces = [f for f, ok in zip(faces, near.reshape(-1, 3).all(1)) if ok]
    low, high = q[near].min(0), q[near].max(0)
    scale = side * .93 / max(high[0] - low[0], high[2] - low[2], 1e-3)
    mid = (low + high) / 2
    color = np.zeros((side, side, 3), np.float32)
    cover = np.zeros((side, side), np.float32)
    depth = np.full((side, side), 1e9, np.float32)
    light = np.array([-.45, -.75, .5]) / np.linalg.norm([-.45, -.75, .5])

    def paint(face, solid):
        world, uv, texture, alpha, blend, faded = face
        p = world @ view
        n = np.cross(p[1] - p[0], p[2] - p[0])
        length = np.linalg.norm(n)
        if length < 1e-9:
            return
        n = n / length
        if n[1] > 0:
            n = -n
        shade = .62 + .55 * max(0.0, float(n @ light))
        x = (p[:, 0] - mid[0]) * scale + side / 2
        y = side / 2 - (p[:, 2] - mid[2]) * scale
        x0, x1 = max(0, int(x.min())), min(side - 1, int(x.max()) + 1)
        y0, y1 = max(0, int(y.min())), min(side - 1, int(y.max()) + 1)
        if x0 > x1 or y0 > y1:
            return
        area = (x[1] - x[0]) * (y[2] - y[0]) - (x[2] - x[0]) * (y[1] - y[0])
        if abs(area) < 1e-9:
            return
        gx, gy = np.meshgrid(np.arange(x0, x1 + 1) + .5, np.arange(y0, y1 + 1) + .5)
        w1 = ((gx - x[0]) * (y[2] - y[0]) - (x[2] - x[0]) * (gy - y[0])) / area
        w2 = ((x[1] - x[0]) * (gy - y[0]) - (gx - x[0]) * (y[1] - y[0])) / area
        w0 = 1 - w1 - w2
        inside = (w0 >= -1e-6) & (w1 >= -1e-6) & (w2 >= -1e-6)
        z = w0 * p[0, 1] + w1 * p[1, 1] + w2 * p[2, 1]
        box = np.s_[y0:y1 + 1, x0:x1 + 1]
        inside &= z < depth[box]
        if not inside.any():
            return
        if texture is None:
            rgb = np.full(gx.shape + (3,), .5, np.float32)
            a = np.ones(gx.shape, np.float32)
        else:
            image, has_alpha = texture
            h, w = image.shape[:2]
            u = w0 * uv[0, 0] + w1 * uv[1, 0] + w2 * uv[2, 0]
            v = w0 * uv[0, 1] + w1 * uv[1, 1] + w2 * uv[2, 1]
            texel = image[np.floor(v * h).astype(int) % h, np.floor(u * w).astype(int) % w]
            rgb = texel[..., :3]
            # Some opaque textures carry a meaningless alpha channel.
            a = texel[..., 3] if has_alpha and alpha else np.ones(gx.shape, np.float32)
        if solid:
            hit = inside & (a > .5)
            color[box][hit] = np.minimum(rgb[hit] * shade, 1)
            cover[box][hit] = 1
            depth[box][hit] = z[hit]
        else:
            # Glows add light where the body is, and stay faint on their own.
            glow = rgb.max(-1) * a * (1 - min(max(faded, 0), 1)) * inside
            part = glow[..., None]
            color[box] = np.where(blend <= 1, color[box] * (1 - part) + rgb * part, np.minimum(color[box] + rgb * part, 1))
            cover[box] = np.maximum(cover[box], glow)

    # Blend modes above 1 are glows and shadows.
    solid = [f for f in faces if f[4] <= 1 and f[5] <= .2]
    for face in solid or faces:
        paint(face, True)
    if solid:
        for face in faces:
            if not (face[4] <= 1 and face[5] <= .2):
                paint(face, False)
    rgba = np.dstack([color * cover[..., None], cover])
    rgba = rgba.reshape(SIZE, SS, SIZE, SS, 4).mean((1, 3))
    a = rgba[..., 3:]
    rgb = np.divide(rgba[..., :3], a, out=np.zeros_like(rgba[..., :3]), where=a > 0)
    # Old textures are dark next to the panel.
    rgb = np.clip(rgb, 0, 1) ** .82
    return Image.fromarray((np.dstack([rgb, a]) * 255).round().astype(np.uint8), "RGBA")


def shrink(path, out):
    """A copy without its empty border, at the size the Dex needs."""
    pixels, _ = read_texture(path)
    if path.stem.lower() in DARK:
        pixels[..., 3] = pixels[..., :3].max(-1) > 0
        pixels[..., :3] **= .7
    image = Image.fromarray((pixels * 255).round().astype(np.uint8), "RGBA")
    image = image.crop(image.getchannel("A").point(lambda a: 255 if a > 8 else 0).getbbox())
    image.thumbnail((SIZE, SIZE), Image.LANCZOS)
    image.save(out, optimize=True)


def map_job(args):
    path, out = args
    try:
        shrink(path, out)
    except Exception as error:
        return path.name, str(error) or type(error).__name__
    return path.name, None


def job(args):
    client, model, out = args
    try:
        faces = triangles(client, model)
        if not faces:
            return model, "no model file"
        image = draw(faces)
        if np.asarray(image)[..., 3].mean() < 8:
            return model, "empty picture"
        image.save(out / portrait_name(model), optimize=True)
        return model, None
    except Exception as error:
        return model, f"{type(error).__name__}: {error}"


def main():
    if len(sys.argv) < 2:
        sys.exit(__doc__)
    client = Path(sys.argv[1]).resolve()
    if not (client / "char").is_dir():
        sys.exit(f"{client} is not a client folder")
    out = Path(sys.argv[3]).resolve() if len(sys.argv) > 3 else client / "game/images/dex"
    out.mkdir(parents=True, exist_ok=True)
    chosen = sys.argv[2].lower() if len(sys.argv) > 2 else ""
    models = [m for m in model_names() if chosen in m.lower()]
    small = [(p, out / f"map_{p.stem.lower()}.png") for p in sorted((client / "Field/map").glob("*.tga")) if chosen in f"map_{p.stem.lower()}"]
    if chosen in "gold":
        small.append((client / "image/Sinimage/Items/DropItem/itcoin.tga", out / "gold.png"))
    with ProcessPoolExecutor(max_workers=6) as pool:
        maps = pool.map(map_job, small)
        results = list(pool.map(job, [(client, m, out) for m in models], chunksize=4)) + list(maps)
    failed = [(m, why) for m, why in results if why]
    for name, why in failed:
        print(f"{name}: {why}")
    print(f"{len(results) - len(failed)} of {len(results)} pictures written to {out}")


if __name__ == "__main__":
    main()
