"""Writes plugin/event_table.h: every kind of action and behaviour in the game, with its fields.
Usage: python tools/make_events.py "path/to/LANoire.exe"
It reads map/classes.csv and map/fields.csv, and checks each method table against the program."""
import csv, re, struct, sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
BASE = 0x400000
exe = Path(sys.argv[1]).read_bytes()
pe = struct.unpack_from('<I', exe, 0x3C)[0]
count = struct.unpack_from('<H', exe, pe + 6)[0]
first = pe + 24 + struct.unpack_from('<H', exe, pe + 20)[0]
parts = [struct.unpack_from('<4I', exe, first + 40 * i + 8) for i in range(count)]


def at(address):
    for size, start, raw, offset in parts:
        if BASE + start <= address < BASE + start + min(size, raw):
            return offset + address - BASE - start


def number(address):
    place = at(address)
    return struct.unpack_from('<I', exe, place)[0] if place else 0


def text(address):
    place = at(address)
    return exe[place:exe.index(b'\0', place)].decode('latin1') if place else ''


def real_name(table):
    info = number(number(table - 4) + 12)
    return text(info + 8)[4:-2] if info else ''


def choices(start, end):
    found = ''
    for a in range(max(start, end - 200), end - 4):
        if exe[at(a)] == 0x68:
            t = text(number(a + 1))
            if t.count('|') and re.fullmatch(r'[ -~]+', t):
                found = t
    return found


classes = list(csv.DictReader(open(ROOT / 'map/classes.csv', encoding='utf-8')))
own = {}
last = {}
for f in csv.DictReader(open(ROOT / 'map/fields.csv', encoding='utf-8')):
    code = int(f['code_address'], 16)
    before = last.get(f['function'], int(f['function'], 16))
    last[f['function']] = code
    kind = int(f['type_code'])
    own.setdefault(f['owner'], []).append((int(f['offset'], 16), kind, f['field'], choices(before, code) if kind in (1, 50) else ''))

kinds, fields = [], []
for c in classes:
    chain = [p.split('+')[0].strip() for p in (c['parents_with_offsets'] or '').split('<')]
    what = 0 if 'Action' in chain else 1 if 'Behavior' in chain else -1
    if what < 0 or c['offset_in_object'] != '0':
        continue
    table = int(c['vtable'], 16)
    if real_name(table) != c['class']:
        sys.exit(f"{c['class']}: the program has another name at {table:#x}")
    seen = {}
    for name in [c['class']] + chain:
        for f in own.get(name, []):
            seen.setdefault(f[0], f)
    mine = [seen[k] for k in sorted(seen)] if what == 0 else []
    kinds.append((table, what, len(fields), len(mine), c['class']))
    fields += mine

out = ['#pragma once', '#include <windows.h>', '',
       'struct EventField { WORD at; BYTE type; const char *name, *choices; };',
       'struct EventKind { DWORD table; BYTE behaviour; WORD first; BYTE fields; const char* name; };', '',
       'static const EventField kEventFields[] = {']
out += ['    {0x%x, %d, "%s", %s},' % (a, k, n, '"%s"' % c.replace('\\', '\\\\').replace('"', '\\"') if c else '0') for a, k, n, c in fields]
out += ['};', 'static const EventKind kEventKinds[] = {']
out += ['    {0x%x, %d, %d, %d, "%s"},' % k for k in kinds]
out += ['};', '']
(ROOT / 'plugin/event_table.h').write_text('\r\n'.join(out), encoding='utf-8', newline='')
print(sum(k[1] == 0 for k in kinds), 'actions,', sum(k[1] for k in kinds), 'behaviours,', len(fields), 'fields,', sum(bool(f[3]) for f in fields), 'with named choices')
