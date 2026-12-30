#!/usr/bin/env python3
"""The Shotgun's models, from simple shapes, their light baked into their colours as the other weapons' are:
src/models/shotgun_*.inc. Own units (held): x right, y forward to the muzzle, z up. python3 tools/shotgun_model.py
A black pump-action: a thick barrel over its magazine tube, a ribbed pump (a model of its own, drawn sliding), a
gunmetal receiver and a short black stock. The pack is the Submachine gun's in black."""
import os
import re

import numpy as np

OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'src', 'models')
BLACK, INK, STEEL, RUBBER = (46, 48, 55), (30, 31, 36), (84, 89, 98), (24, 24, 27)
SILVER, BRASS, RED = (190, 195, 204), (206, 160, 62), (190, 28, 26)
SUN = np.array([0.35, -0.35, 0.87]) / np.linalg.norm([0.35, -0.35, 0.87])
HALF = np.array([0.22, -0.75, 0.62]) / np.linalg.norm([0.22, -0.75, 0.62])     # its shine as seen from behind and above


class Mesh:
    def __init__(self):
        self.tris = []      # (3 places, 3 normals, colour, shine)

    def tri(self, p, n, c, shine):
        self.tris.append((np.array(p, float), np.array(n, float), c, shine))

    def quad(self, p, n, c, shine):
        self.tri([p[0], p[1], p[2]], [n[0], n[1], n[2]], c, shine)
        self.tri([p[0], p[2], p[3]], [n[0], n[2], n[3]], c, shine)

    def loft(self, rings, c, shine=0.5, cap=True, flat=False, cap_c=None):
        """Rings of the same number of points (each a list of places going round, seen from the muzzle), joined."""
        rings = [np.array(r, float) for r in rings]
        k = len(rings[0])
        mids = [r.mean(0) for r in rings]
        for a, b, ma, mb in zip(rings, rings[1:], mids, mids[1:]):
            for i in range(k):
                j = (i + 1) % k
                p = [a[i], a[j], b[j], b[i]]
                face = np.cross(p[1] - p[0], p[3] - p[0])
                if np.linalg.norm(face) < 1e-9:
                    face = np.cross(p[2] - p[1], p[3] - p[1])
                face /= np.linalg.norm(face) + 1e-12
                if face @ ((p[0] + p[1] + p[2] + p[3]) / 4 - (ma + mb) / 2) < 0:
                    face = -face
                if flat:
                    n = [face] * 4
                else:
                    n = [p[0] - ma, p[1] - ma, p[2] - mb, p[3] - mb]
                    lean = face[1]                      # (a cone's slope kept)
                    n = [(lambda v: v / (np.linalg.norm(v) + 1e-12))(v * np.array([1, 0, 1])) for v in n]
                    n = [np.array([v[0] * (1 - lean ** 2) ** 0.5, lean, v[2] * (1 - lean ** 2) ** 0.5]) for v in n]
                self.quad(p, n, c, shine)
        if cap:
            for r, m, way in ((rings[0], mids[0], -1), (rings[-1], mids[-1], 1)):
                for i in range(k):
                    self.tri([m, r[i], r[(i + 1) % k]], [[0, way, 0]] * 3, cap_c or c, shine * 0.5)

    def tube(self, x, z, spans, c, shine=0.6, k=14, **kw):
        """Round, along y: spans (y, radius)."""
        a = [2 * np.pi * i / k for i in range(k)]
        self.loft([[(x + r * np.sin(t), y, z + r * np.cos(t)) for t in a] for y, r in spans], c, shine, **kw)

    def block(self, y0, y1, w, z0, z1, c, shine=0.5, bevel=0.02, x=0.0):
        """A box along y with its long edges bevelled, and its ends a little."""
        def ring(y, s):
            a, l, h, b = w - s, z0 + s, z1 - s, bevel
            return [(x - a + b, y, h), (x + a - b, y, h), (x + a, y, h - b), (x + a, y, l + b), (x + a - b, y, l), (x - a + b, y, l),
                    (x - a, y, l + b), (x - a, y, h - b)]
        e = min(bevel, (y1 - y0) / 3) * 0.7
        self.loft([ring(y0, e), ring(y0 + e, 0), ring(y1 - e, 0), ring(y1, e)], c, shine, flat=True)

    def corners(self, scale=1.0, move=(0, 0, 0)):
        pos, col = [], []
        for p, n, c, shine in self.tris:
            f = np.cross(p[1] - p[0], p[2] - p[0])
            if f @ n.mean(0) < 0:
                p, n = p[[0, 2, 1]], n[[0, 2, 1]]
            for v, m in zip(p, n):
                m = m / (np.linalg.norm(m) + 1e-12)
                light = 0.50 + 0.62 * max(0.0, m @ SUN) + 0.10 * max(0.0, -m[2]) + 0.10 * max(0.0, -m[1])
                glint = shine * (max(0.0, m @ HALF) ** 9 * 95 + max(0.0, m @ SUN) ** 5 * 26)
                pos.append(v * scale + np.array(move))
                col.append([min(255, int(q * light + glint * (0.94 + 0.06 * (i == 2)))) for i, q in enumerate(c)] + [255])
        return np.array(pos), np.array(col)


