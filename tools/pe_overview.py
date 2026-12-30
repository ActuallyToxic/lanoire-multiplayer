"""Read-only overview of a 32-bit Windows program: sections, imports, class names, text.
Usage: python -I pe_overview.py <path to LANoire.exe>"""
import collections, hashlib, math, re, struct, sys

d = open(sys.argv[1], 'rb').read()
print('size', len(d), 'sha256', hashlib.sha256(d).hexdigest())
pe = struct.unpack_from('<I', d, 0x3c)[0]
machine, nsec, stamp, _, _, optsize, _ = struct.unpack_from('<HHIIIHH', d, pe + 4)
o = pe + 24
entry = struct.unpack_from('<I', d, o + 16)[0]
base = struct.unpack_from('<I', d, o + 28)[0]
print('machine', hex(machine), 'stamp', stamp, 'entry', hex(base + entry), 'base', hex(base),
      'dllchar', hex(struct.unpack_from('<H', d, o + 70)[0]))
dirs = [struct.unpack_from('<II', d, o + 96 + 8 * i) for i in range(16)]
secs = []
for i in range(nsec):
    b = o + optsize + 40 * i
    name = d[b:b + 8].rstrip(b'\0').decode('latin1')
    vs, va, rs, rp = struct.unpack_from('<IIII', d, b + 8)
    flags = struct.unpack_from('<I', d, b + 36)[0]
    secs.append((name, va, vs, rp, rs))
    x = d[rp:rp + rs]
    c = collections.Counter(x)
    ent = -sum(v / len(x) * math.log2(v / len(x)) for v in c.values()) if x else 0
    print(f'{name:9} va {base+va:#x} vsize {vs:#x} raw {rs:#x} flags {flags:#x} entropy {ent:.2f}')


def off(rva):
    for _, va, vs, rp, rs in secs:
        if va <= rva < va + rs:
            return rp + rva - va
    return None


def cstr(p):
    return d[p:d.index(b'\0', p)].decode('latin1')


print('dirs', [(i, hex(a), b) for i, (a, b) in enumerate(dirs) if a])
p = off(dirs[1][0]) if dirs[1][0] else None
while p:
    a = struct.unpack_from('<IIIII', d, p)
    if not a[3]:
        break
    t = off(a[0] or a[4])
    names = []
    while t:
        v = struct.unpack_from('<I', d, t)[0]
        if not v:
            break
        q = None if v >> 31 else off(v)
        names.append('#%d' % (v & 0xffff) if v >> 31 else cstr(q + 2) if q else '?')
        t += 4
    print(cstr(off(a[3])), len(names), ' '.join(names[:10]))
    p += 20
rt = re.findall(rb'\.\?A[VU][ -~]{2,200}?@@\0', d)
print('class names (RTTI)', len(rt))
print(b' '.join(rt[:60]).decode().replace('\0', ''))
st = [x.group().decode() for x in re.finditer(rb'[ -~]{5,}', d)]
print('strings', len(st))
for k in ['player', 'network', 'multiplayer', 'coop', 'lua', 'script', 'entity', 'vehicle', 'ped',
          'navmesh', 'world', '.pdb', '.cpp', 'session', 'partner', 'spawn', 'transform', 'position']:
    h = [s for s in st if k in s.lower()]
    print('\n##', k, len(h), ' | '.join(s[:90] for s in h[:25]))
