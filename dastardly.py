"""Dresses the built units as Dastardly Dan's: a crooked top hat and a curled moustache on each model, hidden until `slots.c` starts the script
`Dastardly` of a unit that his factory rolled.

    uv run --no-project --with numpy dastardly.py FOLDER [UNIT...]     FOLDER is the built mod, with objects3d/ and scripts/

It adds one piece, `ddan`, to the files that make_files.py made, and reads nothing else. The game takes how far a unit sees over hills from the
highest point of its model, hidden pieces too, so a hat would change that for every player's units. The piece is therefore kept low inside the
model, no higher than the model was, and the script `Dastardly` lifts it to its place as it shows it. Where the hat goes is found from the model: the highest
place near the unit's middle that carries it. PLACES has the units for which that isn't good enough.
"""
import math, struct, sys
from pathlib import Path

import numpy as np

PIECE = "ddan"
# By unit: `at` where the hat stands in the whole model's space, `piece` what it moves with, `r` how wide its brim is from the middle, `lip` where
# the middle of the moustache is. What is left out is found.
PLACES = {}
HIDDEN = ("flash", "flsh", "flare", "fire", "spray", "ground", "blast", "flame", "nano", "wake", "beam")  # pieces that show only for a moment, or never
BLACK, COAL, SOOT, SHINE = 95, 94, 93, 92  # greys of the game's palette
TEAM, TEAM_LIGHT = "colorsmd", "colorslt"  # the player's colour, which for Dan is his purple
SIDES = 8


# ---- models (.3do)

def read(data):
    """The pieces: name, record (its place in the file), at (in the whole model), points, faces (their corners)."""
    out = []

    def walk(at, above):
        while True:
            _, points, faces, _, x, y, z, name, _, p, f, beside, below = struct.unpack_from("<13i", data, at)
            place = np.array(above) + np.array((x, y, z)) / 65536
            corners = []
            for i in range(faces):
                _, n, _, c = struct.unpack_from("<4i", data, f + 32 * i)
                corners.append(struct.unpack_from(f"<{n}H", data, c))
            pts = np.array([struct.unpack_from("<3i", data, p + 12 * i) for i in range(points)], float).reshape(-1, 3) / 65536
            out.append(dict(name=data[name:data.index(0, name)].decode("latin-1"), record=at, at=place, points=pts, faces=corners))
            if below:
                walk(below, place)
            if not beside:
                return
            at = beside

    walk(0, (0, 0, 0))
    return out


def with_piece(data, parent, points, faces):
    """The model with PIECE under the piece whose record is at `parent`. Points are from that piece's place."""
    out = bytearray(data)

    def add(blob):
        out.extend(bytes(-len(out) % 4))
        out.extend(blob)
        return len(out) - len(blob)

    names = {t: add(t.encode() + b"\0") for t in sorted({t for _, t in faces if isinstance(t, str)})}
    rows = b"".join(struct.pack("<8i", 0 if t in names else t, len(c), 0, add(struct.pack(f"<{len(c)}H", *c)), names.get(t, 0), 0, 0, 0) for c, t in faces)
    p, f, name = add(b"".join(struct.pack("<3i", *(round(c * 65536) for c in q)) for q in points)), add(rows), add(PIECE.encode() + b"\0")
    below = struct.unpack_from("<i", out, parent + 48)[0]
    new = add(struct.pack("<13i", 1, len(points), len(faces), -1, 0, 0, 0, name, 0, p, f, below, 0))
    struct.pack_into("<i", out, parent + 48, new)
    return bytes(out)


# ---- scripts (.cob)

