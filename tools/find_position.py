"""Read-only: find position-and-rotation blocks (4x4) in the player and partner, and watch if they move.
Usage: python -I find_position.py [seconds]"""
import os, struct, sys, time
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from live import Game, PCM
SIZE = 0x2800


def mats(b):
    out = {}
    f = struct.unpack('<%df' % (len(b) // 4), b)
    dot = lambda a, c: sum(x * y for x, y in zip(a, c))
    for i in range(0, len(f) - 15):
        r = [f[i + 4 * n:i + 4 * n + 3] for n in range(4)]
        if not all(x == x and abs(x) < 1e5 for v in r for x in v):
            continue
        if all(abs(dot(r[n], r[n]) - 1) < .01 for n in range(3)) and abs(dot(r[0], r[1])) < .01 and abs(dot(r[0], r[2])) < .01 and abs(dot(r[1], r[2])) < .01:
            if max(map(abs, r[3])) > 5:
                out[4 * i] = tuple(round(x, 2) for x in r[3])
    return out


g = Game()
m = g.glob(PCM)
secs = float(sys.argv[1]) if len(sys.argv) > 1 else 20
seen = {}
end = time.time() + secs
while time.time() < end:
    for who, o in (('player', 0x10), ('partner', 0x14)):
        a = g.u32(m + o)
        b = g.read(a, SIZE) if a else None
        for k, v in (mats(b) if b else {}).items():
            seen.setdefault((who, k), []).append(v)
    time.sleep(.25)
for (who, k), v in sorted(seen.items(), key=lambda x: (x[0][0] != 'player', x[0][1])):
    print(who, '+%#x' % k, 'samples', len(v), 'different', len(set(v)), 'first', v[0], 'last', v[-1])
