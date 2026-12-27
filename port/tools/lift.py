"""Static recompiler: "Sonic Chaos.exe" (x86, MSVC Debug build) -> C.

usage: py -3 tools/lift.py "<Sonic Chaos.exe>" gen/

Every reachable function becomes one C function  u64 f_XXXXXX(u32 esp)  that
returns edx:eax and works on a guest stack.  Guest pointers ARE host pointers
(both are 32-bit); only the exe's own data (.rdata/.data) moves, and the .reloc
table says exactly which operands are such addresses.  All guest memory goes
through the M8/M16/M32/MF/MD macros of rt.h.
"""
import sys, os, re, struct, collections
import pefile, capstone
from capstone.x86 import *

EXE, OUT = sys.argv[1], sys.argv[2]
ENTRY = 0x44E1D0                       # SDL_main
B = 0x400000
pe = pefile.PE(EXE, fast_load=True)
pe.parse_data_directories(directories=[pefile.DIRECTORY_ENTRY['IMAGE_DIRECTORY_ENTRY_IMPORT']])
img = bytearray(pe.get_memory_mapped_image())
# The save menu has Sonic with Tails behind him as its choice 0, and code that turns every 0 into a 1 (Sonic alone). Skipped here:
# address: (bytes there, bytes instead). The first choice stays Sonic alone; f_460aa0 in src/native.c does the slots in use.
PATCH = {0x461266: ('7512', 'eb12'), 0x461560: ('7512', 'eb12'), 0x461633: ('751b', 'eb1b'), 0x4617f0: ('7507', 'eb07'), 0x4619c9: ('7507', 'eb07'),
         0x461a3c: ('750f', 'eb0f'), 0x45f879: ('c6440a1100', 'c6440a1101'), 0x460be3: ('c6055078590000', 'c6055078590001')}
for _a, (_o, _n) in PATCH.items():
    _o, _n = bytes.fromhex(_o), bytes.fromhex(_n); assert img[_a - B:_a - B + len(_o)] == _o, hex(_a); img[_a - B:_a - B + len(_n)] = _n
