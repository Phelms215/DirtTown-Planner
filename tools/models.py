"""Makes the holograms of the built-in things: bright frames one looks through. usage: models.py <folder>
Metres, +x left, +y up, +z forward, standing on the ground at the origin. Colours come from the layers in mod/planner.planner.toml."""
import math, os, sys, tomllib
from meshkit import Part, write_mesh

DATA = tomllib.load(open(os.path.join(os.path.dirname(__file__), '..', 'mod', 'planner.planner.toml'), 'rb'))

def bright(c):                                                       # as Bright() in src/plan/mesh.cpp
    v = [int(c[i:i + 2], 16) for i in (1, 3, 5)]; m = max(v + [1])
    return tuple(int(min(255, x / m * 230 + 25)) for x in v)
COLOR = {l['id']: bright(l['color']) for l in DATA['layer']}

class Holo:
    def __init__(self, color): self.p, self.c = Part('body'), color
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

def pole(h, w, l, tall):
    for i in range(4):
        t = i * math.pi / 2 + .785; h.bar((.17 * math.cos(t), 0, .17 * math.sin(t)), (.11 * math.cos(t), tall, .11 * math.sin(t)), .016)
    for y in (.02, 3, 6, 9, tall): h.ring((0, y, 0), .17 - .06 * y / tall, .014, n=10)
    h.box(-w / 2, w / 2, tall - .52, tall - .40, .1, .2, .014)
    for x in (-1.05, 0, 1.05): h.bar((x, tall - .4, .15), (x, tall - .2, .15), .03)

def delta(h, w, l, tall):
    for i in range(6):
        t = i * math.pi / 3; h.bar((.45 * math.cos(t), 0, .45 * math.sin(t)), (.16 * math.cos(t), tall, .16 * math.sin(t)), .03)
    for y in (.05, 5, 10, 15, tall): h.ring((0, y, 0), .45 - .29 * y / tall, .025, n=12)
    for x, y in ((-w / 2, 17.4), (w / 2, 17.4), (w / 2 * .8, 19.4)): h.bar((0, y, 0), (x, y + .25, 0), .06); h.bar((x, y + .25, 0), (x, y - 1.4, 0), .035)
    h.box(-.9, .9, 0, .3, -.6, .6, .03)

def lattice(h, w, l, tall):
    r, a, b, waist = .045, l / 2, .7, 14.; at = lambda y: a + (b - a) * min(1, y / waist)
    levels = [0, 3.2, 6.2, 8.9, 11.4, waist]
    for sx in (-1, 1):
        for sz in (-1, 1): h.path([(sx * at(y), y, sz * at(y)) for y in levels] + [(sx * b, tall - 1.5, sz * b)], r)
    for y0, y1 in zip(levels, levels[1:] + [tall - 1.5]):
        p, q = at(y0), at(y1)
        h.path([(-q, y1, -q), (q, y1, -q), (q, y1, q), (-q, y1, q)], r * .7, True)
        for u, v in (((-p, y0, -p), (q, y1, -q)), ((p, y0, -p), (-q, y1, -q)), ((-p, y0, p), (q, y1, q)), ((p, y0, p), (-q, y1, q)), ((-p, y0, -p), (-q, y1, q)), ((-p, y0, p), (-q, y1, -q)), ((p, y0, -p), (q, y1, q)), ((p, y0, p), (q, y1, -q))): h.bar(u, v, r * .6)
    for s in (-1, 1):                                                # the arms, and the strings that carry the wire
        for z in (-b, b): h.bar((s * b, tall - 1.5, z), (s * w / 2, tall - 2.2, 0), r); h.bar((s * b, waist + 2, z), (s * w / 2, tall - 2.2, 0), r * .8)
        h.bar((s * 5, tall - 2.4, 0), (s * 5, 17, 0), .06)
    h.bar((0, tall - 1.5, 0), (0, 17, 0), .06)
    for sz in (-1, 1): h.bar((-b, tall - 1.5, sz * b), (0, tall, 0), r); h.bar((b, tall - 1.5, sz * b), (0, tall, 0), r)

def case(h, w, l, tall, r=.02):                                      # a steel case on a slab, with its door
    h.box(-w / 2, w / 2, 0, .12, -l / 2, l / 2, r); a, b = w / 2 - .08, l / 2 - .08
    h.box(-a, a, .12, tall, -b, b, r); h.bar((0, .16, b), (0, tall - .06, b), r * .7); h.bar((.08, tall * .55, b), (.08, tall * .7, b), r)

