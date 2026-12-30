"""Read-only: which offsets inside a manager object the game reads most.
Usage: python -I access.py <LANoire.exe> <global pointer hex> [...]"""
import collections, struct, sys
d = open(sys.argv[1], 'rb').read()
pe = struct.unpack_from('<I', d, 0x3c)[0]
rs, rp = struct.unpack_from('<II', d, pe + 24 + 224 + 16)
t = d[rp:rp + rs]
for g in sys.argv[2:]:
    k = struct.pack('<I', int(g, 16)); c = collections.Counter()
    for reg, op in ((0, b'\xa1'), (1, b'\x8b\x0d'), (2, b'\x8b\x15'), (3, b'\x8b\x1d'), (6, b'\x8b\x35'), (7, b'\x8b\x3d')):
        p = t.find(op + k)
        while p >= 0:
            q = p + len(op) + 4
            for i in range(q, q + 10):
                if t[i] == 0x8b and t[i + 1] & 7 == reg and t[i + 1] >> 6 in (1, 2):
                    c[t[i + 2] if t[i + 1] >> 6 == 1 else struct.unpack_from('<I', t, i + 2)[0]] += 1; break
            p = t.find(op + k, p + 1)
    print(g, [(hex(a), n) for a, n in c.most_common(8)])
