"""Rewrite the runtime's New Super Mario Bros. Wii (SMNE01 rev 1) guest addresses to Cubello's.

Run once on a clean tree (git is the undo):  retarget.py <symbols.txt>
Functions go by name: projects/nsmbw/MAP.txt -> the decomp's symbols.txt. Data addresses are in DATA.
A hook on a function Cubello does not link is wrapped in #if 0; other unknown addresses are listed.
"""
import re, sys, collections
from pathlib import Path
R = Path(__file__).resolve().parents[3]
LIT = re.compile(r'(?<![0-9A-Za-z_])(0x|func_)?(8[0-9A-Fa-f]{7})(?=u?(?![0-9A-Za-z_]))')
HOOK = re.compile(r'^[ \t]*(?:PPC_NATIVE_OVERRIDE(?:_VOID)?|REGISTER_\w+|GX_FATAL_STUB|MKW_KNOWN_\w+)\s*\(', re.M)
names = {}
for l in open(sys.argv[1]):
    m = re.match(r'(".*?"|\S+) = \.\w+:0x(\w+);', l)
    if m: names.setdefault(m[1].strip('"'), int(m[2], 16))
fn = {}
for l in (R / 'projects/nsmbw/MAP.txt').read_text().splitlines():
    p = l.split(None, 1)
    if len(p) == 2: fn[int(p[0], 16)] = p[1].strip()
DATA = {}
def span(old, new, size):
    for i in range(size): DATA[old + i] = new + i
span(0x8042A7C0, 0x802F7F60, 0xB0)   # VI .sbss: IsInitialized .. retraceCount
span(0x8038FAE0, 0x802677B0, 0x58)   # VI HorVer
span(0x8038FB80, 0x8027D200, 0x680)  # GX FifoObj, gxData
span(0x80390200, 0x8027D880, 0x48)   # GX GPFifo, CPUFifo
span(0x803904D0, 0x8027D8C8, 0x700)  # GX DisplayListFifo, __savedGXdata, OldCPUFifo
span(0x8042A8B8, 0x802F8210, 0x30)   # GX .sbss: CPUFifoReady .. DrawDone
span(0x8042A928, 0x802F7E88, 0x38)   # DVD .sbss: PausingFlag .. DVDInitialized
span(0x8042A9F0, 0x802F7F40, 8)      # DVDLow: freeDvdContext, dvdContextsInited, DVDLowInitCalled
span(0x8042AA18, 0x802F81C8, 0x20)   # DSP .sbss
span(0x8042AA50, 0x802F82C0, 0x18)   # SC .sbss
span(0x8042A700, 0x802F7DB0, 0xC)    # OSThread: Reschedule, RunQueueHint, RunQueueBits
span(0x8038E938, 0x802617D8, 0x700)  # OSThread: DefaultThread, RunQueue, IdleContext
DATA.update({
    0x8042A6D8: names['InterruptHandlerTable'], 0x80429530: names['SwitchThreadCallback'],
    0x8042A680: names['AlarmQueue'], 0x8038E5D0: names['__OSErrorTable'] + 0x40,
    0x80429508: names['__OSFpscrEnableBits'], 0x8037CD00: names['__AXDSPTask'],
    0x8037CD60: names['__AXDramImage'], 0x8032F400: names['axDspSlave'],
    0x8042A4B8: names['__AI_init_flag'], 0x8042A4BC: names['__AID_Active'],
    0x8042A4EC: names['__CallbackStack'], 0x8042A4F0: names['__AID_Callback'],
    0x8042E188: names['__GXData'], 0x803958B0: names['WaitingQueue'],
    0x8042A9B0: names['executing'], 0x80395BE0: names['dvdContexts'],
    0x8042A964: names['Prepared'],
    0x80396140: names['Control'], 0x803962E0: names['ConfBuf'],
    0x80343A08: 0x8022E180, 0x80343A50: 0x8022E1C8,  # SC area and game-region tables
    0x803D1B78: 0x802B2FD8,  # btm_cb
    0x8042AAB7: 0x802F8372,  # _wpadSpeakerVol
    0x8042A608: 0x802F8198, 0x8042A614: 0x802F81A4,  # __AXPB, __AXMaxVoices
})
DROP = '''src/netplay src/hle/nsmbw_menu_settings.cpp src/hle/nsmbw_menu_settings.h src/hle/gameplay_options.cpp
src/hle/nsmbw_camera.cpp src/hle/pause_exit.cpp src/hle/task_thread.cpp src/hle/strap_scene.cpp src/hle/egg_decomp.cpp
src/hle/gx/gx_egg.cpp src/hle/gx/light_texture_cache.cpp src/hle/gx/depth_blur.cpp src/host_suspend.cpp
src/display_settings.cpp src/dynamic_aspect.cpp'''.split()
import shutil
for d in DROP:
    p = R / 'runtime' / d
    if p.is_dir(): shutil.rmtree(p)
    elif p.exists(): p.unlink()
    else: print('not there:', d)
def strip_comments(t):
    """Same length, comments blanked."""
    return re.sub(r'//[^\n]*|/\*.*?\*/', lambda m: re.sub(r'[^\n]', ' ', m[0]), t, flags=re.S)
def new(a):
    if a in fn and fn[a] in names: return names[fn[a]]
    return DATA.get(a)
left = []; off = []; n = 0
for p in sorted([*(R/'runtime/src').rglob('*'), *(R/'runtime/include').rglob('*')]):
    if p.suffix not in ('.cpp', '.h', '.inc'): continue
    t = p.read_bytes().decode('utf-8'); t0 = t
    c = strip_comments(t); cuts = []
    for m in HOOK.finditer(c):
        # end of the statement: matching ) then an optional ;
        i = m.end(); d = 1
        while d and i < len(c): d += {'(': 1, ')': -1}.get(c[i], 0); i += 1
        e = c.find('\n', i); e = len(c) if e < 0 else e
        a = LIT.search(c, m.end(), i)
        if a and not c.startswith('#define', c.rfind('\n', 0, m.start()) + 1) and new(int(a[2], 16)) is None:
            s = c.rfind('\n', 0, m.start()) + 1
            s = max(s, m.start()) if c[s:m.start()].strip() else s
            cuts.append((s, e, fn.get(int(a[2], 16), '?')))
    out = []; pos = 0
    def sub(text, code):
        global n
        r = []; q = 0
        for m in LIT.finditer(code):
            a = int(m[2], 16)
            if not 0x80004000 <= a < 0x81800000: continue
            b = new(a)
            if b is None:
                left.append((str(p.relative_to(R/'runtime')), m[0], fn.get(a, '?'))); continue
            s, e = m.span(2); h = f'{b:08X}' if m[2].upper() == m[2] else f'{b:08x}'
            r.append(text[q:s] + h); q = e; n += 1
        return ''.join(r) + text[q:]
    for s, e, w in cuts:
        out.append(sub(t[pos:s], c[pos:s]))
        out.append(f'#if 0  // Cubello does not link {w}\n{t[s:e]}\n#endif'); pos = e; off.append((p.name, w))
    out.append(sub(t[pos:], c[pos:]))
    t = ''.join(out)
    if t != t0: p.write_bytes(t.encode('utf-8'))
print(n, 'addresses rewritten;', len(off), 'hooks off;', len(left), 'left')
by = collections.defaultdict(list)
for f, a, w in left: by[f].append(f'{a}:{w[:30]}')
for f, v in by.items(): print(' ', f, sorted(set(v)))
print('hooks off:', collections.Counter(f for f, _ in off).most_common()); print([w for _, w in off if w != '?'])