def generator(h, w, l, tall):
    case(h, w, l, tall); a = w / 2 - .08
    for i in range(5): y = .5 + i * .2; h.bar((-a, y, -l / 2 + .4), (-a, y, -l / 2 + 1.3), .012); h.bar((a, y, -l / 2 + .4), (a, y, -l / 2 + 1.3), .012)
    h.bar((w * .25, tall, -l * .3), (w * .25, tall + .35, -l * .3), .05)

def bushing(h, x, z, y0, y1, r=.03):
    h.bar((x, y0, z), (x, y1, z), r)
    for i in range(4): h.ring((x, y0 + (y1 - y0) * (.2 + i * .2), z), .13, .014, n=8)

def big_transformer(h, w, l, tall):
    h.box(-w / 2, w / 2, 0, .25, -l / 2, l / 2, .03); h.box(-.9, .9, .25, 2.7, -1.5, 1.5, .035)
    for s in (-1, 1):
        for i in range(7): z = -1.2 + i * .4; h.path([(s * .9, .7, z), (s * 1.4, .7, z), (s * 1.4, 2.4, z), (s * .9, 2.4, z)], .02)
    for z in (-1, 0, 1): bushing(h, -.45, z, 2.7, tall)
    for z in (-.6, 0, .6): bushing(h, .5, z, 2.7, 3.5, .02)
    h.drum((-.2, 3.2, -1.75), (.9, 3.2, -1.75), .28, .02, 0)

def breaker(h, w, l, tall):
    for x in (-w / 2 + .1, w / 2 - .1):
        for z in (-l / 2 + .1, l / 2 - .1): h.bar((x, 0, z), (x, 1.6, z), .035)
    h.box(-w / 2, w / 2, 1.5, 1.7, -l / 2, l / 2, .03); h.box(-.35, .35, .4, 1.4, l / 2 - .1, l / 2 + .3, .02)
    for x in (-.8, 0, .8): h.drum((x, 1.95, -.6), (x, 1.95, .6), .2, .018, 2); bushing(h, x, -.45, 2.1, tall); bushing(h, x, .45, 2.1, tall)

def disconnect(h, w, l, tall):
    for x in (-w / 2 + .3, w / 2 - .3): h.bar((x, 0, 0), (x, 3.2, 0), .07)
    for z in (-l / 2 + .1, l / 2 - .1): h.bar((-w / 2, 3.2, z), (w / 2, 3.2, z), .045)
    for x in (-1.4, 0, 1.4):
        for z in (-.45, .45): bushing(h, x, z, 3.2, 4.1)
        h.bar((x, 4.1, -.45), (x, tall + .3, .25), .035)
    h.bar((w / 2 - .3, 1.1, .1), (w / 2 - .3, 1.1, .6), .03)

def deadend(h, w, l, tall):
    for s in (-1, 1):
        x = s * (w / 2 - .5)
        for dx in (-.4, .4):
            for dz in (-l / 2, l / 2): h.bar((x + dx, 0, dz), (x + dx, tall, dz), .045)
        for i in range(8):
            y = i * tall / 8; k = tall / 8; f = -1 if i % 2 else 1
            for dz in (-l / 2, l / 2): h.bar((x - .4 * f, y, dz), (x + .4 * f, y + k, dz), .025)
    for y in (tall - 1.6, tall - .8):
        for z in (-l / 2, l / 2): h.bar((-w / 2, y, z), (w / 2, y, z), .045)
    for i in range(8): x = -w / 2 + .9 + i * (w - 1.8) / 8; f = i % 2; h.bar((x, tall - (1.6 if f else .8), l / 2), (x + (w - 1.8) / 8, tall - (.8 if f else 1.6), l / 2), .025)
    for x in (-2.6, 0, 2.6): h.bar((x, tall - 1.6, l / 2), (x, tall - 2.1, l / 2 + 1.3), .05)

