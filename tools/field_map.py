"""Read-only: list named fields (name, offset, type code) that LANoire.exe registers at start-up,
and guess the global pointer for each Singleton class.
Usage: python -I field_map.py <LANoire.exe> <classes.csv> <fields.csv> <singletons.csv>

A registration looks like:  push offset ; push "Name" ; push type ; (small mov) ; call
The function holding a class's registrations is a method in the vtable of XxxDefinition, which names the owner."""
import bisect, collections, csv, re, struct, sys

d = open(sys.argv[1], 'rb').read()
pe = struct.unpack_from('<I', d, 0x3c)[0]
nsec, optsize = struct.unpack_from('<H', d, pe + 6)[0], struct.unpack_from('<H', d, pe + 20)[0]
BASE = 0x400000
secs = {}
for i in range(nsec):
    b = pe + 24 + optsize + 40 * i
    vs, va, rs, rp = struct.unpack_from('<IIII', d, b + 8)
    secs[d[b:b + 8].rstrip(b'\0').decode()] = (BASE + va, rs, rp, vs)
T0, TS, TP, _ = secs['.text']
R0, RS, RP, _ = secs['.rdata']
D0, _, _, DV = secs['.data']
text = d[TP:TP + TS]


def cstr(va):
    if not R0 <= va < R0 + RS:
        return None
    p = RP + va - R0
    if d[p - 1] != 0:
        return None
    s = d[p:d.index(b'\0', p)]
    return s.decode('latin1') if s and all(32 <= c < 127 for c in s) else None


# function starts: after padding (cc) or a ret followed by padding, on a 16-byte boundary
starts = [0] + [m.end() for m in re.finditer(rb'\xcc+', text) if m.end() % 16 == 0]


def fn(p):
    return starts[bisect.bisect_right(starts, p) - 1]


classes = list(csv.DictReader(open(sys.argv[2], encoding='utf-8')))
vt = {int(r['vtable'], 16): r for r in classes}
vsites = collections.defaultdict(list)    # vtable -> code positions
for m in re.finditer(rb'(?s)\xc7(?:[\x00-\x07]|[\x40-\x47].|[\x80-\x87]....|\x44\x24.|\x04\x24|\x05....)(?=(....))', text):
    v = struct.unpack('<I', m.group(1))[0]
    if v in vt:
        vsites[v].append(m.start())

methods = collections.defaultdict(set)     # code address -> XxxDefinition classes that have it as a method
for v, r in vt.items():
    if r['class'].endswith('Definition'):
        for k in range(int(r['methods'])):
            methods[struct.unpack_from('<I', d, RP + v - R0 + 4 * k)[0]].add(r['class'])

ident = re.compile(r'[A-Za-z_][A-Za-z0-9_]{1,60}$')
fields = []
pat = re.compile(rb'(?s)(?:\x6a(.)|\x68(....))\x68(....)\x6a(.)(?:.{0,8}?)\xe8')
pos = 0
while True:
    m = pat.search(text, pos)
    if not m:
        break
    name = cstr(struct.unpack('<I', m.group(3))[0])
    pos = m.start() + 1
    if not name or not ident.match(name):
        continue
    o = m.group(1)[0] if m.group(1) is not None else struct.unpack('<I', m.group(2))[0]
    if o > 0x4000:
        continue
    f = fn(m.start())
    own = sorted(methods.get(T0 + f, ()))
    fields.append(('|'.join(x[:-10] for x in own) or '?', hex(o), name, m.group(4)[0], hex(T0 + f), hex(T0 + m.start())))
with open(sys.argv[3], 'w', newline='', encoding='utf-8') as fh:
    w = csv.writer(fh)
    w.writerow(['owner', 'offset', 'field', 'type_code', 'function', 'code_address'])
    w.writerows(fields)
print('fields', len(fields), 'with owner', sum(f[0] != '?' for f in fields), 'functions', len({f[4] for f in fields}))
print('type codes', collections.Counter(f[3] for f in fields).most_common(20))

# singleton pointers: stores to a fixed .data address close to the place the vtable is written
out = []
for r in classes:
    if '?$Singleton@' not in r['parents_with_offsets'] or r['offset_in_object'] != '0' or r['class'].startswith('?'):
        continue
    v = int(r['vtable'], 16)
    c = collections.Counter()
    for p in vsites.get(v, []):
        for m in re.finditer(rb'(?s)(?:\xa3|\x89[\x05\x0d\x15\x1d\x2d\x35\x3d])(....)', text[max(0, p - 96):p + 96]):
            a = struct.unpack('<I', m.group(1))[0]
            if D0 <= a < D0 + DV:
                c[a] += 1
    out.append((r['class'], r['vtable'], ' '.join(hex(T0 + p) for p in vsites.get(v, [])[:4]),
                ' '.join('%#x(%d)' % x for x in c.most_common(4))))
with open(sys.argv[4], 'w', newline='', encoding='utf-8') as fh:
    w = csv.writer(fh)
    w.writerow(['class', 'vtable', 'vtable_written_at', 'global_pointer_candidates'])
    w.writerows(out)
print('singletons', len(out), 'with a candidate', sum(bool(o[3]) for o in out))
