"""Read-only: list every class the game can save, with the address of its save and load code.
Usage: python -I save_map.py <LANoire.exe> <classes.csv> <out.csv>

SaveObject is the shared parent. Method 4 writes the object, method 5 reads it back, both through the
stream whose pointer is held at STREAM. "uses_stream" says if that code touches the stream itself."""
import bisect, csv, re, struct, sys

STREAM = 0x13F1264
BASE = 0x400000
d = open(sys.argv[1], 'rb').read()
pe = struct.unpack_from('<I', d, 0x3c)[0]
nsec, optsize = struct.unpack_from('<H', d, pe + 6)[0], struct.unpack_from('<H', d, pe + 20)[0]
secs = [struct.unpack_from('<IIII', d, pe + 24 + optsize + 40 * i + 8) for i in range(nsec)]
T0, TS, TP = BASE + secs[0][1], secs[0][2], secs[0][3]
text = d[TP:TP + TS]


def u32(va):
    for _, v, rs, rp in secs:
        if v <= va - BASE < v + rs:
            return struct.unpack_from('<I', d, rp + va - BASE - v)[0]
    return 0


starts = [0] + [m.end() for m in re.finditer(rb'\xcc+', text) if m.end() % 16 == 0]
fn = lambda va: T0 + starts[bisect.bisect_right(starts, va - T0) - 1]
loads = rb'(?s)(?:\xa1|\x8b[\x05\x0d\x15\x1d\x25\x2d\x35\x3d])' + re.escape(struct.pack('<I', STREAM))
users = {fn(T0 + m.start()) for m in re.finditer(loads, text)}

rows, parent = [], set()
with open(sys.argv[2], encoding='utf-8') as f:
    for r in csv.DictReader(f):
        if r['class'] == 'SaveObject':
            parent = {u32(int(r['vtable'], 16) + 16), u32(int(r['vtable'], 16) + 20)}
        if r['offset_in_object'] != '0' or not re.search(r'(^| < )SaveObject\+0x0', r['parents_with_offsets']):
            continue
        v = int(r['vtable'], 16)
        save, load = u32(v + 16), u32(v + 20)
        rows.append([r['class'], r['vtable'], save, load, int(save in users), int(load in users)])

# not real code: the parent's own unfilled entries, and functions that only return
empty = parent | {a for r in rows for a in r[2:4] if text[a - T0] in (0xc2, 0xc3)}
with open(sys.argv[3], 'w', newline='', encoding='utf-8') as f:
    w = csv.writer(f)
    w.writerow(['class', 'vtable', 'save_code', 'load_code', 'save_uses_stream', 'load_uses_stream'])
    for c, v, s, l, a, b in sorted(rows):
        w.writerow([c, v, '' if s in empty else hex(s), '' if l in empty else hex(l), a, b])
print('classes', len(rows), 'with own save code', sum(r[2] not in empty for r in rows), 'with own load code', sum(r[3] not in empty for r in rows))
print('save code that uses the stream directly', sum(r[4] for r in rows), 'load', sum(r[5] for r in rows))
print('counted as empty', sorted(hex(a) for a in empty))
