#!/usr/bin/env python3
"""A made-up game to try the program with, where there is no VALORANT: a small map, people made of boxes and a Vandal made of boxes, in the same files the
extractor writes. Nothing in it comes from the game.

    make_world.py <data folder> [name of the map]
"""
import math, pathlib, struct, sys

ROOT = pathlib.Path(__file__).resolve().parent.parent


def i(*v): return struct.pack(f'<{len(v)}i', *v)
def f(*v): return struct.pack(f'<{len(v)}f', *map(float, v))
def text(s): b = s.encode(); return i(len(b)) + b


# the corners and faces of World::add(Box), seen from outside
QUADS = [0, 3, 1, 0, 2, 3, 4, 5, 7, 4, 7, 6, 0, 1, 5, 0, 5, 4, 2, 7, 3, 2, 6, 7, 0, 6, 2, 0, 4, 6, 1, 3, 7, 1, 7, 5]


def box(low, high):
    """Triangles as corners, already in the order the program wants."""
    def corner(k): return (high[0] if k & 1 else low[0], high[1] if k & 2 else low[1], high[2] if k & 4 else low[2])
    return [(corner(QUADS[n]), corner(QUADS[n + 2]), corner(QUADS[n + 1])) for n in range(0, 36, 3)]


def normal(a, b, c):
    u, v = [b[k] - a[k] for k in range(3)], [c[k] - a[k] for k in range(3)]
    n = (u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0])
    size = math.sqrt(sum(x * x for x in n)) or 1
    return tuple(-x / size for x in n)


def material(name, tint):
    return text(name) + i(0, -1, -1, -1) + f(*tint) + i(-1, -1, -1, 0) + f(1, 1, 1, 1, 1, 1, 1, 0)


MATERIAL_MORE = f(1, 10, 1, 1, 1, 1, .6, .17, 1, .1, .75, 1, 1, .1, .75, 0, 1, 1, 1, 0)
TINTS = [('floor', (.45, .45, .43)), ('wall', (.62, .55, .44)), ('crate', (.25, .45, .5)), ('step', (.7, .38, .18))]


def world_boxes():
    """Two long rooms, with a gap between them, a site with boxes at each end, stairs and a ramp of steps."""
    r = [((-4000, -3000, -50), (4000, 3000, 0), 0)]
    for a, b in (((-4050, -3000, 0), (-4000, 3000, 600)), ((4000, -3000, 0), (4050, 3000, 600)), ((-4050, -3050, 0), (4050, -3000, 600)), ((-4050, 3000, 0), (4050, 3050, 600))):
        r.append((a, b, 1))
    r += [((-200, -3000, 0), (0, -900, 420), 1), ((-200, -500, 0), (0, 700, 420), 1), ((-200, 1100, 0), (0, 3000, 420), 1)]  # the middle wall, with two gaps
    r += [((1400, -1500, 0), (1600, -1300, 110), 2), ((1900, 600, 0), (2150, 850, 200), 2), ((2700, -400, 0), (2900, 200, 130), 2), ((-2300, 200, 0), (-2100, 500, 150), 2)]
    r += [((3000, 1500 + 60 * k, 0), (3600, 3000, 20 * (k + 1)), 3) for k in range(8)]  # stairs up to 160
    return r


def make_map():
    boxes = world_boxes()
    out = b'TRMg' + f(-.45, .35, .82) + f(1, .93, .82) + f(.35, .4, .46) + bytes(48) + i(0)
    spawns = [(-3500, -600, 0, 0), (-3500, 0, 0, 0), (-3500, 600, 0, 0), (3500, -600, 0, math.pi), (3500, 600, 0, math.pi)]
    out += i(len(spawns)) + b''.join(f(*s) for s in spawns)
    out += i(0) + i(len(TINTS)) + b''.join(material(n, t) for n, t in TINTS) + MATERIAL_MORE * len(TINTS)
    meshes = []
    for kind in range(len(TINTS)):
        triangles = [t for a, b, k in boxes if k == kind for t in box(a, b)]
        v = b''.join(f(*p, *normal(*t), p[0] / 200, (p[1] + p[2]) / 200, 0, 0) for t in triangles for p in t)
        n = len(triangles) * 3
        meshes.append(text(f'mesh{kind}') + i(n, n, 1) + v + i(*range(n)) + i(0, 0, n))
    out += i(len(meshes)) + b''.join(meshes) + i(0)
    one = f(1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1)
    out += i(len(meshes)) + b''.join(i(k) + one + i(1, k) + bytes([5]) + i(-1, -1, -1) + bytes(80) for k in range(len(meshes)))
    solid = [t for a, b, k in boxes for t in box(a, b)]
    triangles = b''.join(f(*p) for t in solid for p in t)
    for only in range(4):
        out += i(len(solid) if only in (0, 3) else 0) + (triangles + bytes([5]) * len(solid) if only in (0, 3) else b'')
    return out + i(0) + i(0, 0) + i(0, 0, 0) + i(0, 0)  # fall zones; parts and their sounds; ropes, winds and sounds; portals and sounds


