"""Read only. Waits for the game, then saves the partner's movement data 20 times a second while the partner is held.
Each row: time, position (3 floats), 0x200 bytes of the movement part, 0x60 bytes of the idle
animation part, 20 on/off bytes for the moves (7 = walk, 8 = stand), 0x100 bytes of the animation part at +0xB90.
Usage: python -I record_partner.py out.bin   Ends when the game closes, or after 90 minutes."""
import os
import struct
import sys
import time
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from live import Game, PCM, PE32, k, walk

ROW = struct.Struct('<d12s512s96s20s256s')


def wait_for_game(end):
    # Opening the game in its first seconds seems to crash it (3 of 3 times, 2026-12-29), so only look at the
    # process list until the same process has been there for a minute.
    pid = since = 0
    while time.time() < end:
        now = [e.pid for e in walk(2, 0, PE32, k.Process32FirstW, k.Process32NextW) if e.name.lower() == 'lanoire.exe']
        if not now or now[0] != pid:
            pid, since = (now[0] if now else 0), time.time()
        elif time.time() - since > 60:
            return
        time.sleep(3)


def main(path):
    end = time.time() + 90 * 60
    g = None
    rows = fails = 0
    with open(path, 'wb') as out:
        while time.time() < end:
            if g is None:
                try:
                    wait_for_game(end)
                    g = Game()
                    print('game found', flush=True)
                except (Exception, SystemExit):
                    time.sleep(3)
                    continue
            try:
                m = g.glob(PCM)
                if not m:
                    if g.read(0x400000 + g.slide, 2) != b'MZ':
                        raise OSError('game gone')
                    time.sleep(1)
                    continue
                p = g.u32(m + 0x14)
                if not p or g.read(p + 0x1005, 1)[0] & 3 == 3:
                    time.sleep(.1)
                    continue
                t = g.read(g.u32(p + 0xE40 + 0x78), 80)
                moves = bytes(g.read(x + 7, 1)[0] if x else 255 for x in struct.unpack('<20I', t))
                out.write(ROW.pack(time.time(), g.read(p + 0x1D0, 12), g.read(p + 0xE40, 512), g.read(p + 0x1620, 96),
                                   moves, g.read(p + 0xB90, 256)))
                out.flush()
                rows += 1
                fails = 0
                time.sleep(.05)
            except Exception as e:
                fails += 1
                if fails > 20:
                    if not rows:   # the first process can be the launcher's
                        g, fails = None, 0
                        continue
                    print('ended:', e)
                    break
                time.sleep(.5)
    print(rows, 'rows')


if __name__ == '__main__':
    main(sys.argv[1])
