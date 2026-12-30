"""Read-only: after code loads [global]+field, which offset does it read next from that object?
Usage: python -I chain.py <LANoire.exe> <global hex> <field hex>"""
import collections, struct, sys
d = open(sys.argv[1], 'rb').read(); G = int(sys.argv[2], 16); F = int(sys.argv[3], 16)
pe = struct.unpack_from('<I', d, 0x3c)[0]
rs, rp = struct.unpack_from('<II', d, pe + 24 + 224 + 16); t = d[rp:rp + rs]
def nxt(q, reg, span=14):
    for i in range(q, q + span):
        m = t[i + 1]
        if t[i] == 0x8b and m & 7 == reg and m >> 6 in (1, 2) and reg != 4:
            two = m >> 6 == 2
            return (struct.unpack_from('<I', t, i + 2)[0] if two else t[i + 2]), (m >> 3) & 7, i + (6 if two else 3)
c = collections.Counter(); k = struct.pack('<I', G)
for reg, op in ((0, b'\xa1'), (1, b'\x8b\x0d'), (2, b'\x8b\x15'), (3, b'\x8b\x1d'), (6, b'\x8b\x35'), (7, b'\x8b\x3d')):
    p = t.find(op + k)
    while p >= 0:
        a = nxt(p + len(op) + 4, reg)
        if a and a[0] == F:
            b = nxt(a[2], a[1])
            if b: c[hex(b[0])] += 1
        p = t.find(op + k, p + 1)
print(sys.argv[2], sys.argv[3], c.most_common(8))
