"""Read-only look at the running game. Opens it with query + read rights only, so it cannot write to it.
Usage: python -I live.py            check managers, player and partner
As a module: Game().u32(addr), .read(addr, n), .cls(object address)"""
import csv, ctypes as C, os, struct, sys
from ctypes import wintypes as W

k = C.WinDLL('kernel32', use_last_error=True)
k.OpenProcess.restype = W.HANDLE
k.CreateToolhelp32Snapshot.restype = W.HANDLE
k.ReadProcessMemory.argtypes = [W.HANDLE, C.c_void_p, C.c_void_p, C.c_size_t, C.POINTER(C.c_size_t)]
HERE = os.path.dirname(os.path.abspath(__file__))
READ_ONLY = 0x0400 | 0x0010  # PROCESS_QUERY_INFORMATION | PROCESS_VM_READ
PCM = 0x1526508


class PE32(C.Structure):
    _fields_ = [('size', W.DWORD), ('u', W.DWORD), ('pid', W.DWORD), ('heap', C.c_size_t), ('mod', W.DWORD),
                ('threads', W.DWORD), ('ppid', W.DWORD), ('pri', W.LONG), ('flags', W.DWORD), ('name', W.WCHAR * 260)]


class ME32(C.Structure):
    _fields_ = [('size', W.DWORD), ('mid', W.DWORD), ('pid', W.DWORD), ('g', W.DWORD), ('p', W.DWORD),
                ('base', C.c_size_t), ('bsize', W.DWORD), ('h', C.c_void_p), ('name', W.WCHAR * 256), ('path', W.WCHAR * 260)]


def walk(flag, pid, st, first, nxt):
    s = k.CreateToolhelp32Snapshot(flag, pid)
    e = st()
    e.size = C.sizeof(st)
    ok = first(W.HANDLE(s), C.byref(e))
    while ok:
        yield e
        ok = nxt(W.HANDLE(s), C.byref(e))
    k.CloseHandle(W.HANDLE(s))


class Game:
    def __init__(self):
        pids = [e.pid for e in walk(2, 0, PE32, k.Process32FirstW, k.Process32NextW) if e.name.lower() == 'lanoire.exe']
        if not pids:
            sys.exit('L.A. Noire is not running.')
        self.pid = pids[0]
        base = [e.base for e in walk(0x18, self.pid, ME32, k.Module32FirstW, k.Module32NextW) if e.name.lower() == 'lanoire.exe']
        self.h = k.OpenProcess(READ_ONLY, False, self.pid)
        if not self.h or not base:
            sys.exit('Could not open the game for reading, error %d' % C.get_last_error())
        self.slide = base[0] - 0x400000
        with open(os.path.join(HERE, '..', 'map', 'classes.csv'), encoding='utf-8') as f:
            self.vt = {int(r['vtable'], 16): (r['class'], int(r['offset_in_object'])) for r in csv.DictReader(f)}

    def read(self, a, n):
        b = C.create_string_buffer(n)
        g = C.c_size_t()
        return b.raw if k.ReadProcessMemory(self.h, a, b, n, C.byref(g)) and g.value == n else None

    def u32(self, a):
        b = self.read(a, 4)
        return struct.unpack('<I', b)[0] if b else 0

    def glob(self, a):
        return self.u32(a + self.slide)

    def cls(self, obj):
        """(class name, offset) from the object's method table, or None"""
        return self.vt.get(self.u32(obj) - self.slide) if obj > 0x10000 else None


if __name__ == '__main__':
    g = Game()
    print('pid', g.pid, 'base', hex(g.slide + 0x400000))
    good = bad = empty = 0
    with open(os.path.join(HERE, '..', 'map', 'singletons.csv'), encoding='utf-8') as f:
        for r in csv.DictReader(f):
            if not r['global_pointer_candidates']:
                continue
            p = g.glob(int(r['global_pointer_candidates'].split('(')[0], 16))
            c = g.cls(p)
            if not p:
                empty += 1
            elif c and c[0] == r['class']:
                good += 1
            else:
                bad += 1
                print('  mismatch', r['class'], hex(p), c)
    print('managers: right', good, 'wrong', bad, 'empty now', empty)
    m = g.glob(PCM)
    print('PlayableCharacterManager', hex(m), g.cls(m))
    for n, o in (('player', 0x10), ('partner', 0x14)):
        a = g.u32(m + o)
        print(n, hex(a), g.cls(a))
        if a:
            for q in range(0, 0x400, 4):
                c = g.cls(g.u32(a + q))
                if c:
                    print('   +%#x -> %s (+%d) %#x' % (q, c[0], c[1], g.u32(a + q)))