def with_script(d, lift):
    """The script with the new piece, which Create hides first, and `Dastardly`, which lifts it to its place and shows it."""
    version, scripts, pieces, code, statics, zero, at_index, at_names, at_pieces, at_code, _ = struct.unpack_from("<11I", d)
    text = lambda o: d[o:d.index(0, o)]
    index = list(struct.unpack_from(f"<{scripts}I", d, at_index))
    names = [text(o) for o in struct.unpack_from(f"<{scripts}I", d, at_names)]
    piece = [text(o) for o in struct.unpack_from(f"<{pieces}I", d, at_pieces)]
    words = list(struct.unpack_from(f"<{code}I", d, at_code))
    HIDE, SHOW, PLACE, PUSH, JUMP, RETURN = 0x10006000, 0x10005000, 0x1000B000, 0x10021001, 0x10064000, 0x10065000
    create = [n.lower() for n in names].index(b"create")
    new, start = len(piece), len(words)
    piece.append(PIECE.encode())
    words += [HIDE, new, JUMP, index[create]]
    index[create] = start
    names.append(b"Dastardly")
    index.append(len(words))
    words += [PUSH, round(lift * 65536), PLACE, new, 1, SHOW, new, PUSH, 0, RETURN]
    out = bytearray(44)

    def put(blob):
        out.extend(bytes(-len(out) % 4))
        out.extend(blob)
        return len(out) - len(blob)

    at_code, at_index = put(struct.pack(f"<{len(words)}I", *words)), put(struct.pack(f"<{len(index)}I", *index))
    at_names, at_pieces = put(bytes(4 * len(names))), put(bytes(4 * len(piece)))
    first = len(out)
    for table, items in ((at_names, names), (at_pieces, piece)):
        for i, n in enumerate(items):
            struct.pack_into("<I", out, table + 4 * i, len(out))
            out.extend(n + b"\0")
    struct.pack_into("<11I", out, 0, version, len(names), len(piece), len(words), statics, zero, at_index, at_names, at_pieces, at_code, first)
    return bytes(out)


# ---- where they go

CELL = 0.5


def heights(pieces):
    """From above, how high the model is at each place, and which piece is there. Only what the unit always shows counts."""
    tris = []
    for k, p in enumerate(pieces):
        low = p["name"].lower()
        if low == PIECE or low[:2] == "fr" and low[2:].isdigit() or any(h in low for h in HIDDEN) or not len(p["points"]):
            continue
        q = p["points"] + p["at"]
        for i, c in enumerate(p["faces"]):
            if len(c) < 3 or (k == 0 or p["at"][1] < 1) and np.ptp(q[list(c), 1]) < 0.01 and q[c[0], 1] < 0.6:
                continue  # the flat face on the ground that the selection box is drawn from
            tris += [(q[c[0]], q[c[j]], q[c[j + 1]], k) for j in range(1, len(c) - 1)]
    every = np.concatenate([np.array(t[:3]) for t in tris])
    lo, hi = every.min(0), every.max(0)
    nx, nz = (int(math.ceil((hi[a] - lo[a]) / CELL)) + 1 for a in (0, 2))
    top, who = np.full((nx, nz), -np.inf), np.full((nx, nz), -1)
    xs, zs = lo[0] + (np.arange(nx) + 0.5) * CELL, lo[2] + (np.arange(nz) + 0.5) * CELL
    for a, b, c, k in tris:
        area = (b[2] - c[2]) * (a[0] - c[0]) + (c[0] - b[0]) * (a[2] - c[2])
        if abs(area) < 1e-6:
            continue
        (i0, j0), (i1, j1) = (((np.minimum(np.minimum(a, b), c) - lo)[[0, 2]] / CELL).astype(int), ((np.maximum(np.maximum(a, b), c) - lo)[[0, 2]] / CELL).astype(int) + 1)
        x, z = np.meshgrid(xs[i0:i1], zs[j0:j1], indexing="ij")
        u = ((b[2] - c[2]) * (x - c[0]) + (c[0] - b[0]) * (z - c[2])) / area
        v = ((c[2] - a[2]) * (x - c[0]) + (a[0] - c[0]) * (z - c[2])) / area
        y = u * a[1] + v * b[1] + (1 - u - v) * c[1]
        here = (u >= -1e-6) & (v >= -1e-6) & (u + v <= 1 + 1e-6) & (y > top[i0:i1, j0:j1])
        top[i0:i1, j0:j1][here] = y[here]
        who[i0:i1, j0:j1][here] = k
    return top, who, xs, zs, tris