def hydrant(h, w, l, tall):
    h.drum((0, 0, 0), (0, tall * .72, 0), .13, .016); h.ring((0, .05, 0), .2, .018); h.ring((0, tall * .72, 0), .17, .016); h.path([(-.13, tall * .72, 0), (-.08, tall * .9, 0), (0, tall, 0), (.08, tall * .9, 0), (.13, tall * .72, 0)], .016)
    h.drum((-w / 2, tall * .5, 0), (w / 2, tall * .5, 0), .06, .012, 0); h.drum((0, tall * .45, .1), (0, tall * .45, l / 2), .08, .012, 2)

def pump(h, w, l, tall):
    h.box(-w / 2, w / 2, 0, .15, -l / 2, l / 2, .02); h.drum((0, .15, 0), (0, .8, 0), .2, .018); h.drum((0, .8, 0), (0, tall, 0), .3, .018); h.bar((0, .5, 0), (0, .5, l / 2), .06); h.bar((0, .5, l / 2), (0, 0, l / 2), .06)

def water_tower(h, w, l, tall):
    a, b, y = w / 2 - .4, w / 2 - 1.2, tall - 4.6
    for i in range(6):
        t = i * math.pi / 3; h.bar((a * math.cos(t), 0, a * math.sin(t)), (b * math.cos(t), y, b * math.sin(t)), .06); u = t + math.pi / 3; h.bar((a * math.cos(t), 0, a * math.sin(t)), ((a + b) / 2 * math.cos(u), y / 2, (a + b) / 2 * math.sin(u)), .025)
    h.ring((0, y / 2, 0), (a + b) / 2, .035); h.drum((0, y, 0), (0, tall - 1.3, 0), w / 2 - .5, .04, bars=12); h.bar((0, 0, 0), (0, y, 0), .12)
    for i in range(12): t = i * math.pi / 6; h.bar(((w / 2 - .5) * math.cos(t), tall - 1.3, (w / 2 - .5) * math.sin(t)), (0, tall, 0), .03)

def regulator(h, w, l, tall):
    h.box(-w / 2, w / 2, 0, .15, -l / 2, l / 2, .02)
    for x in (-.45, .45):
        h.path([(x, 0, -l / 2 + .3), (x, .9, -l / 2 + .3), (x, .9, l / 2 - .3), (x, 0, l / 2 - .3)], .07)
        for z in (-.6, .5): h.drum((x, .9, z - .12), (x, .9, z + .12), .19, .015, 2)
        h.drum((x, 1.1, 0), (x, 1.2, 0), .28, .015); h.bar((x, .9, 0), (x, tall, 0), .03)

def gas_tank(h, w, l, tall):
    r, y = w / 2 - .1, tall - w / 2; z = l / 2 - r
    h.drum((0, y, -z), (0, y, z), r, .02, 2, 10)
    for s in (-1, 1):
        for i in range(10): t = i * math.pi / 5; h.bar((r * math.cos(t), y + r * math.sin(t), s * z), (.5 * r * math.cos(t), y + .5 * r * math.sin(t), s * (z + r * .85)), .015)
        h.ring((0, y, s * (z + r * .85)), r * .5, .015, 2); h.box(-.5, .5, 0, y - r * .75, s * z * .75 - .12, s * z * .75 + .12, .02)
    h.drum((0, y + r, 0), (0, y + r + .22, 0), .2, .015)

def manhole(h, w, l, tall):
    h.ring((0, .05, 0), .33, .02); h.ring((0, .05, 0), .42, .02); h.drum((0, .02, 0), (0, -2, 0), w / 2, .02, bars=8); h.bar((-.33, .05, 0), (.33, .05, 0), .012); h.bar((0, .05, -.33), (0, .05, .33), .012)

def septic(h, w, l, tall):
    h.box(-w / 2, w / 2, -1.8, -.3, -l / 2, l / 2, .025); h.box(-w / 2, w / 2, .02, .06, -l / 2, l / 2, .015)
    for z in (-l / 4, l / 4): h.drum((0, -.3, z), (0, tall, z), .3, .018)

def building(h, w, l, tall, eave, r):
    a, b = w / 2, l / 2; h.box(-a, a, 0, eave, -b, b, r); h.path([(-a, eave, -b), (0, tall, -b), (a, eave, -b)], r); h.path([(-a, eave, b), (0, tall, b), (a, eave, b)], r); h.bar((0, tall, -b), (0, tall, b), r)
    return a, b
