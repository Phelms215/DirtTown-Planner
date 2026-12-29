"""Makes the holograms of Planner's own buildings and site things: bright frames one looks through. usage: models.py <folder>
Metres, +x left, +y up, +z forward, standing on the ground at the origin. Colours come from the sections in mod/planner.planner.toml."""
import math, os, sys, tomllib
from meshkit import Part, write_mesh

DATA = tomllib.load(open(os.path.join(os.path.dirname(__file__), '..', 'mod', 'planner.planner.toml'), 'rb'))

def bright(c):                                                       # as Bright() in src/plan/mesh.cpp
    v = [int(c[i:i + 2], 16) for i in (1, 3, 5)]; m = max(v + [1])
    return tuple(int(min(255, x / m * 230 + 25)) for x in v)
COLOR = {l['id']: bright(l['color']) for l in DATA['section']}

class Holo:
    def __init__(self, color): self.p, self.s, self.c = Part('body'), Part('body'), color
    def face(self, *pts):                                            # of the solid look, seen from both sides
        for i in range(1, len(pts) - 1): self.s.tris += [(pts[0], pts[i], pts[i + 1], self.c), (pts[0], pts[i + 1], pts[i], self.c)]
    def solid(self, x0, x1, y0, y1, z0, z1):
        for x in (x0, x1): self.face((x, y0, z0), (x, y0, z1), (x, y1, z1), (x, y1, z0))
        for z in (z0, z1): self.face((x0, y0, z), (x1, y0, z), (x1, y1, z), (x0, y1, z))
        self.face((x0, y1, z0), (x0, y1, z1), (x1, y1, z1), (x1, y1, z0))
    def bar(self, a, b, r=.02): self.p.tube(a, b, r, self.c, 6)
    def path(self, pts, r=.02, closed=False):
        for a, b in zip(pts, pts[1:] + (pts[:1] if closed else [])): self.bar(a, b, r)
    def box(self, x0, x1, y0, y1, z0, z1, r=.02):
        for y in (y0, y1): self.path([(x0, y, z0), (x1, y, z0), (x1, y, z1), (x0, y, z1)], r, True)
        for x in (x0, x1):
            for z in (z0, z1): self.bar((x, y0, z), (x, y1, z), r)
    def ring(self, at, rad, r=.02, axis=1, n=16):
        pts = []
        for i in range(n):
            t = 2 * math.pi * i / n; q = list(at); j, k = [d for d in range(3) if d != axis]; q[j] += rad * math.cos(t); q[k] += rad * math.sin(t); pts.append(tuple(q))
        self.path(pts, r, True)
    def drum(self, a, b, rad, r=.02, axis=1, bars=6):                # a tank: rings at both ends and bars between
        self.ring(a, rad, r, axis); self.ring(b, rad, r, axis); j, k = [d for d in range(3) if d != axis]
        for i in range(bars):
            t = 2 * math.pi * i / bars; p, q = list(a), list(b)
            for v in (p, q): v[j] += rad * math.cos(t); v[k] += rad * math.sin(t)
            self.bar(tuple(p), tuple(q), r)

def building(h, w, l, tall, eave, r):
    a, b = w / 2, l / 2; h.box(-a, a, 0, eave, -b, b, r); h.path([(-a, eave, -b), (0, tall, -b), (a, eave, -b)], r); h.path([(-a, eave, b), (0, tall, b), (a, eave, b)], r); h.bar((0, tall, -b), (0, tall, b), r)
    for s in (-1, 1): h.face((s * a, 0, -b), (s * a, 0, b), (s * a, eave, b), (s * a, eave, -b)); h.face((s * a, eave, -b), (s * a, eave, b), (0, tall, b), (0, tall, -b)); h.face((-a, 0, s * b), (a, 0, s * b), (a, eave, s * b), (0, tall, s * b), (-a, eave, s * b))
    return a, b