def place(name, pieces):
    """Where the hat stands, how wide it is, the piece it moves with, and where the moustache is."""
    top, who, xs, zs, tris = heights(pieces)
    solid = np.isfinite(top)
    size = math.sqrt(solid.sum()) * CELL
    own = PLACES.get(name, {})
    r = own.get("r", min(13.0, max(6.2, 0.31 * size)))
    foot = max(1.2, 0.5 * r)
    middle = (zs[0] + zs[-1]) / 2
    if "at" in own:
        at = np.array(own["at"], float)
        k = int(who[np.abs(xs - at[0]).argmin(), np.abs(zs - at[2]).argmin()])
    else:
        best = None
        n = int(math.ceil(foot / CELL))
        disc = [(i, j) for i in range(-n, n + 1) for j in range(-n, n + 1) if math.hypot(i, j) * CELL <= foot]
        for i in np.flatnonzero(np.abs(xs) <= max(0.6, 0.06 * size)):
            for j in range(len(zs)):
                if who[i, j] < 0:
                    continue
                y = np.array([top[i + a, j + b] if 0 <= i + a < len(xs) and 0 <= j + b < len(zs) else -np.inf for a, b in disc])
                high = y.max()
                bears = (y > high - 0.35 * foot).mean()  # how much of the crown's foot stands on something
                score = high + 0.5 * size * min(bears, 0.7) - 0.12 * abs(zs[j] - middle) - 0.5 * abs(xs[i])
                if best is None or score > best[0]:
                    best = (score, high, i, j)
        _, high, i, j = best
        near = [(i + a, j + b) for a, b in disc if 0 <= i + a < len(xs) and 0 <= j + b < len(zs) and top[i + a, j + b] > high - 0.35 * foot]
        kinds = [int(who[q]) for q in near]
        k = max(set(kinds), key=kinds.count)
        at = np.array((0.0 if abs(xs[i]) < 0.6 else xs[i], high - 0.15, zs[j]))
    if "piece" in own:
        k = next(i for i, p in enumerate(pieces) if p["name"].lower() == own["piece"].lower())
    if "lip" in own:
        return at, r, k, np.array(own["lip"], float)
    # the moustache: on the front of what the hat stands on, a little under the brim
    y = at[1] - 0.45 * r
    front = at[2] - 0.62 * r
    for a, b, c, w in tris:
        if w != k:
            continue
        t = np.array((a, b, c))
        for p in [t.mean(0), *t, *((t + np.roll(t, 1, 0)) / 2)]:
            if abs(p[0] - at[0]) < 0.45 * r and abs(p[1] - y) < 0.4 * r and at[2] - 1.9 * r < p[2] < front:
                front = p[2]
    front -= 0.16 * r
    under = top[np.abs(xs - at[0]) < 0.6 * r][:, np.abs(zs - front) < 0.3 * r]
    if under.size and under.max() > y - 0.3 * r:  # not in the hull that a turret stands on
        y = min(max(y, under.max() + 0.3 * r), at[1] + 0.1 * r)
    return at, r, k, np.array((at[0], y, front))


# ---- the hat and the moustache

class Shape:
    def __init__(self):
        self.points, self.faces = [], []

    def face(self, corners, inside, paint):
        """A face that is seen from the side away from `inside`."""
        p = np.array(corners, float)
        out = np.cross(p[1] - p[0], p[2] - p[0])
        if out @ (p.mean(0) - inside) < 0:
            p, out = p[::-1], -out
        n = len(self.points)
        self.points += [tuple(q) for q in p]
        self.faces.append((list(range(n, n + len(p))), paint(out / (np.linalg.norm(out) or 1)) if callable(paint) else paint))


def black(out):
    lit = out @ np.array((-0.45, 0.8, -0.4))
    return SHINE if lit > 0.85 else SOOT if lit > 0.5 else COAL if lit > 0 else BLACK


