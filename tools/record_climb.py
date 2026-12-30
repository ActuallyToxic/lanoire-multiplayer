"""Read only. Records 30 times a second what the player and the partner are doing: state, moves, position, the climbing
parts, and the start of the case manager. To learn how the game jumps fences and starts street crimes.
Usage: python record_climb.py out.bin [minutes]   Waits for the game, for 3 hours at most. Ends when the game closes, or after the minutes.
       python record_climb.py --now out.bin [minutes]   Does not wait. Only when the game has been running for 2 minutes or more.
       python record_climb.py --show out.bin      Tells what happened, in order."""
import os
import struct
import sys
import time
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

STATES = {0x1690: 'Brawling', 0x16D0: 'Climbing', 0x1760: 'Cover', 0x1804: 'Shooting', 0x1830: 'Dead', 0x184C: 'CustomDeath', 0x1860: 'Falling',
          0x1908: 'Hiding', 0x1950: 'Ledge', 0x19B0: 'Notebook', 0x19C0: 'Inspection', 0x1A60: 'OnFoot', 0x1B10: 'OnGround', 0x1B18: 'PlayAnimation',
          0x1B60: 'Seated', 0x1BE0: 'Tackle', 0x1C10: 'Special', 0x1C20: 'Trolley', 0x1CC4: 'Vehicle'}
# per person: state, movement system, position, 20 moves on/off, then the climbing, falling and ledge parts
PERSON = struct.Struct('<iifff20s144s128s96s')
CASE = 0x1526570
HEAD = struct.Struct('<d')
ROW = HEAD.size + 2 * PERSON.size + 276


def person(g, p):
    if not p:
        return bytes(PERSON.size)
    b = g.read(p, 0x1D00)
    if not b:
        return bytes(PERSON.size)
    u = lambda o: struct.unpack_from('<I', b, o)[0]
    moves = g.u32(p + 0xE40 + 0x78)
    on = bytes((g.read(x + 7, 1) or b'\0')[0] if x else 0 for x in struct.unpack('<20I', g.read(moves, 80) or bytes(80))) if moves else bytes(20)
    rel = lambda o: u(o) - p if u(o) else -1
    return PERSON.pack(rel(0x18C), rel(0xB80), *struct.unpack_from('<3f', b, 0x1D0), on, b[0x16D0:0x1760], b[0x1860:0x18E0], b[0x1950:0x19B0])


def wait_for_game(end):
    """Opening the game while it starts seems to crash it, so only look at the process list until it has been there for 2 minutes."""
    from live import PE32, k, walk
    pid = since = 0
    while time.time() < end:
        now = [e.pid for e in walk(2, 0, PE32, k.Process32FirstW, k.Process32NextW) if e.name.lower() == 'lanoire.exe']
        if not now or now[0] != pid:
            pid, since = (now[0] if now else 0), time.time()
        elif time.time() - since > 120:
            return True
        time.sleep(3)
    return False


def record(path, minutes, wait=True):
    from live import Game, PCM
    if wait and not wait_for_game(time.time() + 3 * 3600):
        sys.exit('The game was not started')
    g = Game()
    end, n, last, wrote = time.time() + minutes * 60, 0, None, 0
    with open(path, 'wb') as f:
        while time.time() < end:
            if not g.read(g.slide + 0x400000, 4):
                break                                  # the game is gone
            m, c, now = g.glob(PCM), g.glob(CASE), time.time()
            row = person(g, g.u32(m + 0x10) if m else 0) + person(g, g.u32(m + 0x14) if m else 0) + ((g.read(c, 276) if c else None) or bytes(276))
            if row != last or now - wrote > 1:         # standing still costs no space
                f.write(HEAD.pack(now) + row)
                last, wrote, n = row, now, n + 1
                if n % 30 == 0:
                    f.flush()
            time.sleep(1 / 30)
    print('ended,', n, 'rows')


def show(path):
    d = open(path, 'rb').read()
    was, case, t0 = {}, None, None
    for i in range(0, len(d) - ROW + 1, ROW):
        t = HEAD.unpack_from(d, i)[0]
        t0 = t0 or t
        clock = time.strftime('%H:%M:%S', time.localtime(t)) + ('%.2f' % (t % 1))[1:]
        for k, who in enumerate(('player', 'partner')):
            r = PERSON.unpack_from(d, i + HEAD.size + k * PERSON.size)
            now = (STATES.get(r[0], '%x' % (r[0] & 0xFFFFFFFF)), r[1], tuple(j for j, x in enumerate(r[5]) if x == 1))
            if was.get(who) != now:
                print('%s %-7s %-10s system %5x  moves %-28s at %.2f %.2f %.2f' % (clock, who, now[0], now[1] & 0xFFFFF, ' '.join(map(str, now[2])), *r[2:5]))
                was[who] = now
        c = d[i + ROW - 276:i + ROW]
        if case and c != case:
            ch = ['+%x %08x>%08x' % (o, struct.unpack_from('<I', case, o)[0], struct.unpack_from('<I', c, o)[0]) for o in range(0, 276, 4) if case[o:o + 4] != c[o:o + 4]]
            if len(ch) < 12:
                print(clock, 'case    ', ', '.join(ch))
        case = c


if __name__ == '__main__':
    if len(sys.argv) > 2 and sys.argv[1] == '--show':
        show(sys.argv[2])
    elif len(sys.argv) > 2 and sys.argv[1] == '--now':
        record(sys.argv[2], float(sys.argv[3]) if len(sys.argv) > 3 else 40, False)
    elif len(sys.argv) > 1:
        record(sys.argv[1], float(sys.argv[2]) if len(sys.argv) > 2 else 20)
    else:
        sys.exit(__doc__)
