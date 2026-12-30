"""Build the watcher plugin, and test it in a stand-in program. The game is not needed and not started.
Usage: python -I build.py <llvm-mingw folder> [--test] [--check <LANoire.exe>]
Result: out/lanoire-watcher.asi"""
import hashlib, os, re, struct, subprocess, sys

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, 'out')
SOURCE = os.path.join(HERE, 'watcher.cpp')
CXX = os.path.join(sys.argv[1], 'bin', 'i686-w64-mingw32-clang++.exe')
FLAGS = ['-std=c++17', '-O2', '-Wall', '-Wextra', '-Wno-cast-function-type-mismatch', '-static', '-s']


def compile_to(name, source, *extra):
    subprocess.run([CXX, *FLAGS, *extra, source, '-o', os.path.join(OUT, name), '-lbcrypt', '-lwinmm'], check=True)


def run(plugin, mode, seconds):
    log = os.path.join(OUT, plugin[:-4] + '.log')
    if os.path.exists(log):
        os.remove(log)
    r = subprocess.run([os.path.join(OUT, 'test_host.exe'), os.path.join(OUT, plugin), mode, str(seconds)],
                       capture_output=True, text=True, timeout=60)
    with open(log) as f:
        return r.returncode, r.stdout.strip(), f.read()


def expect(name, *conditions):
    print('PASS' if all(conditions) else 'FAIL', name)
    return all(conditions)


def check(exe):
    d = open(exe, 'rb').read()
    s = open(SOURCE, encoding='utf-8').read()
    n = lambda k: [int(x, 16) for x in re.findall(r'0x[0-9A-Fa-f]+', re.search(k + r'(?:\[\])? = ([^;]+);', s).group(1))]
    pe = struct.unpack_from('<I', d, 0x3c)[0]
    count, opt = struct.unpack_from('<H', d, pe + 6)[0], struct.unpack_from('<H', d, pe + 20)[0]
    secs = [struct.unpack_from('<IIII', d, pe + 24 + opt + 40 * i + 8) for i in range(count)]
    off = lambda va: next(rp + va - 0x400000 - v for _, v, rs, rp in secs if v <= va - 0x400000 < v + rs)
    u32 = lambda va: struct.unpack_from('<I', d, off(va))[0]
    name = lambda t: d[off(u32(u32(t - 4) + 12) + 8):][:80].split(b'\0')[0].decode()
    ok = expect('file is build 2675.1', hashlib.sha256(d).hexdigest() in s)
    for table, want in zip(n('kEngineTables') + n('kActorInstanceTable'), ('DX9_Engine', 'DX11_Engine', 'ActorInstance')):
        ok &= expect('%#x is the table of %s' % (table, want), name(table) == '.?AV%s@@' % want)
    slot = int(re.search(r'kFrameSlot = (\d+)', s).group(1))
    for table in n('kEngineTables'):
        ok &= expect('slot %d of %#x holds the frame function' % (slot, table), u32(table + 4 * slot) == n('kFrameFunction')[0])
    text = d[secs[0][3]:secs[0][3] + secs[0][2]]
    call = b'\x8b\x0d' + struct.pack('<I', n('kEnginePointer')[0])
    ok &= expect('the frame loop at 0x9ee930 loads the engine pointer', call in d[off(0x9EE930):off(0x9EE930) + 0x100])
    return ok


os.makedirs(OUT, exist_ok=True)
compile_to('lanoire-watcher.asi', SOURCE, '-shared', '-Werror')
print('built', os.path.join(OUT, 'lanoire-watcher.asi'), os.path.getsize(os.path.join(OUT, 'lanoire-watcher.asi')), 'bytes')
good = True
if '--check' in sys.argv:
    good &= check(sys.argv[sys.argv.index('--check') + 1])
if '--test' in sys.argv:
    compile_to('watcher-test.asi', SOURCE, '-shared', '-DWATCHER_TEST', '-Wno-unused-const-variable', '-DWATCH_SECONDS=3', '-DLOG_EVERY_MS=500')
    compile_to('test_host.exe', os.path.join(HERE, 'test_host.cpp'))
    code, out, log = run('watcher-test.asi', 'ok', 8)
    print(log)
    host = hashlib.sha256(open(os.path.join(OUT, 'test_host.exe'), 'rb').read()).hexdigest()
    good &= expect('normal run', code == 0, 'bad=0 swapped=1 restored=1' in out, 'RESULT: PASS' in log, 'pauses 1' in log)
    good &= expect('file hash is right', host in log)
    code, out, log = run('watcher-test.asi', 'threads', 8)
    good &= expect('second thread is noticed', 'bad=0' in out, 'restored=1' in out, 'RESULT: NOT PASSED' in log)
    code, out, log = run('watcher-test.asi', 'taken', 3)
    good &= expect('entry in use: does nothing', 'bad=0 swapped=0' in out, 'not the expected address' in log)
    code, out, log = run('lanoire-watcher.asi', 'ok', 3)
    good &= expect('real plugin in another program: does nothing', 'bad=0 swapped=0' in out, 'not the build' in log)
sys.exit(0 if good else 1)