def dress(at, r, lip):
    s = Shape()
    foot, wide, high = 0.56 * r, 0.7 * r, 1.75 * r

    def ring(along, w):
        """Round the crown: it leans to one side, and from half its height to the other."""
        lean = -0.2 * along if along < 0.5 * high else -0.1 * high + 0.62 * (along - 0.5 * high)
        tip = 0.0 if along < 0.5 * high else 0.5
        o = []
        for i in range(SIDES):
            t = 2 * math.pi * (i + 0.5) / SIDES
            x, z = w * math.cos(t), w * math.sin(t)
            o.append(at + np.array((x * math.cos(tip) + lean, along - x * math.sin(tip), z + 0.08 * along)))
        return o

    def wall(a, b, paint):
        mid = (np.mean(a, 0) + np.mean(b, 0)) / 2
        for i in range(SIDES):
            j = (i + 1) % SIDES
            s.face([a[i], a[j], b[j], b[i]], mid, paint)

    edge = [q + np.array((0, 0.16 * r * ((q[0] - at[0]) / r) ** 2, 0)) for q in ring(0, r)]
    s.face(edge, at + (0, -9, 0), black)
    s.face([q - np.array((0, 0.02 * r, 0)) for q in edge], at + (0, 9, 0), BLACK)
    a, b, c, d = ring(0.02 * r, foot), ring(0.42 * r, foot * 1.03), ring(0.5 * high, foot * 1.1), ring(high, wide)
    wall(a, b, lambda out: TEAM_LIGHT if out[0] < -0.3 and out[2] < 0.4 else TEAM)
    wall(b, c, black)
    wall(c, d, black)
    s.face(d, at, SHINE)
    # the moustache: from its middle out to each side, down a little and then up in a curl
    m = 1.45 * r  # wider than the brim, so that it shows from above
    line = [(0.0, 0.0, 0.12), (0.32, -0.12, 0.17), (0.66, -0.06, 0.12), (0.95, 0.16, 0.08), (0.88, 0.42, 0.03)]
    for side in (-1, 1):
        q = [(np.array((side * x * m, (y + h) * m, -0.1 * m)) + lip, np.array((side * x * m, (y - h) * m, -0.1 * m)) + lip) for x, y, h in line]
        back = np.array((0, 0, 0.2 * m))
        for (u0, l0), (u1, l1) in zip(q, q[1:]):
            mid = (u0 + l0 + u1 + l1) / 4 + back / 2
            s.face([u0, u1, l1, l0], mid, COAL)
            s.face([u0, u1, u1 + back, u0 + back], mid, SHINE)
            s.face([l0, l1, l1 + back, l0 + back], mid, BLACK)
    return s


def main():
    folder = Path(sys.argv[1])
    for f in sorted((folder / "scripts").glob("*.cob")):
        name = f.stem.lower()
        if sys.argv[2:] and name not in sys.argv[2:]:
            continue
        model = folder / "objects3d" / f"{name}.3do"
        data, code = model.read_bytes(), f.read_bytes()
        if PIECE.encode() + b"\0" in code:
            raise SystemExit(f"{name} is dressed already")
        pieces = read(data)
        at, r, k, lip = place(name, pieces)
        s = dress(at, r, lip)
        tall = max(0.0, *(float((p["points"][:, 1] + p["at"][1]).max()) for p in pieces if len(p["points"])))
        points = np.array(s.points)
        lift = max(0.0, float(points[:, 1].max()) - tall + 0.1)
        model.write_bytes(with_piece(data, pieces[k]["record"], points - (0, lift, 0) - pieces[k]["at"], s.faces))
        f.write_bytes(with_script(code, lift))
        new = max(float((p["points"][:, 1] + p["at"][1]).max()) for p in read(model.read_bytes()) if len(p["points"]))
        assert new <= tall + 1e-3, f"{name}: the model is higher than it was, {new} for {tall}"
        print(f"{name}: on {pieces[k]['name']} at {at.round(1).tolist()}, r {r:.1f}, moustache {lip.round(1).tolist()}")


if __name__ == "__main__":
    main()