IDENTITY = (0, 0, 0, 1, 0, 0, 0, 1, 1, 1)


def bone(x=0, y=0, z=0): return f(0, 0, 0, 1, x, y, z, 1, 1, 1)


def model(bones, shapes):
    """bones: name, parent, place inside the parent. shapes: bone, two corners."""
    places = []
    for _, parent, at in bones:
        base = places[parent] if parent >= 0 else (0, 0, 0)
        places.append(tuple(base[k] + at[k] for k in range(3)))
    out = i(len(bones))
    for (name, parent, at), p in zip(bones, places):
        out += text(name) + i(parent) + bone(*at) + f(1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, -p[0], -p[1], -p[2], 1)
    first, second, count = b'', b'', 0
    for which, low, high in shapes:
        for t in box(low, high):
            n = normal(*t)
            for p in t:
                first += f(*p, *n, 0, 0) + bytes([which, 0, 0, 0]) + f(1, 0, 0, 0)
                second += f(1, 0, 0, *n, 1, *([0] * 8)) + b'\xff\xff\xff\xff'
                count += 1
    return out + i(count, count, 1) + first + second + i(*range(count)) + i(0, 0, count)


def event(name): return text(name) + i(0)
def events(*names): return i(len(names)) + b''.join(event(n) for n in names)


PERSON = [('Root', -1, (0, 0, 0)), ('Pelvis', 0, (0, 0, 95)), ('Spine1', 1, (0, 0, 25)), ('Head', 2, (0, 0, 35)), ('R_WeaponPoint', 2, (30, 12, 12))]
GUNS = ['Classic', 'Shorty', 'Frenzy', 'Ghost', 'Bandit', 'Sheriff', 'Stinger', 'Spectre', 'Bucky', 'Judge', 'Bulldog', 'Guardian', 'Phantom', 'Vandal', 'Warden', 'Marshal', 'Outlaw', 'Operator',
        'Ares', 'Odin']
CLIPS = ['Idle_LB', 'Idle_Crouch_LB', 'VandalIdlePose_UB', 'RunN_LB', 'RunS_LB', 'RunE_LB', 'RunW_LB'] + [f'Death_{r}_{s}{e}' for r in ('Body', 'Head', 'Leg') for s in ('Front', 'Right', 'Back', 'Left') for e in
        (('', '_Small') if r != 'Leg' else ('',))] + [f'HitReact_{r}_{s}' for r in ('Body', 'Head', 'Leg') for s in ('Front', 'Right', 'Back', 'Left')]


def make_bots():
    people = [(1, (-16, -22, 0), (16, 22, 96)), (2, (-16, -26, 96), (16, 26, 142)), (3, (-11, -10, 142), (12, 10, 167))]
    out = b'TRB8' + i(0) + i(1) + material('person', (.7, .3, .25)) + i(1) + i(0) + model(PERSON, people) + i(len(GUNS))
    for g in GUNS:
        long = 55 if GUNS.index(g) > 5 else 22
        out += text(g) + model([('Root', -1, (0, 0, 0)), ('Muzzle', 0, (long, 0, 6))], [(0, (-12, -3, -4), (long, 3, 9))]) + i(0) + i(0) + i(0, 0) + f(0, 0) + i(0)
    out += i(len(PERSON)) + b''.join(text(n) + i(p) for n, p, _ in PERSON)
    base = b''.join(bone(*at) for _, _, at in PERSON)
    out += base * 2
    hit = [(2, 0, (0, 0, 0), (0, 0, 20), 22), (1, 0, (0, 0, 0), (0, 0, 20), 20), (3, 1, (0, 0, 0), (0, 0, 0), 12), (1, 2, (0, 12, -85), (0, 12, -10), 11), (1, 2, (0, -12, -85), (0, -12, -10), 11)]
    out += i(len(hit)) + b''.join(i(b, r) + f(*p, *q, w) for b, r, p, q, w in hit)
    still = i(0) + f(1) + i(1, len(PERSON), *range(len(PERSON))) + base * 2
    quarter = math.sin(math.pi / 4)
    fallen = f(0, -quarter, 0, quarter, 0, 0, 12, 1, 1, 1) + b''.join(bone(*at) for _, _, at in PERSON[1:])
    down = i(0) + f(.6) + i(2, len(PERSON), *range(len(PERSON))) + (base + fallen) * 2
    low = b''.join(bone(*(at if n != 'Pelvis' else (0, 0, 55))) for n, _, at in PERSON)
    crouched = i(0) + f(1) + i(1, len(PERSON), *range(len(PERSON))) + low * 2
    out += i(3) + still + down + crouched
    out += i(len(CLIPS)) + b''.join(text(c) + i(1 if c.startswith('Death') else 2 if 'Crouch' in c else 0) for c in CLIPS)
    out += events('body', 'head', 'hit') + b''.join(events(g) for g in GUNS)
    return out


