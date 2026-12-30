"""Read-only: list every C++ class in LANoire.exe with its vtable address, method count and parents.
Usage: python -I class_map.py <LANoire.exe> <out.csv>"""
import bisect, csv, re, struct, sys

d = open(sys.argv[1], 'rb').read()
pe = struct.unpack_from('<I', d, 0x3c)[0]
nsec, optsize = struct.unpack_from('<H', d, pe + 6)[0], struct.unpack_from('<H', d, pe + 20)[0]
BASE = struct.unpack_from('<I', d, pe + 24 + 28)[0]
secs = {}
for i in range(nsec):
    b = pe + 24 + optsize + 40 * i
    vs, va, rs, rp = struct.unpack_from('<IIII', d, b + 8)
    secs[d[b:b + 8].rstrip(b'\0').decode()] = (BASE + va, rs, rp)


def off(va):
    for s, rs, rp in secs.values():
        if s <= va < s + rs:
            return rp + va - s
    return None


def u32(va):
    p = off(va)
    return struct.unpack_from('<I', d, p)[0] if p is not None and p + 4 <= len(d) else 0


def pretty(n):
    n = n[4:]
    if n.startswith('?$'):
        return n
    return '::'.join(reversed([x for x in n.rstrip('@').split('@') if x]))


tds = {}
for nm in ('.data', '.rdata'):
    s, rs, rp = secs[nm]
    for m in re.finditer(rb'\.\?A[VU][ -~]{2,400}?@@\0', d[rp:rp + rs]):
        tds[s + m.start() - 8] = pretty(m.group()[:-1].decode())

ts, trs, _ = secs['.text']
rs_, rrs, rrp = secs['.rdata']
words = struct.unpack_from('<%dI' % (rrs // 4), d, rrp)
cols = {}
for i in range(len(words) - 4):
    if words[i] == 0 and words[i + 3] in tds and rs_ <= words[i + 4] < rs_ + rrs and words[i + 1] < 0x100000:
        cols[rs_ + 4 * i] = (words[i + 1], words[i + 3], words[i + 4])


def bases(chd):
    n, arr = u32(chd + 8), u32(chd + 12)
    out = []
    for k in range(1, min(n, 64)):
        bcd = u32(arr + 4 * k)
        out.append((tds.get(u32(bcd), '?'), u32(bcd + 8)))
    return out


vt = [(i + 1, words[i]) for i in range(len(words) - 1) if words[i] in cols]
starts = [i for i, _ in vt]
rows = []
for i, col in vt:
    j = i
    nxt = bisect.bisect_right(starts, i)
    end = starts[nxt] - 1 if nxt < len(starts) else len(words)
    while j < end and ts <= words[j] < ts + trs:
        j += 1
    sub, td, chd = cols[col]
    rows.append((tds[td], hex(rs_ + 4 * i), sub, j - i, ' < '.join('%s+%#x' % b for b in bases(chd))))
rows.sort()
with open(sys.argv[2], 'w', newline='', encoding='utf-8') as f:
    w = csv.writer(f)
    w.writerow(['class', 'vtable', 'offset_in_object', 'methods', 'parents_with_offsets'])
    w.writerows(rows)
print('type names', len(tds), 'locators', len(cols), 'vtables', len(rows), 'classes with vtable', len({r[0] for r in rows}))