def house(h, w, l, tall):
    a, b = building(h, w, l, tall, 2.7, .035); h.path([(-.5, 0, b), (-.5, 2.1, b), (.5, 2.1, b), (.5, 0, b)], .025)
    for x in (-2.6, 2.6): h.path([(x - .6, 1, b), (x + .6, 1, b), (x + .6, 2.1, b), (x - .6, 2.1, b)], .02, True)
def shop(h, w, l, tall): a, b = building(h, w, l, tall, 4.2, .045); h.path([(-5, 0, b), (-5, 3.6, b), (-1, 3.6, b), (-1, 0, b)], .03); h.path([(1, 0, b), (1, 3.6, b), (5, 3.6, b), (5, 0, b)], .03)
def large(h, w, l, tall):
    a, b = building(h, w, l, tall, 7.5, .07)
    for i in range(1, 4): z = -b + i * l / 4; h.path([(-a, 0, z), (-a, 7.5, z), (0, tall, z), (a, 7.5, z), (a, 0, z)], .045)

def fence(h, w, l, tall):
    b = l / 2; h.face((0, .08, -b), (0, .08, b), (0, tall - .05, b), (0, tall - .05, -b))
    for z in (-b, b): h.bar((0, 0, z), (0, tall, z), .03)
    h.bar((0, tall - .05, -b), (0, tall - .05, b), .02); h.bar((0, .08, -b), (0, .08, b), .015); n = 5
    for i in range(n): z, d = -b + i * l / n, l / n; h.bar((0, .08, z), (0, tall - .05, z + d), .007); h.bar((0, tall - .05, z), (0, .08, z + d), .007)
def gate(h, w, l, tall):
    b = l / 2
    for z in (-b, b): h.bar((0, 0, z), (0, tall + .2, z), .05)
    for z0, z1 in ((-b + .1, -.05), (.05, b - .1)): h.face((0, .12, z0), (0, tall, z0), (0, tall, z1), (0, .12, z1)); h.path([(0, .12, z0), (0, tall, z0), (0, tall, z1), (0, .12, z1)], .025, True); h.bar((0, .12, z0), (0, tall, z1), .012); h.bar((0, tall * .5, z0), (0, tall * .5, z1), .015)

def light(h, w, l, tall):
    h.solid(-.09, .09, 0, tall - .6, -.09, .09); h.solid(-.14, .14, tall - .08, tall + .04, l * .5, l * .5 + .6)
    h.drum((0, 0, 0), (0, tall - .6, 0), .08, .014, bars=4); h.path([(0, tall - .6, 0), (0, tall - .15, .3), (0, tall, l * .5)], .04); h.box(-.14, .14, tall - .08, tall + .04, l * .5, l * .5 + .6, .015); h.box(-.25, .25, 0, .15, -.25, .25, .015)
def marker(h, w, l, tall): h.face((0, tall, 0), (0, tall - .25, .5), (0, tall - .5, 0)); h.bar((0, 0, 0), (0, tall, 0), .03); h.path([(0, tall, 0), (0, tall - .25, .5), (0, tall - .5, 0)], .02); h.ring((0, .03, 0), .3, .015)

MAKE = { 'building.house': house, 'building.shop': shop, 'building.large': large, 'site.fence': fence, 'site.gate': gate, 'site.streetlight': light, 'site.marker': marker }
if __name__ == '__main__':
    os.makedirs(sys.argv[1], exist_ok=True); kinds = {k['type']: k for k in DATA['kind']}; most = 0
    for t, make in MAKE.items():
        k = kinds[t]; assert k['model'] == f'models/{t}.mesh', t; h = Holo(COLOR[k['section']]); make(h, *k['size']); most = max(most, write_mesh(f'{sys.argv[1]}/{t}.mesh', [h.p]), write_mesh(f'{sys.argv[1]}/{t}.solid.mesh', [h.s]))
    named = {k['type'] for k in DATA['kind'] if 'model' in k}; assert named == set(MAKE), named ^ set(MAKE)
    print(f'{len(MAKE)} holograms, the largest {most} triangles')