def numbers():
    table = {}
    for line in (ROOT / 'tests' / 'weapon_stats.txt').read_text().splitlines():
        gun, name, *v = line.split()
        table.setdefault(gun, {}).setdefault(name, []).extend(map(float, v))
    return table


def make_weapon(table):
    arms = [('Root', -1, (0, 0, 0)), ('Camera', 0, (0, 0, 0)), ('R_Hand', 0, (35, 12, -18)), ('R_WeaponPoint', 2, (0, 0, 0)), ('L_Hand', 0, (50, 4, -16))]
    gun = [('Root', -1, (0, 0, 0)), ('Muzzle', 0, (55, 0, 6)), ('Magazine_Main', 0, (12, 0, -6))]
    out = b'TRAm' + i(0) + i(1) + material('gun', (.35, .36, .4)) + i(1) + i(0) + i(0) + i(1)
    out += model(arms, [(2, (20, 8, -26), (40, 16, -14)), (4, (40, 0, -24), (56, 8, -14))]) + model(gun, [(0, (-14, -3, -4), (55, 3, 8))]) + i(0) + i(0)
    out += i(0) + i(0) + text('Magazine_Main') + i(0, 0, 0) + i(0) + i(0, 0) + i(0, 0, 0)  # the ammo
    out += i(0) + i(0, 0, 0, 0, 0, 0)  # layers and effects
    clips = b''
    names = [('parado', 1.), ('equipar', 1.), ('recarregar', 2.5), ('atirar', .1)]
    for name, lasts in names:
        for which, bones in ((0, arms), (1, gun)):
            clips += text(name) + i(which) + f(.1, .1) + i(0) + i(0) + i(0) + f(0 if name == 'parado' else -1) + i(0) + f(lasts) + i(1) + b''.join(bone(*at) for _, _, at in bones)
    out += i(len(names) * 2) + clips + i(-1, -1, -1) + i(0) + i(0) + i(0) + i(0) + i(0)
    out += i(len(table)) + b''.join(text(n) + i(len(v)) + f(*v) for n, v in table.items())
    return out


def make_played(name):
    """A whole match of 24 rounds in that map, in which player 1 dies in the same places again and again. All of it is made up."""
    agents = ['Jett', 'Sova', 'Omen', 'Sage', 'Raze', 'Jett', 'Reyna', 'Cypher', 'Clove', 'Breach']
    out = ['match 1', 'id played', f'map {name}', 'mode competitive', 'date 2027-01-02']
    out += [f'player {k + 1} {1 if k < 5 else 2} {a} {int(k == 0)} {a} {1 if a not in agents[:k] else 2}' for k, a in enumerate(agents)]
    left, right = [(-3500, y) for y in (-800, -400, 0, 400, 800)], [(3500, y) for y in (-800, -400, 0, 400, 800)]
    # me, and who is there: attacking, and then defending
    fights = {True: [((-500, -700), (1700, -600)), ((-420, -640), (1750, -560)), ((-600, 900), (2000, 700)), ((-300, -700), (2600, -300))],
              False: [((1800, -700), (-900, -690)), ((1850, -650), (-700, -720)), ((2400, 500), (-800, 900))]}
    score, samples = [0, 0], 0
    for n in range(24):
        attacks = n < 12
        mine, his = fights[attacks][n % len(fights[attacks])]
        won = n % 3 == 2
        out += [f'round {n + 1} {1 if attacks else 2} 30000', f'score {score[0]} {score[1]}']
        for who in range(10):
            a = (left if (who < 5) == attacks else right)[who % 5]
            b = mine if who == 0 else his if who == 5 else (a[0] * .9, a[1])
            yaw = math.degrees(math.atan2(his[1] - mine[1], his[0] - mine[0])) if who != 5 else math.degrees(math.atan2(mine[1] - his[1], mine[0] - his[0]))
            out += [f'weapon -5000 {who + 1} Vandal', f'life -5000 {who + 1} 100 50', f'track {who + 1}']
            dies = (who == 0 and not won) or (who == 5 and won)
            for t in range(-5000, 16301 if dies else 30001, 100):
                part = min(1, max(0, (t - 2000) / 13800))
                # the crosshair of player 1 is mostly too low, and sometimes beside
                off = (4 if n % 4 == 1 else 0, -3) if who == 0 and t < 16150 else (0, 0)
                out.append(f'{t} {a[0] + (b[0] - a[0]) * part:.1f} {a[1] + (b[1] - a[1]) * part:.1f} 98.0 {(yaw + off[0] + 180) % 360 - 180:.2f} {off[1]:.2f} 0')
                samples += 1
        out += ['shot 16100 6 Vandal - -', 'shot 16200 1 Vandal - -']
        if won:
            out += ['hit 16200 1 6 Vandal head 160 0', 'life 16200 6 0 0', 'kill 16200 1 6 Vandal 1 0']
        else:
            out += ['hit 16200 6 1 Vandal head 160 0', 'life 16200 1 0 0', 'kill 16200 6 1 Vandal 1 0']
        if attacks and n % 2:
            out += ['plantstart 20000 2', 'plant 24000 2 2600 -100 0 0 A']
        out.append(f'won {1 if won else 2} elimination')
        score[0 if won else 1] += 1
    return '\n'.join(out + [f'end {samples}', ''])