SEC = {s.Name.rstrip(b'\0').decode(): (B + s.VirtualAddress, B + s.VirtualAddress + s.Misc_VirtualSize) for s in pe.sections}
TX0, TX1 = SEC['.text']; RD0 = SEC['.rdata'][0]; DA0, DA1 = SEC['.data']
IMGLO, IMGHI = RD0, SEC['.idata'][0]
imports = {i.address: (i.name or b'#').decode() for d in pe.DIRECTORY_ENTRY_IMPORT for i in d.imports}
relocs = set()
_d = pe.OPTIONAL_HEADER.DATA_DIRECTORY[5]; _p = _d.VirtualAddress; _e = _p + _d.Size
while _p < _e:
    _pg, _sz = struct.unpack_from('<II', img, _p)
    if not _sz: break
    relocs |= {B + _pg + (q & 0xFFF) for q in struct.unpack_from('<%dH' % ((_sz - 8) // 2), img, _p + 8) if q >> 12 == 3}
    _p += _sz
r32 = lambda a: struct.unpack_from('<I', img, a - B)[0]
md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32); md.detail = True

# compiler helpers replaced by native code
DROP = {0x4907C0, 0x490840, 0x490900, 0x491A00}         # RTC stack vars, RTC esp, /GS cookie, RTC uninit
HELP = {0x490920: 'ftol3', 0x490B10: 'dtoul3', 0x490C30: 'ultod3', 0x490D80: 'ftol2'}

# import -> (return, args)  i=32-bit  d=double ; return v/i/q(u64)/d(st0)
SIG = dict(
 fopen='i:ii', fclose='i:i', fread='i:iiii', fwrite='i:iiii', fseek='i:iii', ftell='i:i',
 malloc='i:i', calloc='i:ii', realloc='i:ii', free='v:i', rand='i:', abs='i:i', strlen='i:i',
 strcpy='i:ii', strcat='i:ii', strncpy='i:iii', strrchr='i:ii', strcpy_s='i:iii', strcat_s='i:iii',
 _errno='i:', _invalid_parameter_noinfo='v:', memset='i:iii', memcpy='i:iii', atan2='d:dd', ceil='d:d', floor='d:d', fabs='d:d', exit='v:i',
 __acrt_iob_func='i:i', __stdio_common_vfprintf='i:iiiiii', __stdio_common_vsprintf_s='i:iiiiiii',
 IMG_Load='i:i', IMG_Init='i:i', IMG_Quit='v:',
 Mix_PauseMusic='v:', Mix_Resume='v:i', Mix_Pause='v:i', Mix_HaltChannel='i:i', Mix_VolumeMusic='i:i',
 Mix_PlayMusic='i:ii', Mix_SetMusicPosition='i:d', Mix_HookMusicFinished='v:i', Mix_FreeMusic='v:i',
 Mix_FreeChunk='v:i', Mix_LoadMUS='i:i', Mix_LoadWAV_RW='i:ii', Mix_HaltMusic='i:', Mix_Quit='v:',
 Mix_ResumeMusic='v:', Mix_OpenAudio='i:iiii', Mix_PlayChannelTimed='i:iiii', Mix_ReserveChannels='i:i',
 Mix_AllocateChannels='i:i',
 SDL_CreateTextureFromSurface='i:ii', SDL_Init='i:i', SDL_RenderCopy='i:iiii', SDL_RenderClear='i:i',
 SDL_SetRenderDrawBlendMode='i:ii', SDL_SetRenderDrawColor='i:iiiii', SDL_RenderSetLogicalSize='i:iii',
 SDL_SetRenderTarget='i:ii', SDL_CreateTexture='i:iiiii', SDL_CreateRenderer='i:iii', SDL_SetHint='i:ii',
 SDL_SetWindowFullscreen='i:ii', SDL_RestoreWindow='v:i', SDL_SetWindowSize='v:iii', SDL_GetWindowID='i:i',
 SDL_CreateWindow='i:iiiiii', SDL_GetWindowDisplayIndex='i:i', SDL_GetCurrentDisplayMode='i:ii',
 SDL_GetNumVideoDisplays='i:', SDL_PollEvent='i:i', SDL_GameControllerGetButton='i:ii',
 SDL_GameControllerOpen='i:i', SDL_NumJoysticks='i:', SDL_GetKeyboardState='i:i', SDL_DestroyTexture='v:i',
 SDL_RenderCopyEx='i:iiiidii', SDL_SetTextureBlendMode='i:ii', SDL_SetTextureAlphaMod='i:ii',
 SDL_QueryTexture='i:iiiii', SDL_SetColorKey='i:iii', SDL_FreeSurface='v:i', SDL_MapRGB='i:iiii',
 SDL_RWFromFile='i:ii', SDL_Quit='v:', SDL_GetPerformanceFrequency='q:', SDL_GetPerformanceCounter='q:',
 SDL_DestroyRenderer='v:i', SDL_RenderPresent='v:i', SDL_GameControllerClose='v:i', SDL_DestroyWindow='v:i',
)

MODNAME = {}   # .msvcjmc flag -> file name (the exe's own translation units)
for k, v in {0x5b202d:'beeton',0x5b205d:'chaoscore',0x5b206d:'corkscrew_toggle',0x5b207d:'dropdash',0x5b20ad:'explosion',
 0x5b20bd:'monitor',0x5b20dd:'stunnel_toggle',0x5b20ed:'tree',0x5b20fd:'flower1',0x5b210d:'gamesound',0x5b217d:'hud',
 0x5b214d:'cra_io',0x5b218d:'levelselect',0x5b21a6:'main',0x5b2208:'motospring',0x5b2218:'mototank',0x5b2238:'pathswap_hi',0x5b2248:'pathswap_lo',
 0x5b2258:'platform',0x5b2278:'puff',0x5b2288:'ring',0x5b2298:'score',0x5b22a8:'shield',0x5b22c8:'animal',0x5b22d8:'sparkle',
 0x5b22e8:'rock',0x5b22f8:'sonicandtails',0x5b2308:'saveselect',0x5b2338:'signpost',0x5b2348:'player',0x5b2358:'player_anim',
 0x5b2388:'spikes',0x5b2398:'spring',0x5b23a8:'starpost',0x5b23b8:'startup',0x5b23c8:'stage_ghz',0x5b23e8:'stage_test',
 0x5b23f8:'stage_thz1',0x5b2408:'stage_thz2',0x5b2418:'flower2',0x5b2428:'titlescreen',0x5b2438:'treeswing',
 0x5b2448:'cr_core',0x5b2458:'cr_audio',0x5b2468:'cr_math',0x5b2478:'cr_list',0x5b2488:'cr_draw',0x5b2498:'cr_mem',
 0x5b24a8:'cr_input',0x5b24e8:'cr_image',0x5b24f8:'cr_tilemap',0x5b2518:'cr_video'}.items(): MODNAME[k] = v

def tgt(a):
    while TX0 <= a < TX1 and img[a - B] == 0xE9:
        a = (a + 5 + struct.unpack_from('<i', img, a - B + 1)[0]) & 0xFFFFFFFF
    return a

def import_thunk(a):
    if img[a - B] == 0xFF and img[a - B + 1] == 0x25: return imports.get(r32(a + 2))

class Err(Exception): pass
def mn(x): return x.mnemonic.replace('bnd ', '')
JCC = {'je','jne','jb','jae','jbe','ja','jl','jge','jle','jg','js','jns','jp','jnp','jo','jno'}
CONS = {m: m[1:] for m in JCC}
for c in list(CONS.values()): CONS['set' + c] = c; CONS['cmov' + c] = c
FSET_INT = {'cmp','test','add','sub','and','or','xor','inc','dec','neg','shl','shr','sar','imul','mul','adc','sbb'}
FSET_FP = {'comiss','ucomiss','comisd','ucomisd'}

class Func:
    def __init__(s, a): s.a = a; s.ins = {}; s.tables = {}; s.calls = set(); s.fptrs = set(); s.retn = 0; s.mod = None

def discover(a0):
    f = Func(a0); work = [a0]; prev = {}
    while work:
        a = work.pop(); hist = []
        while a not in f.ins:
            x = next(md.disasm(bytes(img[a - B:a - B + 16]), a), None)
            if x is None or not (TX0 <= a < TX1): raise Err('bad code at %x' % a)
            f.ins[a] = x; m = mn(x); hist.append(x)
            nxt = a + x.size
            for off, sz in ((x.imm_offset, x.imm_size), (x.disp_offset, x.disp_size)):
                if sz == 4 and off and (a + off) in relocs:
                    v = r32(a + off)
                    if TX0 <= v < TX1 and m in ('mov', 'push') and off == x.imm_offset: f.fptrs.add(v)
                    if SEC['.msvcjmc'][0] <= v < SEC['.msvcjmc'][1] and f.mod is None: f.mod = v
            if m == 'ret':
                n = x.operands[0].imm if x.operands else 0
                f.retn = n; break
            if m == 'int3': break
            if m == 'jmp':
                op = x.operands[0]
                if op.type == X86_OP_IMM: a = op.imm & 0xFFFFFFFF; continue
                if op.type == X86_OP_MEM and op.mem.index and op.mem.scale == 4:
                    lim = None
                    for y in reversed(hist[:-1]):
                        if mn(y) == 'cmp' and y.operands[1].type == X86_OP_IMM: lim = y.operands[1].imm; break
                    T = op.mem.disp & 0xFFFFFFFF; n = (lim + 1) if lim is not None else 0
                    # two-level table: movzx r, byte [r2+T8] ; jmp [r*4+T]
                    p = hist[-2]
                    if mn(p) == 'movzx' and p.operands[1].type == X86_OP_MEM and p.operands[1].size == 1 and TX0 <= (p.operands[1].mem.disp & 0xFFFFFFFF) < TX1:
                        t8 = p.operands[1].mem.disp & 0xFFFFFFFF
                        n = max(img[t8 - B:t8 - B + n]) + 1
                        f.tables[p.address] = (t8, lim + 1)
                    ent = [r32(T + 4 * i) for i in range(n)]
                    if not ent or not all(TX0 <= e < TX1 for e in ent): raise Err('jump table at %x' % a)
                    f.tables[a] = ent; work += ent; break
                raise Err('indirect jmp %x' % a)
            if m in JCC: work.append(x.operands[0].imm & 0xFFFFFFFF)
            if m == 'call' and x.operands[0].type == X86_OP_IMM:
                t = tgt(x.operands[0].imm & 0xFFFFFFFF)
                if not (t in DROP or t in HELP or import_thunk(t)): f.calls.add(t)
            a = nxt
    return f

funcs = {}; work = [ENTRY]; fptrs = {}
def is_jmc(t):   # __CheckForDebuggerJustMyCode
    return t == JMC
# the first call of the entry function is the JMC check
f0 = discover(ENTRY)
JMC = tgt([x for a, x in sorted(f0.ins.items()) if x.mnemonic == 'call'][0].operands[0].imm & 0xFFFFFFFF)
DROP.add(JMC)
while work:
    a = work.pop()
    if a in funcs or a in DROP or a in HELP: continue
    f = discover(a); funcs[a] = f; work += list(f.calls)
    for p in f.fptrs:
        t = tgt(p)
        if t in DROP or not (TX0 <= t < TX1) or import_thunk(t): continue
        if img[t - B:t - B + 3] == b'\x55\x8b\xec': fptrs[p] = t; work.append(t)
for a, f in funcs.items(): f.calls -= DROP

REG32 = {X86_REG_EAX:'eax',X86_REG_EBX:'ebx',X86_REG_ECX:'ecx',X86_REG_EDX:'edx',X86_REG_ESI:'esi',X86_REG_EDI:'edi',X86_REG_EBP:'ebp',X86_REG_ESP:'esp'}
REG16 = {X86_REG_AX:'eax',X86_REG_BX:'ebx',X86_REG_CX:'ecx',X86_REG_DX:'edx',X86_REG_SI:'esi',X86_REG_DI:'edi'}
REG8L = {X86_REG_AL:'eax',X86_REG_BL:'ebx',X86_REG_CL:'ecx',X86_REG_DL:'edx'}
REG8H = {X86_REG_AH:'eax',X86_REG_BH:'ebx',X86_REG_CH:'ecx',X86_REG_DH:'edx'}
XMM = {getattr(capstone.x86, 'X86_REG_XMM%d' % i): i for i in range(8)}
textarr = {}

def descvars(f):
    """[(offset, size)] of the locals whose address is taken: /RTCs lists them for _RTC_CheckStackVars"""
    v = []
    for a, x in f.ins.items():
        if x.mnemonic == 'lea' and x.disp_offset and (a + x.disp_offset) in relocs:
            m = x.operands[1].mem; d = m.disp & 0xFFFFFFFF
            if TX0 <= d < TX1 and not m.base and not m.index:
                n, p = r32(d), r32(d + 4)
                if not (0 < n < 200 and TX0 <= p < TX1): raise Err('descriptor %x' % d)
                v += [struct.unpack_from('<ii', img, p + 12 * i - B) for i in range(n)]
    return sorted(set(v))
FPM = {'movss','movsd','addss','subss','mulss','divss','addsd','subsd','mulsd','divsd','sqrtss','sqrtsd','cvtss2sd','cvtsd2ss','cvttss2si','cvttsd2si','comiss','comisd','ucomiss','ucomisd','movlpd','fld','fstp'}
STAT = collections.Counter(); KEPT = []
def frame(f):
    """Locals and arguments of a /Od function that are only used by name become C variables: {offset: (size, type)}, with
    the 0xCC fill of the debug build as their first value. Returns also the parts of the frame that stay in memory."""
    order = sorted(f.ins); I = [f.ins[a] for a in order[:12]]; txt = [(mn(x) + ' ' + x.op_str).strip() for x in I]
    if order[0] != f.a or txt[:2] != ['push ebp', 'mov ebp, esp'] or mn(I[2]) != 'sub' or not txt[2].startswith('sub esp, 0x'): STAT['no frame'] += 1; return None
    N = I[2].operands[1].imm
    if txt[3:6] != ['push ebx', 'push esi', 'push edi'] or mn(I[6]) != 'lea' or I[6].operands[1].mem.base != X86_REG_EBP or I[6].operands[1].mem.disp != -N or txt[7] != 'mov ecx, 0x%x' % (N // 4) or txt[8] != 'mov eax, 0xcccccccc' or mn(I[9]) != 'rep stosd':
        STAT['no fill'] += 1; return None
    dv = descvars(f); acc = collections.defaultdict(set); pesc = False
    for a in order[10:]:
        x = f.ins[a]; m = mn(x)
        for o in x.operands:
            if o.type == X86_OP_MEM and o.mem.index == X86_REG_EBP: STAT['ebp index'] += 1; return None
            if o.type == X86_OP_MEM and o.mem.base == X86_REG_EBP:
                d = o.mem.disp; inv = any(p - 4 <= d < p + n + 4 for p, n in dv)
                if m == 'lea' or o.mem.index:
                    if d >= 0: pesc = True
                    elif not inv: STAT['address outside the list'] += 1; return None
                    continue
                acc[d].add((o.size, ('f' if o.size == 4 else 'd') if m in FPM else 'u'))
            elif o.type == X86_OP_REG and o.reg == X86_REG_EBP and m not in ('push', 'pop', 'leave') and (m, x.op_str) not in (('mov', 'ecx, ebp'), ('mov', 'esp, ebp'), ('cmp', 'ebp, esp'), ('xor', 'eax, ebp'), ('xor', 'ecx, ebp')):
                STAT['ebp used: ' + m + ' ' + x.op_str] += 1; return None
    keep = [(p - 4, p + n + 4) for p, n in dv]; var = {}
    for d, k in acc.items():
        sz = max(q[0] for q in k)
        if d >= 0 and pesc: continue
        clash = len({q[0] for q in k}) > 1 or any(p < d + sz and d < p + n for p, n in dv) or any(e != d and e < d + sz and d < e + max(q[0] for q in j) for e, j in acc.items())
        if clash:
            STAT['kept in memory'] += 1; KEPT.append((f.a, d, sorted(k), any(p < d + sz and d < p + n for p, n in dv)))
            if d < 0: keep.append((d, d + sz))
            continue
        var[d] = (sz, 'u' if sz < 4 else sorted(q[1] for q in k)[0] if len(k) == 1 else 'f')
    STAT['variables'] += len(var); STAT['functions'] += 1; mg = []
    for a, b in sorted(keep):
        if mg and a <= mg[-1][1]: mg[-1][1] = max(b, mg[-1][1])
        else: mg.append([a, b])
    return dict(var=var, fill=[(max(a, -N), min(b, 0)) for a, b in mg], pro=set(order[3:6]) | {order[0]}, stos=order[9])

class Emit:
    def __init__(s, f, fr=None): s.fr = fr; s.f = f; s.xt = {}; s.warn = []; s.used = set()
    def ea(s, x, o):
        m = o.mem; t = []
        d = m.disp & 0xFFFFFFFF
        if x.disp_offset and (x.address + x.disp_offset) in relocs:
            if IMGLO <= d < IMGHI + 0x10: t.append('G(0x%xu)' % d)
            elif x.mnemonic == 'lea' and TX0 <= d < TX1 and not m.base and not m.index: return '0x%xu' % d   # RTC descriptor
            else: raise Err('disp to %x at %x' % (d, x.address))
            d = 0
        if m.base: t.append(REG32[m.base])
        if m.index: t.append(REG32[m.index] + ('*%d' % m.scale if m.scale > 1 else ''))
        if d or not t: t.append('0x%xu' % d)
        return '+'.join(t)
    def slot(s, o):
        if s.fr and o.type == X86_OP_MEM and o.mem.base == X86_REG_EBP and not o.mem.index and o.mem.disp in s.fr['var']:
            d = o.mem.disp; return ('a%d' % d if d >= 0 else 'v%d' % -d), s.fr['var'][d][1]
    def mr(s, x, o, k):          # read memory as k: 'u8' 'u16' 'u32' 'f' 'd'
        v = s.slot(o)
        if v: return v[0] if v[1] == k[0] else 'R_%s%s(%s)' % (v[1], k[0], v[0])
        return 'M%s(%s)' % (k[1:] if k[0] == 'u' else k.upper(), s.ea(x, o))
    def mw(s, x, o, k, val):
        v = s.slot(o); t = {'f': 'float', 'd': 'double'}.get(k, k)
        if v: return '%s=%s;' % (v[0], '(%s)(%s)' % (t, val) if v[1] == k[0] else 'R_%s%s(%s)' % (k[0], v[1], val))
        return 'M%s(%s)=(%s)(%s);' % (k[1:] if k[0] == 'u' else k.upper(), s.ea(x, o), t, val)
    def rd(s, x, o, size=None):
        size = size or o.size
        if o.type == X86_OP_IMM:
            v = o.imm & 0xFFFFFFFF
            if x.imm_offset and x.imm_size == 4 and (x.address + x.imm_offset) in relocs:
                if IMGLO <= v < IMGHI: return 'G(0x%xu)' % v
                return '0x%xu' % v            # code / JMC flag / RTC descriptor: opaque
            return '0x%xu' % (v & {1:0xFF,2:0xFFFF,4:0xFFFFFFFF}[size])
        if o.type == X86_OP_REG:
            r = o.reg
            if r in REG32: return REG32[r]
            if r in REG16: return '(%s&0xffffu)' % REG16[r]
            if r in REG8L: return '(%s&0xffu)' % REG8L[r]
            if r in REG8H: return '((%s>>8)&0xffu)' % REG8H[r]
            raise Err('reg %s at %x' % (x.reg_name(r), x.address))
        if o.type == X86_OP_MEM: return s.mr(x, o, 'u%d' % (size * 8))
    def wr(s, x, o, v, size=None):
        size = size or o.size
        if o.type == X86_OP_REG:
            r = o.reg
            if r in REG32: return '%s=%s;' % (REG32[r], v)
            if r in REG16: return '%s=(%s&0xffff0000u)|((%s)&0xffffu);' % (REG16[r], REG16[r], v)
            if r in REG8L: return '%s=(%s&0xffffff00u)|((%s)&0xffu);' % (REG8L[r], REG8L[r], v)
            if r in REG8H: return '%s=(%s&0xffff00ffu)|(((%s)&0xffu)<<8);' % (REG8H[r], REG8H[r], v)
        if o.type == X86_OP_MEM: return s.mw(x, o, 'u%d' % (size * 8), v)
        raise Err('wr %x' % x.address)
    def xr(s, x, o, t):          # read an SSE scalar operand as t ('f'/'d')
        if o.type == X86_OP_MEM: return s.mr(x, o, t)
        i = XMM[o.reg]
        if s.xt.get(i) not in (t, 'z', None): raise Err('xmm%d type %s read as %s at %x' % (i, s.xt.get(i), t, x.address))
        if s.xt.get(i) is None: s.warn.append('xmm%d untyped at %x' % (i, x.address))
        s.used.add((i, t)); return 'x%d%s' % (i, t)
    def xw(s, o, t): i = XMM[o.reg]; s.xt[i] = t; s.used.add((i, t)); return 'x%d%s' % (i, t)

SN = {1:'s8',2:'s16',4:'s32'}
def cond(c, st, x):
    k, sz = st; S = SN.get(sz)
    if k == 'cmp':
        return {'e':'fa==fb','ne':'fa!=fb','b':'fa<fb','ae':'fa>=fb','be':'fa<=fb','a':'fa>fb','l':'(%s)fa<(%s)fb'%(S,S),'ge':'(%s)fa>=(%s)fb'%(S,S),
                'le':'(%s)fa<=(%s)fb'%(S,S),'g':'(%s)fa>(%s)fb'%(S,S),'s':'(%s)(fa-fb)<0'%S,'ns':'(%s)(fa-fb)>=0'%S}[c]
    if k == 'logic':
        return {'e':'fa==0','ne':'fa!=0','b':'0','ae':'1','be':'fa==0','a':'fa!=0','l':'(%s)fa<0'%S,'ge':'(%s)fa>=0'%S,'le':'(%s)fa<=0'%S,'g':'(%s)fa>0'%S,
                's':'(%s)fa<0'%S,'ns':'(%s)fa>=0'%S,'p':'PAR(fa)','np':'!PAR(fa)'}[c]
    if k == 'res': return {'e':'fa==0','ne':'fa!=0','s':'(%s)fa<0'%S,'ns':'(%s)fa>=0'%S}[c]
    if k == 'mul': return {'o':'fa!=0'}[c]
    if k in ('ff','fd'):
        a, b = (('ffa','ffb') if k == 'ff' else ('fda','fdb')); d = dict(a=a, b=b)
        return {'a':'{a}>{b}','ae':'{a}>={b}','b':'!({a}>={b})','be':'!({a}>{b})','e':'!({a}<{b})&&!({a}>{b})','ne':'({a}<{b})||({a}>{b})','p':'({a}!={a})||({b}!={b})'}[c].format(**d)
    raise Err('cond %s %s at %x' % (c, st, x.address))

def translate(f):
    fr = frame(f); e = Emit(f, fr); I = f.ins; order = sorted(I)
    succ = {}; targets = set()
    for a in order:
        x = I[a]; m = mn(x); n = a + x.size
        if m in ('ret','int3'): succ[a] = []
        elif m == 'jmp':
            succ[a] = f.tables[a] if a in f.tables else [x.operands[0].imm & 0xFFFFFFFF]; targets |= set(succ[a])
        elif m in JCC: t = x.operands[0].imm & 0xFFFFFFFF; succ[a] = [n, t]; targets.add(t)
        else: succ[a] = [n]
    pred = collections.defaultdict(list)
    for a, l in succ.items():
        for t in l: pred[t].append(a)
    # which flag setter feeds each consumer
    def setters(a):
        res = set(); seen = set(); w = list(pred[a])
        while w:
            p = w.pop()
            if p in seen: continue
            seen.add(p); x = I[p]; m = mn(x)
            if m in FSET_INT or m in FSET_FP:
                if m in ('shl','shr','sar') and x.operands[1].type == X86_OP_IMM and (x.operands[1].imm & 31) == 0: pass
                else: res.add(p); continue
            if m == 'call': raise Err('flags across call %x' % a)
            w += pred[p]
        return res
    feeds = {}; need = collections.defaultdict(set)
    for a in order:
        m = mn(I[a])
        if m in CONS or m in ('lahf','adc','sbb'):
            ss = setters(a); feeds[a] = ss
            for q in ss: need[q].add('cf' if m in ('adc','sbb') else CONS.get(m, 'lahf'))
    kind = {}
    for q in need:
        x = I[q]; m = mn(x); sz = x.operands[0].size
        kind[q] = {'cmp':('cmp',sz),'sub':('cmp',sz),'test':('logic',sz),'and':('logic',sz),'or':('logic',sz),'xor':('logic',sz),'mul':('mul',4),
                   'comiss':('ff',0),'ucomiss':('ff',0),'comisd':('fd',0),'ucomisd':('fd',0)}.get(m, ('res',sz))
    out = []; w = out.append; prevx = None; fl = set()
    def L(a): return 'L_%06x' % a
    for idx, a in enumerate(order):
        x = I[a]; m = mn(x); o = x.operands; nf = need.get(a)
        if a in targets: w(L(a) + ':;'); e.xt = {}
        if idx and order[idx-1] + I[order[idx-1]].size != a and a not in targets: raise Err('gap %x' % a)
        def flagab(A, Bv):
            if nf: fl.add('i'); w('fa=%s;fb=%s;' % (A, Bv))
        def flagr(v):
            if nf: fl.add('i'); w('fa=%s;' % v)
        if fr and a in fr['pro']: w('esp-=4;')      # the registers of the caller are its own C variables
        elif fr and a == fr['stos']: w(''.join('memset((void*)(uintptr_t)(ebp-%du),0xCC,%d);' % (-p, q - p) for p, q in fr['fill']) + 'edi=ebp;ecx=0;')
        elif m == 'push':
            if o[0].type == X86_OP_MEM or (o[0].type == X86_OP_REG and o[0].reg == X86_REG_ESP): w('{u32 t=%s;esp-=4;M32(esp)=t;}' % e.rd(x, o[0]))
            else: w('esp-=4;M32(esp)=%s;' % (e.rd(x, o[0], 4)))
        elif m == 'pop': w('%s esp+=4;' % e.wr(x, o[0], 'M32(esp)'))
        elif m == 'mov': w(e.wr(x, o[0], e.rd(x, o[1], o[0].size)))
        elif m in ('movzx','movsx'):
            if a in f.tables:
                t8, n = f.tables[a]; textarr[t8] = max(n, textarr.get(t8, 0))
                w('%s=T_%06x[%s];' % (REG32[o[0].reg], t8, REG32[o[1].mem.base or o[1].mem.index]))
            elif m == 'movzx': w(e.wr(x, o[0], e.rd(x, o[1])))
            else: w(e.wr(x, o[0], '(u32)(s32)(s%d)%s' % (o[1].size * 8, e.rd(x, o[1]))))
        elif m == 'lea': w('%s=%s;' % (REG32[o[0].reg], e.ea(x, o[1])))
        elif m in ('add','sub','and','or','xor','adc','sbb'):
            A = e.rd(x, o[0]); V = e.rd(x, o[1], o[0].size); sz = o[0].size; mask = {1:'&0xffu',2:'&0xffffu',4:''}[sz]
            same = o[0].type == X86_OP_REG and o[1].type == X86_OP_REG and o[0].reg == o[1].reg
            if m == 'xor' and same: w(e.wr(x, o[0], '0u')); flagr('0u')
            elif m in ('adc','sbb'):
                w('{u32 a_=%s,b_=%s,c_=cf;' % (A, V)); w(e.wr(x, o[0], 'a_%sb_%sc_' % (('+','+') if m == 'adc' else ('-','-'))) + '}')
                if nf: raise Err('adc flags %x' % a)
            elif m in ('add','sub') and nf:
                op = '+' if m == 'add' else '-'
                w('{u32 a_=%s,b_=%s,r_=(a_%sb_)%s;' % (A, V, op, mask)); w(e.wr(x, o[0], 'r_'))
                if 'cf' in nf: fl.add('c'); w('cf=%s;' % ('r_<a_' if m == 'add' else 'a_<b_'))
                if nf - {'cf'}:
                    fl.add('i'); w('fa=r_;' if m == 'add' else 'fa=a_;fb=b_;')
                w('}')
            else:
                op = {'add':'+','sub':'-','and':'&','or':'|','xor':'^'}[m]
                if nf: w('{u32 r_=(%s%s%s)%s;%s' % (A, op, V, mask, e.wr(x, o[0], 'r_'))); flagr('r_'); w('}')
                else: w(e.wr(x, o[0], '%s%s%s' % (A, op, V)))
        elif m == 'cmp': flagab(e.rd(x, o[0]), e.rd(x, o[1], o[0].size))
        elif m == 'test': flagr('%s&%s' % (e.rd(x, o[0]), e.rd(x, o[1], o[0].size)))
        elif m in ('inc','dec'):
            w(e.wr(x, o[0], '%s%s1u' % (e.rd(x, o[0]), '+' if m == 'inc' else '-'))); flagr(e.rd(x, o[0]) if nf else '')
        elif m == 'neg':
            if nf and 'cf' in nf: fl.add('c'); w('cf=%s!=0;' % e.rd(x, o[0]))
            w(e.wr(x, o[0], '0u-%s' % e.rd(x, o[0])))
            if nf and nf - {'cf'}: flagr(e.rd(x, o[0]))
        elif m == 'not': w(e.wr(x, o[0], '~%s' % e.rd(x, o[0])))
        elif m in ('shl','shr','sar'):
            c = '1' if len(o) == 1 else (str(o[1].imm & 31) if o[1].type == X86_OP_IMM else '(%s&31)' % REG8L[o[1].reg])
            A = e.rd(x, o[0]); sz = o[0].size
            v = {'shl':'%s<<%s' % (A, c), 'shr':'%s>>%s' % (A, c), 'sar':'(u32)((s32)(%s)%s>>%s)' % (SN[sz], A, c)}[m]
            w(e.wr(x, o[0], v)); flagr(e.rd(x, o[0]) if nf else '')
        elif m == 'imul':
            if len(o) == 1: raise Err('imul1 %x' % a)
            p, q = (o[0], o[1]) if len(o) == 2 else (o[1], o[2])
            if nf: raise Err('imul flags %x' % a)
            w(e.wr(x, o[0], '%s*%s' % (e.rd(x, p), e.rd(x, q, o[0].size))))
        elif m == 'mul':
            w('{u64 r_=(u64)eax*%s;eax=(u32)r_;edx=(u32)(r_>>32);}' % e.rd(x, o[0]))
            if nf: fl.add('i'); w('fa=edx;')
        elif m in ('div','idiv'):
            D = e.rd(x, o[0]); pm = mn(prevx)
            if o[0].size != 4: raise Err('div size %x' % a)
            if m == 'idiv':
                if pm == 'cdq': w('{s32 n_=(s32)eax,d_=(s32)%s;eax=(u32)(n_/d_);edx=(u32)(n_%%d_);}' % D)
                else: w('R_IDIV(%s);' % D)
            else:
                if pm == 'xor' and prevx.op_str == 'edx, edx': w('{u32 n_=eax,d_=%s;eax=n_/d_;edx=n_%%d_;}' % D)
                else: w('R_DIV(%s);' % D)
        elif m == 'cdq': w('edx=(u32)((s32)eax>>31);')
        elif m == 'rep stosd': w('R_stosd(edi,eax,ecx);edi+=ecx*4;ecx=0;')
        elif m == 'rep movsd': w('R_movsd(edi,esi,ecx);edi+=ecx*4;esi+=ecx*4;ecx=0;')
        elif m == 'stosd': w('M32(edi)=eax;edi+=4;')
        elif m in ('stosw',): w('M16(edi)=(u16)eax;edi+=2;')
        elif m in ('stosb',): w('M8(edi)=(u8)eax;edi+=1;')
        elif m in ('movsd','movsw','movsb') and 'es:' in x.op_str:
            n = {'movsd':4,'movsw':2,'movsb':1}[m]; w('M%d(edi)=M%d(esi);edi+=%d;esi+=%d;' % (n*8, n*8, n, n))
        elif m == 'leave': w('esp=ebp;ebp=M32(esp);esp+=4;')
        elif m in ('nop','wait','int3'): pass
        # ---- SSE scalar
        elif m in ('movss','movsd'):
            t = 'f' if m == 'movss' else 'd'
            if o[0].type == X86_OP_MEM: w(e.mw(x, o[0], t, e.xr(x, o[1], t)))
            else: v = e.xr(x, o[1], t); w('%s=%s;' % (e.xw(o[0], t), v))
        elif m == 'movaps':
            i, j = XMM[o[0].reg], XMM[o[1].reg]; t = e.xt.get(j)
            if t not in ('f','d'): raise Err('movaps %x' % a)
            v = e.xr(x, o[1], t); w('%s=%s;' % (e.xw(o[0], t), v))
        elif m == 'movlpd':
            w(e.mw(x, o[0], 'd', e.xr(x, o[1], 'd')))
        elif m in ('addss','subss','mulss','divss','addsd','subsd','mulsd','divsd'):
            t = 'f' if m.endswith('ss') else 'd'; op = {'add':'+','sub':'-','mul':'*','div':'/'}[m[:3]]
            A = e.xr(x, o[0], t); V = e.xr(x, o[1], t); w('%s=%s%s%s;' % (e.xw(o[0], t), A, op, V))
        elif m in ('sqrtss','sqrtsd'):
            t = 'f' if m.endswith('ss') else 'd'; V = e.xr(x, o[1], t); w('%s=R_sqrt%s(%s);' % (e.xw(o[0], t), t, V))
        elif m in ('cvtss2sd','cvtsd2ss'):
            s, t = ('f','d') if m == 'cvtss2sd' else ('d','f'); V = e.xr(x, o[1], s); w('%s=(%s)%s;' % (e.xw(o[0], t), 'double' if t == 'd' else 'float', V))
        elif m in ('cvtsi2ss','cvtsi2sd'):
            t = 'f' if m.endswith('ss') else 'd'; w('%s=(%s)(s32)%s;' % (e.xw(o[0], t), 'double' if t == 'd' else 'float', e.rd(x, o[1])))
        elif m in ('cvttss2si','cvttsd2si'):
            t = 'f' if 'ss2' in m else 'd'; w(e.wr(x, o[0], 'R_%s2i(%s)' % (t, e.xr(x, o[1], t))))
        elif m in ('xorps','xorpd'):
            if o[1].type == X86_OP_REG:
                if o[0].reg != o[1].reg: raise Err('xorps %x' % a)
                i = XMM[o[0].reg]; w('x%df=0.0f;x%dd=0.0;' % (i, i)); e.used |= {(i,'f'),(i,'d')}; e.xt[i] = 'z'
            else:
                c = r32(o[1].mem.disp & 0xFFFFFFFF), r32((o[1].mem.disp & 0xFFFFFFFF) + 4); t = {(0x80000000,0x80000000):'f',(0,0x80000000):'d'}[c]
                if o[1].mem.base or o[1].mem.index: raise Err('xorps idx')
                V = e.xr(x, o[0], t); w('%s=-%s;' % (e.xw(o[0], t), V))
        elif m in FSET_FP:
            t = 'f' if m.endswith('ss') else 'd'
            if nf: fl.add('f' if t == 'f' else 'd'); w('f%sa=%s;f%sb=%s;' % (t, e.xr(x, o[0], t), t, e.xr(x, o[1], t)))
        elif m == 'lahf':
            k = {kind[q][0] for q in feeds[a]}
            if k == {'ff'}: w('eax=(eax&0xffff00ffu)|(R_ah(ffa,ffb)<<8);')
            elif k == {'fd'}: w('eax=(eax&0xffff00ffu)|(R_ah(fda,fdb)<<8);')
            else: raise Err('lahf %x' % a)
        # ---- x87: only float returns
        elif m == 'fld': w('g_st0=%s;' % e.mr(x, o[0], 'f' if o[0].size == 4 else 'd'))
        elif m == 'fstp': w(e.mw(x, o[0], 'f' if o[0].size == 4 else 'd', 'g_st0'))
        elif m in ('fldz',): w('g_st0=0.0;')
        elif m in ('fld1',): w('g_st0=1.0;')
        # ---- control
        elif m in JCC:
            ks = {kind[q] for q in feeds[a]}
            if len(ks) != 1: raise Err('mixed flags %x %s' % (a, ks))
            w('if(%s)goto %s;' % (cond(CONS[m], ks.pop(), x), L(o[0].imm & 0xFFFFFFFF)))
        elif m.startswith('set') or m.startswith('cmov'):
            ks = {kind[q] for q in feeds[a]}
            if len(ks) != 1: raise Err('mixed flags %x' % a)
            c = cond(CONS[m], ks.pop(), x)
            if m.startswith('set'): w(e.wr(x, o[0], '((%s)?1u:0u)' % c))
            else: w('if(%s){%s}' % (c, e.wr(x, o[0], e.rd(x, o[1]))))
        elif m == 'jmp':
            if a in f.tables:
                ent = f.tables[a]; r = REG32[o[0].mem.index]
                w('switch(%s){%sdefault:R_trap(0x%xu);}' % (r, ''.join('case %d:goto %s;' % (i, L(t)) for i, t in enumerate(ent)), a))
            elif order[idx+1:idx+2] != [o[0].imm & 0xFFFFFFFF]: w('goto %s;' % L(o[0].imm & 0xFFFFFFFF))
        elif m == 'ret': w('return ((u64)edx<<32)|eax;')
        elif m == 'call':
            op = o[0]; name = None; e.xt = {}
            if op.type == X86_OP_IMM: t = tgt(op.imm & 0xFFFFFFFF); name = import_thunk(t)
            elif op.type == X86_OP_MEM and not op.mem.base and not op.mem.index and (op.mem.disp & 0xFFFFFFFF) in imports:
                name = imports[op.mem.disp & 0xFFFFFFFF]; t = None
            else: t = None
            if name:
                if name not in SIG: raise Err('import %s' % name)
                rt, args = SIG[name].split(':'); off = 0; al = []
                for c in args:
                    al.append('MD(esp+%d)' % off if c == 'd' else 'M32(esp+%d)' % off); off += 8 if c == 'd' else 4
                usedimp.add(name); cl = 'h_%s(%s)' % (name, ','.join(al))
                w({'v':cl+';','i':'eax=%s;' % cl,'q':'{u64 r_=%s;eax=(u32)r_;edx=(u32)(r_>>32);}' % cl,'d':'g_st0=%s;' % cl}[rt])
            elif t in DROP: pass
            elif t in HELP:
                h = HELP[t]
                if h == 'ftol3': e.used.add((0,'f')); w('{u64 r_=(u64)R_f2l(x0f);eax=(u32)r_;edx=(u32)(r_>>32);}')
                elif h == 'dtoul3': e.used.add((0,'d')); w('{u64 r_=R_d2ul(x0d);eax=(u32)r_;edx=(u32)(r_>>32);}')
                elif h == 'ultod3': e.used.add((0,'d')); w('x0d=(double)(((u64)edx<<32)|ecx);'); e.xt[0] = 'd'
                elif h == 'ftol2': w('{u64 r_=(u64)R_d2l(g_st0);eax=(u32)r_;edx=(u32)(r_>>32);}')
            else:
                fn = 'f_%06x(esp)' % t if t else 'R_icall(%s,esp)' % ('tgt_')
                pre = '' if t else 'u32 tgt_=%s;' % e.rd(x, op)
                rn = funcs[t].retn if t else 0
                w('{%sesp-=4;{u64 r_=%s;eax=(u32)r_;edx=(u32)(r_>>32);}esp+=%d;}' % (pre, fn, 4 + rn))
        else: raise Err('unhandled %s %s at %x' % (m, x.op_str, a))
        prevx = x
    head = ['u64 f_%06x(u32 esp){' % f.a, 'u32 eax=0,ecx=0,edx=0,ebx=0,esi=0,edi=0,ebp=0;']
    if e.used: head.append(''.join('%s x%d%s=0;' % ('float' if t == 'f' else 'double', i, t) for i, t in sorted(e.used)))
    if 'i' in fl: head.append('u32 fa=0,fb=0;')
    if 'c' in fl: head.append('u32 cf=0;')
    if 'f' in fl: head.append('float ffa=0,ffb=0;')
    if 'd' in fl: head.append('double fda=0,fdb=0;')
    head.append('(void)ebx;(void)esi;(void)edi;(void)ebp;')
    if fr:
        T = {'f': ('float', '-107374176.0f', 'MF'), 'd': ('double', 'R_ccd()', 'MD')}
        for d, (sz, t) in sorted(fr['var'].items()):
            ty, init, ac = T.get(t) or ('u%d' % (sz * 8), '0x' + 'cc' * sz, 'M%d' % (sz * 8))
            head.append('%s v%d=%s;' % (ty, -d, init) if d < 0 else '%s a%d=%s(esp+%d);' % (ty, d, ac, d - 4))
    if order[0] != f.a: head.append('goto L_%06x;' % f.a); out.insert(order.index(f.a), 'L_%06x:;' % f.a)
    return head + out + ['}'], e.warn

usedimp = set(); body = {}; errs = []; warns = []
for a in sorted(funcs):
    try: body[a], wn = translate(funcs[a]); warns += ['%x: %s' % (a, q) for q in wn]
    except (Err, KeyError) as ex: errs.append('%x: %s %r' % (a, type(ex).__name__, ex.args))
print('frames', dict(STAT)); print('functions', len(funcs), 'translated', len(body), 'errors', len(errs), 'warnings', len(warns))
for q in errs[:40] + warns[:20]: print('  ', q)

NATIVE = {0x4845a0, 0x487ba0, 0x484a10, 0x484fa0, 0x484cb0, 0x481360, 0x48c800, 0x4586f0, 0x458c40, 0x458490, 0x4589e0, 0x485b20}      # by hand in src/native.c
WRAP = {0x460aa0, 0x4683f0, 0x46a970, 0x469140, 0x469700, 0x46bca0, 0x486be0, 0x440980, 0x481450, 0x481870, 0x466aa0}      # the same, but the original is still used: o_XXXXXX
for a in WRAP: body[a][0] = body[a][0].replace('f_', 'o_', 1)
os.makedirs(OUT, exist_ok=True)
for fn in os.listdir(OUT):
    if re.match(r'(m_|tables|image|funcs).*\.(c|h)$', fn): os.remove(os.path.join(OUT, fn))
with open(os.path.join(OUT, 'funcs.h'), 'w') as h:
    h.write('/* generated by tools/lift.py */\n#pragma once\n#include "rt.h"\n#include "host_protos.h"\n')
    for a in sorted(funcs): h.write('u64 f_%06x(u32 esp);\n' % a)
    for a in sorted(WRAP): h.write('u64 o_%06x(u32 esp);\n' % a)
    for t in sorted(textarr): h.write('extern const u8 T_%06x[%d];\n' % (t, textarr[t]))
mods = collections.defaultdict(list)
for a in sorted(body):
  if a not in NATIVE: mods[funcs[a].mod].append(a)
for mod, l in mods.items():
    name = MODNAME.get(mod, 'obj_%x' % mod if mod else 'misc')
    with open(os.path.join(OUT, 'm_%s.c' % name), 'w') as h:
        h.write('/* generated by tools/lift.py */\n#include "funcs.h"\n')
        for a in l: h.write('\n' + '\n'.join(body[a]) + '\n')
with open(os.path.join(OUT, 'tables.c'), 'w') as h:
    h.write('/* generated by tools/lift.py */\n#include "funcs.h"\n')
    for t, n in sorted(textarr.items()): h.write('const u8 T_%06x[%d]={%s};\n' % (t, n, ','.join(map(str, img[t-B:t-B+n]))))
    fp = sorted((p, t) for p, t in fptrs.items() if t in body)
    h.write('const FnEnt g_fn[]={\n' + ''.join('{0x%xu,f_%06x},\n' % q for q in fp) + '};\nconst u32 g_fn_n=%d;\n' % len(fp))
    dr = [r for r in sorted(relocs) if IMGLO <= r < DA1 and IMGLO <= r32(r) < IMGHI]
    h.write('const u32 g_datarel[]={%s};\nconst u32 g_datarel_n=%d;\n' % (','.join('0x%xu' % r for r in dr) or '0', len(dr)))
raw = img[IMGLO-B:IMGHI-B]; end = len(raw)
while end and raw[end-1] == 0: end -= 1
end = (end + 4) & ~3
with open(os.path.join(OUT, 'image.c'), 'w') as h:
    h.write('/* generated by tools/lift.py: the exe\'s .rdata and .data */\n#include "rt.h"\nRT_ALIGN16 u8 g_img[0x%x]={\n' % (IMGHI - IMGLO))
    for i in range(0, end, 32): h.write(','.join(map(str, raw[i:min(end, i+32)])) + ',\n')
    h.write('};\n')
CT = {'i':'u32','d':'double','v':'void','q':'u64'}
with open(os.path.join(OUT, 'host_protos.h'), 'w') as h:
    h.write('/* generated by tools/lift.py: what the game imports, implemented in src/host.c */\n#pragma once\n#include "rt.h"\n')
    for n in sorted(usedimp):
        r, a = SIG[n].split(':'); h.write('%s h_%s(%s);\n' % (CT[r], n, ','.join(CT[c] for c in a) or 'void'))
print('fptrs', len(fptrs), 'imports used', len(usedimp), 'modules', len(mods), 'image 0x%x..0x%x init 0x%x' % (IMGLO, IMGHI, end))
sys.exit(1 if errs else 0)