def body(pack=False):
    m = Mesh()
    BZ, TZ = 0.075, -0.085                                                         # the barrel's and the tube's middles
    m.tube(0, BZ, [(0.02, 0.082), (0.55, 0.080), (1.98, 0.074), (1.99, 0.086), (2.10, 0.086)], BLACK, 0.8, 16, cap=False)
    m.tube(0, BZ, [(2.10, 0.086), (2.105, 0.060), (2.0, 0.056)], INK, 0.3, 16, cap=False)   # the muzzle, hollow
    m.tube(0, BZ, [(2.0, 0.056), (2.001, 0.0005)], (6, 6, 7), 0.0, 16, cap=False)
    m.block(0.05, 1.96, 0.017, BZ + 0.074, BZ + 0.096, INK, 0.25, 0.004)          # a rib along its top
    m.tube(0, BZ + 0.108, [(1.93, 0.004), (1.945, 0.017), (1.965, 0.017), (1.98, 0.004)], BRASS, 1.0, 8)    # the bead
    m.tube(0, TZ, [(0.02, 0.066), (1.66, 0.066)], BLACK, 0.7, 14)                 # the magazine tube
    m.tube(0, TZ, [(1.66, 0.074), (1.68, 0.080), (1.78, 0.080), (1.82, 0.058)], STEEL, 0.9, 14)
    m.block(1.50, 1.60, 0.046, TZ, BZ, STEEL, 0.6, 0.012)                         # the clamp between them
    m.tube(0, BZ, [(1.50, 0.092), (1.60, 0.092)], STEEL, 0.8, 16)
    m.tube(0, TZ, [(1.50, 0.079), (1.60, 0.079)], STEEL, 0.8, 14)
    # the receiver: gunmetal, its top rounded, the port on its right with the bolt in it
    m.block(-0.62, 0.10, 0.098, -0.165, 0.170, STEEL, 0.7, 0.034)
    m.block(0.09, 0.16, 0.090, -0.150, 0.160, BLACK, 0.6, 0.034)
    m.block(-0.37, -0.07, 0.006, 0.020, 0.105, INK, 0.2, 0.004, x=0.096)
    m.block(-0.35, -0.17, 0.006, 0.032, 0.094, SILVER, 0.9, 0.004, x=0.0995)
    for y in (-0.53, -0.02):                                                       # pins
        for s in (-1, 1):
            m.block(y - 0.014, y + 0.014, 0.004, -0.075, -0.047, INK, 0.4, 0.003, x=s * 0.098)
    # the trigger in its guard
    g = [(-0.20, -0.165), (-0.20, -0.235), (-0.25, -0.275), (-0.40, -0.275), (-0.46, -0.235), (-0.48, -0.165)]
    for (y0, z0), (y1, z1) in zip(g, g[1:]):
        d = np.array([y1 - y0, z1 - z0]); d /= np.linalg.norm(d); q = np.array([-d[1], d[0]]) * 0.012
        m.loft([[(x, y + a * q[0], z + a * q[1]) for x, a in ((-0.030, 1), (0.030, 1), (0.030, -1), (-0.030, -1))] for y, z in ((y0, z0), (y1, z1))], INK, 0.4, flat=True)
    m.loft([[(x, y + w, z) for x, w in ((-0.012, 0.014), (0.012, 0.014), (0.012, -0.014), (-0.012, -0.014))] for y, z in ((-0.30, -0.160), (-0.318, -0.205), (-0.300, -0.250))], SILVER, 0.7, flat=True)

    # the stock: a wrist, then down and out to the butt, with a rubber pad
    def oval(y, z, w, h, lean=0.0, k=14, sq=2.7):
        out = []
        for i in range(k):
            t = 2 * np.pi * i / k
            s, c = np.sin(t), np.cos(t)
            a = abs(s) ** (2 / sq) * np.sign(s) * w
            b = abs(c) ** (2 / sq) * np.sign(c) * h
            out.append((a, y + lean * b, z + b))
        return out
    rows = [oval(-1.44, -0.200, 0.078, 0.205), oval(-1.30, -0.180, 0.082, 0.190), oval(-1.05, -0.138, 0.078, 0.145), oval(-0.86, -0.098, 0.070, 0.104),
            oval(-0.72, -0.045, 0.074, 0.105), oval(-0.60, 0.000, 0.088, 0.145)]
    m.loft(rows, BLACK, 0.55)
    m.loft([oval(-1.50, -0.200, 0.070, 0.196), oval(-1.485, -0.200, 0.080, 0.210), oval(-1.44, -0.200, 0.080, 0.210)], RUBBER, 0.1)
    return m


