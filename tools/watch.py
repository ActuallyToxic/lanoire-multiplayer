"""Read-only: show where the player and partner are, live, then check the numbers make sense.
Usage: python -I watch.py [seconds]"""
import math, os, struct, sys, time
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from live import Game, PCM
A, B = 0x1A0, 0x1E0

g = Game()
m = g.glob(PCM)


def mat(o, off):
    p = g.u32(m + o)
    b = g.read(p + off, 64) if p else None
    return struct.unpack('<16f', b) if b else None


secs = float(sys.argv[1]) if len(sys.argv) > 1 else 15
rows = []
t0 = time.time()
shown = -1
while time.time() - t0 < secs:
    t = time.time() - t0
    rows.append((t, mat(0x10, A), mat(0x10, B), mat(0x14, A)))
    if int(t) != shown and rows[-1][1]:
        shown = int(t)
        a, p = rows[-1][1], rows[-1][3]
        print('%3ds player x %.1f y %.1f z %.1f' % ((shown,) + a[12:15]), ' partner %.1f m away' % math.dist(a[12:15], p[12:15]) if p else ' no partner')
    time.sleep(.05)
rows = [r for r in rows if r[1] and r[2]]
if len(rows) < 6:
    sys.exit('Not enough to check. Load a save first, and watch for at least a second.')
speed = []
face = {n: [] for n in ('row0', 'row1', 'row2')}
for a, b in zip(rows[::5], rows[5::5]):
    d = [y - x for x, y in zip(a[1][12:15], b[1][12:15])]
    s = math.hypot(*d) / (b[0] - a[0])
    speed.append(s)
    if s > .5:
        for i, n in enumerate(face):
            r = b[1][4 * i:4 * i + 3]
            face[n].append(sum(x * y for x, y in zip(d, r)) / math.hypot(*d))
print('samples', len(rows), 'speed m/s average %.1f highest %.1f' % (sum(speed) / len(speed), max(speed)))
for n, v in face.items():
    if v:
        print('direction of travel against', n, '%.2f' % (sum(v) / len(v)))
# which block is ahead: does B now equal A later, or the other way round
moving = [i for i in range(len(rows) - 1) if rows[i][1][12:15] != rows[i + 1][1][12:15]]
if moving:
    v = lambda i: [y - x for x, y in zip(rows[i][1][12:15], rows[i + 1][1][12:15])]
    lead = [sum((b - a) * d for a, b, d in zip(rows[i][1][12:15], rows[i][2][12:15], v(i))) for i in moving]
    print('second block ahead in', sum(x > 0 for x in lead), 'behind in', sum(x < 0 for x in lead), 'same in', sum(x == 0 for x in lead))