def main():
    data = pathlib.Path(sys.argv[1])
    name = sys.argv[2] if len(sys.argv) > 2 else 'Ascent'
    data.mkdir(parents=True, exist_ok=True)
    table = numbers()
    (data / f'{name}.map').write_bytes(make_map())
    (data / 'Bot.bot').write_bytes(make_bots())
    for gun in ('Vandal', 'Classic'):
        (data / f'{gun}.weapon').write_bytes(make_weapon(table[gun]))
    drills = data.parent / 'drills'
    drills.mkdir(exist_ok=True)
    spots = [(2000, 0, 0), (2500, 900, 0), (1500, -800, 1), (3300, 0, 0), (2400, -900, 0), (3300, 2700, 0)]
    (drills / 'test.drill').write_text(f'drill 1\ntitle Test\nmap {name}\nsite \nseconds 60\nfill 100 100\nstart -1200 0 1 0\n'
                                       + ''.join(f'spot {x} {y} {160 if y > 2000 else 0} 3.14159 13 {c} 0\n' for x, y, c in spots))
    defend = [(1800, -700, 0), (2300, 500, 0), (3400, -300, 0), (1200, 1400, 0)]
    (drills / 'defend.drill').write_text(f'drill 1\ntitle Hold it\nmap {name}\nsite A\nseconds 60\nfill 100 100\nstart 2600 -700 0 3.14\ndefense 2 6\n'
                                         + ''.join(f'spot {x} {y} 0 0 13 0 0\n' for x, y in ((-3000, -800), (-2600, 400), (-3400, 300), (-2000, -1500))))
    (drills / 'planted.drill').write_text(f'drill 1\ntitle Take it back\nmap {name}\nsite A\nseconds 60\nfill 100 100\nstart -1500 -700 0 0\nspike 2600 -100 0 20\n'
                                          + ''.join(f'spot {x} {y} {z} 3.14159 13 0 0\n' for x, y, z in defend))
    holds = data.parent / 'holds'
    holds.mkdir(exist_ok=True)
    (holds / f'{name}.holds').write_text(f'holds 1\nmap {name}\nhold h1\ntitle Behind the long box\nside defense\nsite A\nsource players\nstand 3050 -500 0 180 0\nwatch -100 -700 0\nwatch -100 900 0\n'
                                         'why Only the near gap can see it.\nused 31 9 4\nended 12 5 14\nmine 3 1 2\n'
                                         'hold h2\ntitle Middle of the floor\nside defense\nsite A\nsource players\nstand 1200 0 0 180 0\nwatch -100 -700 0\nused 0 0 0\nended 0 0 0\nmine 11 1 7\nend 2\n')
    routes = data.parent / 'routes'
    routes.mkdir(exist_ok=True)
    angles = [((-900, -700, 0), (1500, -560, 0), 'Crates', 100), ((-500, -760, 0), (2000, 200, 0), 'Middle', 0), ((-60, -700, 0), (900, -1900, 0), 'Behind the wall', 100)]
    (routes / 'test.route').write_text(f'route 1\ntitle Through the gap\nmap {name}\nside attack\nsource editor\ngoal Get your crosshair on each angle before it opens\n'
                                       + ''.join(f'angle a{n + 1}\nstand {s[0]} {s[1]} {s[2]}\nenemy {e[0]} {e[1]} {e[2]} 0\nchance {c}\nweapon 13\ncallout {t}\nwhy Made up\n' for n, (s, e, t, c) in enumerate(angles))
                                       + f'end {len(angles)}\n')
    matches = data.parent / 'matches'
    matches.mkdir(exist_ok=True)
    (matches / 'played.match').write_text(make_played(name))
    (data / 'WeaponStats.txt').write_text('TRN1\n' + (ROOT / 'tests' / 'weapon_stats.txt').read_text())


if __name__ == '__main__':
    main()