def house(h, w, l, tall):
    a, b = building(h, w, l, tall, 2.7, .035); h.path([(-.5, 0, b), (-.5, 2.1, b), (.5, 2.1, b), (.5, 0, b)], .025)
    for x in (-2.6, 2.6): h.path([(x - .6, 1, b), (x + .6, 1, b), (x + .6, 2.1, b), (x - .6, 2.1, b)], .02, True)
def shop(h, w, l, tall): a, b = building(h, w, l, tall, 4.2, .045); h.path([(-5, 0, b), (-5, 3.6, b), (-1, 3.6, b), (-1, 0, b)], .03); h.path([(1, 0, b), (1, 3.6, b), (5, 3.6, b), (5, 0, b)], .03)
def large(h, w, l, tall):
    a, b = building(h, w, l, tall, 7.5, .07)
    for i in range(1, 4): z = -b + i * l / 4; h.path([(-a, 0, z), (-a, 7.5, z), (0, tall, z), (a, 7.5, z), (a, 0, z)], .045)
def control(h, w, l, tall): h.box(-w / 2, w / 2, 0, tall - .2, -l / 2, l / 2, .035); h.box(-w / 2 - .2, w / 2 + .2, tall - .2, tall, -l / 2 - .2, l / 2 + .2, .025); h.path([(-.5, 0, l / 2), (-.5, 2.1, l / 2), (.5, 2.1, l / 2), (.5, 0, l / 2)], .025)

def fence(h, w, l, tall):
    b = l / 2
    for z in (-b, b): h.bar((0, 0, z), (0, tall, z), .03)
    h.bar((0, tall - .05, -b), (0, tall - .05, b), .02); h.bar((0, .08, -b), (0, .08, b), .015); n = 5
    for i in range(n): z, d = -b + i * l / n, l / n; h.bar((0, .08, z), (0, tall - .05, z + d), .007); h.bar((0, tall - .05, z), (0, .08, z + d), .007)
def gate(h, w, l, tall):
    b = l / 2
    for z in (-b, b): h.bar((0, 0, z), (0, tall + .2, z), .05)
    for z0, z1 in ((-b + .1, -.05), (.05, b - .1)): h.path([(0, .12, z0), (0, tall, z0), (0, tall, z1), (0, .12, z1)], .025, True); h.bar((0, .12, z0), (0, tall, z1), .012); h.bar((0, tall * .5, z0), (0, tall * .5, z1), .015)

def light(h, w, l, tall):
    h.drum((0, 0, 0), (0, tall - .6, 0), .08, .014, bars=4); h.path([(0, tall - .6, 0), (0, tall - .15, .3), (0, tall, l * .5)], .04); h.box(-.14, .14, tall - .08, tall + .04, l * .5, l * .5 + .6, .015); h.box(-.25, .25, 0, .15, -.25, .25, .015)
def marker(h, w, l, tall): h.bar((0, 0, 0), (0, tall, 0), .03); h.path([(0, tall, 0), (0, tall - .25, .5), (0, tall - .5, 0)], .02); h.ring((0, .03, 0), .3, .015)

MAKE = { 'power.pole': pole, 'tower.delta': delta, 'tower.lattice': lattice, 'power.transformer.pad': case, 'power.generator': generator, 'station.transformer': big_transformer, 'station.breaker': breaker,
    'station.disconnect': disconnect, 'station.deadend': deadend, 'station.control': control, 'data.cabinet': case, 'water.hydrant': hydrant, 'water.pump': pump, 'water.tower': water_tower, 'gas.regulator': regulator,
    'gas.tank': gas_tank, 'sewer.manhole': manhole, 'sewer.septic': septic, 'building.house': house, 'building.shop': shop, 'building.large': large, 'site.fence': fence, 'site.gate': gate, 'site.streetlight': light, 'site.marker': marker }
if __name__ == '__main__':
    os.makedirs(sys.argv[1], exist_ok=True); kinds = {k['type']: k for k in DATA['kind']}; most = 0
    for t, make in MAKE.items():
        k = kinds[t]; assert k['model'] == f'models/{t}.mesh', t; h = Holo(COLOR[k['layer']]); make(h, *k['size']); most = max(most, write_mesh(f'{sys.argv[1]}/{t}.mesh', [h.p]))
    named = {k['type'] for k in DATA['kind'] if 'model' in k}; assert named == set(MAKE), named ^ set(MAKE)
    print(f'{len(MAKE)} holograms, the largest {most} triangles')