def pump():
    m = Mesh()
    z, y = -0.075, 0.46
    spans = [(y, 0.085), (y + 0.02, 0.112)]
    for i in range(8):                                                             # its ribs
        a = y + 0.045 + i * 0.072
        spans += [(a, 0.124), (a + 0.040, 0.124), (a + 0.046, 0.106), (a + 0.066, 0.106)]
    spans += [(y + 0.64, 0.116), (y + 0.66, 0.088)]
    m.tube(0, z, spans, BLACK, 0.7, 16)
    for s in (-1, 1):                                                              # its two arms, back into the receiver
        m.block(0.06, y + 0.06, 0.008, z - 0.02, z + 0.012, STEEL, 0.6, 0.005, x=s * 0.078)
    return m


def shell():
    m = Mesh()
    m.tube(0, 0, [(-0.11, 0.050), (-0.105, 0.054), (-0.09, 0.054), (-0.088, 0.047), (-0.035, 0.047)], BRASS, 1.0, 10)
    m.tube(0, 0, [(-0.035, 0.046), (0.10, 0.046), (0.115, 0.036)], RED, 0.6, 10)
    return m


def write(name, pos, col, muzzle=None):
    n = len(pos)
    s = ['// The %s model (tools/shotgun_model.py): %d triangles,' % (name, n // 3),
         '// each corner\'s place (x right, y forward to the muzzle, z up) and colour, lit in it.', 'const int k%sCorners = %d;' % (name, n),
         'const float k%sMuzzle = %.4ff; // its front, forward' % (name, pos[:, 1].max()), 'const float k%sPos[%d] = {' % (name, n * 3)]
    flat = ['%.4ff' % v for v in pos.reshape(-1)]
    s += [', '.join(flat[i:i + 12]) + ',' for i in range(0, len(flat), 12)] + ['};', 'const unsigned char k%sCol[%d] = {' % (name, n * 4)]
    flat = [str(int(v)) for v in col.reshape(-1)]
    s += [', '.join(flat[i:i + 24]) + ',' for i in range(0, len(flat), 24)] + ['};']
    if muzzle is not None:
        s.append('const float k%sMuzzleAt[3] = {%.4ff, %.4ff, %.4ff}; // the muzzle\'s middle' % ((name,) + tuple(muzzle)))
    open(os.path.join(OUT, re.sub(r'(?<!^)(?=[A-Z])', '_', name).lower() + '.inc'), 'w').write('\n'.join(s) + '\n')
    print(name, n // 3, 'triangles', pos.min(0).round(2), pos.max(0).round(2))


def main():
    K, AT = 37.0, (0.0, 4.0, 29.5)          # the pack's gun: its size and place on the pack
    write('Shotgun', *body().corners())
    write('ShotgunPump', *pump().corners())
    write('ShotgunShell', *shell().corners())
    b = body()
    b.tube(0, 0, [(0, 0.001), (0.001, 0.001)], INK)
    pos, col = b.corners(K, AT)
    neck = Mesh()                           # where it sits on the pack's neck: a dark collar under the receiver
    k = 16
    rings = [[(r * np.sin(2 * np.pi * i / k), 2 + r * np.cos(2 * np.pi * i / k), z) for i in range(k)] for z, r in ((13.0, 7.5), (15.0, 10.2), (19.5, 10.2), (24.5, 6.0))]
    for a, c in zip(rings, rings[1:]):
        for i in range(k):
            j = (i + 1) % k
            p = [np.array(a[i]), np.array(a[j]), np.array(c[j]), np.array(c[i])]
            n = [q - np.array([0, 2, q[2]]) for q in p]
            n = [v / np.linalg.norm(v) for v in n]
            neck.quad(p, n, INK, 0.5)
    for i in range(k):
        neck.tri([(0, 2, 24.5), rings[-1][i], rings[-1][(i + 1) % k]], [(0, 0, 1)] * 3, INK, 0.3)
    q = neck.corners()
    write('ShotgunPackGun', np.vstack([pos, q[0]]), np.vstack([col, q[1]]), (0.0, 2.10 * K + AT[1], 0.075 * K + AT[2]))
    write('ShotgunPackPump', *pump().corners(K, AT))
    # the pack: the Submachine gun's, its blues black
    s = open(os.path.join(OUT, 'smg_pack.inc')).read()
    def black(m):
        v = [int(x) for x in re.findall(r'\d+', m.group(2))]
        for i in range(0, len(v), 4):
            r, g, b_ = v[i:i + 3]
            if b_ > r * 1.6 and b_ > g * 1.12:      # the blue paint (not the water, the silver, the strap)
                l = 0.30 * r + 0.59 * g + 0.11 * b_
                w = max(18, min(120, int(12 + l * 0.42)))
                v[i:i + 3] = [w, w + 1, w + 5]
        return m.group(1) + '\n' + '\n'.join(', '.join(map(str, v[i:i + 24])) + ',' for i in range(0, len(v), 24)) + '\n};'
    s = re.sub(r'(const unsigned char kSmgPackCol\[\d+\] = \{)(.*?)\};', black, s, flags=re.S)
    open(os.path.join(OUT, 'shotgun_pack.inc'), 'w').write(s.replace('SmgPack', 'ShotgunPack'))


if __name__ == '__main__':
    main()
