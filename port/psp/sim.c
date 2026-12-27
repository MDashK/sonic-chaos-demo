/* What the game costs a real PSP: runs the main thread of sonicchaos.elf (test bench build) and counts the cycles of the Allegrex, with its two caches
   of 16 KB, which PPSSPP leaves out. No GE, no sound: only the game's own processor time. An estimate: MISS is a guess (see psp/sim.sh).
   usage: sim <elf> <folder as ms0:/PSP/GAME/SonicChaos> [first frame to count] [lines] */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <math.h>
#include <elf.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <sys/types.h>
typedef uint32_t u32; typedef uint64_t u64; typedef int32_t s32; typedef int64_t s64; typedef uint16_t u16; typedef uint8_t u8;
#define MISS 60
static u8 *ram, *vram, spad[0x4000]; static u32 r[32], lo, hi, pc; static float f[32]; static int fcc; static u64 cyc; static const char *root;
static void die(const char *w, u32 a) { printf("%s %08x at pc %08x ra %08x\n", w, a, pc, r[31]); fflush(stdout); exit(1); }
static u8 *at(u32 a) {
    a &= 0x3fffffff; if (a >= 0x08800000 && a < 0x0c000000) return ram + (a - 0x08800000); if (a >= 0x04000000 && a < 0x04200000) return vram + (a - 0x04000000); if (a >= 0x10000 && a < 0x14000) return spad + (a - 0x10000);
    die("bad address", a); return 0;
}
/* ---- functions */
typedef struct { char *n; u32 a, z; u64 in, im, dm, c, calls, incl; int depth; } Fun; static Fun *fn; static int nfn; static u16 *of; static u32 t0, t1; static int on;
static int cmpf(const void *a, const void *b) { u32 x = ((Fun *)a)->a, y = ((Fun *)b)->a; return x < y ? -1 : x > y; }
static struct { int f; u32 ret; u64 c; } st[4096]; static int sp_;
/* ---- caches: 2 ways of 128 lines of 64 bytes */
static u32 ic[128][2], dc[128][2]; static u8 dd[128][2];
static inline void ifetch(u32 a, Fun *g) { u32 l = a >> 6, s = l & 127; if (ic[s][0] == l) return; if (ic[s][1] == l) { ic[s][1] = ic[s][0]; ic[s][0] = l; return; } ic[s][1] = ic[s][0]; ic[s][0] = l; cyc += MISS; if (on) { g->im++; g->c += MISS; } }
static inline void dacc(u32 a, int w, Fun *g) {
    u32 l, s; u8 d; if (a & 0x40000000) { cyc += 4; if (on) g->c += 4; return; } if ((a & 0x0fffc000) == 0x10000) return; l = a >> 6; s = l & 127; if (dc[s][0] == l) { dd[s][0] |= w; return; }
    if (dc[s][1] == l) { d = dd[s][1]; dc[s][1] = dc[s][0]; dd[s][1] = dd[s][0]; dc[s][0] = l; dd[s][0] = d | w; return; }
    d = dd[s][1]; dc[s][1] = dc[s][0]; dd[s][1] = dd[s][0]; dc[s][0] = l; dd[s][0] = w; u32 c = MISS + (d ? MISS / 3 : 0); cyc += c; if (on) { g->dm++; g->c += c; }
}
static u32 *callers; static int who = -1;      /* CALLS=function: who calls it */
/* ---- the system */
static struct { u32 a; char n[48]; } sy[512]; static int nsy; static u32 s_flip, s_frame, s_done, s_sent, heap, th_entry, th_arg, th_argn, vcount; static char th_name[32][32]; static u32 th_e[32]; static int nth; static FILE *fd_[64]; static char *str(u32 a) { return (char *)at(a); }
static const char *path(const char *n) { static char b[2][1024]; static int k; k ^= 1; const char *p = strstr(n, "SonicChaos/"); snprintf(b[k], 1024, "%s/%s", root, p ? p + 11 : strstr(n, "SonicChaos") ? "" : n); return b[k]; }
static void sys(const char *n) {
    u32 a = r[4], b = r[5], c = r[6], d = r[7], v = 0;
#define IS(x) !strcmp(n, x)
    if (IS("sceKernelGetSystemTimeLow")) v = (u32)(cyc / 333); else if (IS("sceKernelGetSystemTimeWide")) { u64 t = cyc / 333; v = (u32)t; r[3] = (u32)(t >> 32); }
    else if (IS("sceDisplayGetVcount")) v = vcount; else if (IS("sceDisplayWaitVblankStart")) { vcount++; if (s_flip) *(u32 *)at(s_flip) = *(u32 *)at(s_frame) - 1; }
    else if (IS("sceKernelWaitSema")) { if (s_done) *(u32 *)at(s_done) = *(u32 *)at(s_sent); }
    else if (IS("sceKernelCreateSema")) { static u32 k = 100; v = k++; } else if (IS("sceKernelCreateThread")) { snprintf(th_name[nth], 32, "%s", str(a)); th_e[nth] = b; v = 200 + nth++; }
    else if (IS("sceKernelStartThread")) { if (!strcmp(th_name[a - 200], "user_main")) { th_entry = th_e[a - 200]; th_argn = b; th_arg = c; } } else if (IS("sceKernelGetThreadId")) v = 200;
    else if (IS("sceGeEdramGetAddr")) v = 0x04000000; else if (IS("sceKernelMaxFreeMemSize") || IS("sceKernelTotalFreeMemSize")) v = 0x0bf00000 - heap;
    else if (IS("sceKernelAllocPartitionMemory")) { heap = (heap + 255) & ~255u; v = heap; heap += d; } else if (IS("sceKernelGetBlockHeadAddr")) v = a;
    else if (IS("sceIoOpen")) { const char *m = (b & 0x100) ? "ab" : (b & 2) ? ((b & 0x400) || access(path(str(a)), F_OK) ? "w+b" : "r+b") : "rb"; int k; struct stat s; FILE *q; if (!(b & 2) && (stat(path(str(a)), &s) || S_ISDIR(s.st_mode))) v = 0x80010002; else if (!(q = fopen(path(str(a)), m))) v = 0x80010002; else { for (k = 3; fd_[k]; k++) {} fd_[k] = q; v = (u32)k; } }
    else if (IS("sceIoClose")) { if (a < 64 && fd_[a]) { fclose(fd_[a]); fd_[a] = 0; } } else if (IS("sceIoRead")) { v = a < 64 && fd_[a] ? (u32)fread(at(b), 1, c, fd_[a]) : 0x80010009; }
    else if (IS("sceIoWrite")) { if (a < 3) v = (u32)fwrite(at(b), 1, c, stdout); else v = a < 64 && fd_[a] ? (u32)fwrite(at(b), 1, c, fd_[a]) : 0x80010009; }
    else if (IS("sceIoLseek32")) { if (a >= 64 || !fd_[a]) v = 0x80010009; else { fseek(fd_[a], (s32)b, (int)c); v = (u32)ftell(fd_[a]); } } else if (IS("sceIoLseek")) { if (a >= 64 || !fd_[a]) v = r[3] = 0xffffffff; else { fseek(fd_[a], (s32)c, (int)r[8]); v = (u32)ftell(fd_[a]); r[3] = 0; } }
    else if (IS("sceIoGetstat")) { struct stat s; if (stat(path(str(a)), &s)) v = 0x80010002; else { memset(at(b), 0, 88); *(u32 *)at(b) = S_ISDIR(s.st_mode) ? 0x11ff : 0x21ff; *(u32 *)at(b + 8) = (u32)s.st_size; } }
    else if (IS("sceIoRemove")) remove(path(str(a))); else if (IS("sceIoRename")) { if (rename(path(str(a)), path(str(b)))) v = 0x80010002; } else if (IS("sceIoMkdir")) mkdir(path(str(a)), 0777); else if (IS("sceIoDopen")) { struct stat s; v = stat(path(str(a)), &s) || !S_ISDIR(s.st_mode) ? 0x80010002 : 60; }
    else if (IS("sceCtrlPeekBufferPositive")) { memset(at(a), 0, 16); at(a)[8] = at(a)[9] = 128; v = 1; } else if (IS("sceKernelStdin")) v = 0; else if (IS("sceKernelStdout")) v = 1; else if (IS("sceKernelStderr")) v = 2;
    else if (IS("sceKernelExitGame") || IS("sceKernelSelfStopUnloadModule")) { extern void report(void); report(); exit(0); }
    else if (IS("sceKernelDelayThread")) cyc += (u64)a * 333; else if (IS("sceKernelCreateEventFlag") || IS("sceKernelCreateCallback") || IS("sceKernelCreateLwMutex")) v = IS("sceKernelCreateLwMutex") ? 0 : 300;
    r[2] = v; cyc += 300;
}
static int lines = 40; static u64 c0; static u32 f0, frame0; static u32 s_trace;
void report(void) {
    u64 t = 0, in = 0, im = 0, dm = 0; int i, j; double n = *(u32 *)at(s_frame) - frame0; for (i = 0; i < nfn; i++) { t += fn[i].c; in += fn[i].in; im += fn[i].im; dm += fn[i].dm; }
    printf("%.0f frames: %.2f ms each at 333 MHz: %.0f instructions, %.0f + %.0f misses (code, data)\n%-26s %6s %6s %8s %6s %6s %7s\n", n, t / n / 333e3, in / n, im / n, dm / n, "function", "us", "+all", "instr", "code", "data", "calls");
    for (j = 0; j < lines; j++) { int b = 0; for (i = 1; i < nfn; i++) if (fn[i].c > fn[b].c) b = i; if (!fn[b].c) break; printf("%-26.26s %6.0f %6.0f %8.0f %6.1f %6.1f %7.1f\n", fn[b].n, fn[b].c / n / 333, fn[b].incl / n / 333, fn[b].in / n, fn[b].im / n, fn[b].dm / n, fn[b].calls / n); fn[b].c = 0; }
    if (who >= 0) for (j = 0; j < 12; j++) { int b = 0; for (i = 1; i < nfn; i++) if (callers[i] > callers[b]) b = i; if (!callers[b]) break; printf("  called by %-26s %7.1f\n", fn[b].n, callers[b] / n); callers[b] = 0; }
}
static void run(u32 entry) {
    u32 npc; Fun *g; u32 lastload = 0; pc = entry; npc = pc + 4; r[31] = 0xdead0000;
    for (;;) {
        u32 i, op, rs, rt, rd, sh, a, x, y, nn; s32 im; int ld = 0;
        if (pc == 0xdead0000) return;
        if (pc < t0 || pc >= t1) die("jump to", pc);
        if (of[(pc - t0) >> 2] == 0xffff) { int k; for (k = 0; k < nsy && sy[k].a != pc; k++) {} if (k == nsy) die("stub?", pc); sys(sy[k].n); pc = r[31]; npc = pc + 4; goto ret; }
        g = &fn[of[(pc - t0) >> 2]]; ifetch(pc, g); i = *(u32 *)at(pc); op = i >> 26; rs = i >> 21 & 31; rt = i >> 16 & 31; rd = i >> 11 & 31; sh = i >> 6 & 31; im = (int16_t)i; nn = npc + 4; cyc++; if (on) { g->in++; g->c++; }
        if (lastload && (rs == lastload || (rt == lastload && (op == 0 || op == 4 || op == 5 || op == 20 || op == 21 || op >= 40)))) { cyc++; if (on) g->c++; } lastload = 0;
#define COST(n) do { cyc += (n); if (on) g->c += (n); } while (0)
#define BR(t, likely) do { if (t) nn = npc + ((u32)im << 2); else if (likely) { npc = nn; nn += 4; } COST(1); } while (0)
        switch (op) {
        case 0: x = r[rs]; y = r[rt];
            switch (i & 63) {
            case 0: r[rd] = y << sh; break; case 2: r[rd] = rs & 1 ? (sh ? y >> sh | y << (32 - sh) : y) : y >> sh; break; case 3: r[rd] = (u32)((s32)y >> sh); break; case 4: r[rd] = y << (x & 31); break;
            case 6: r[rd] = sh & 1 ? ((x & 31) ? y >> (x & 31) | y << (32 - (x & 31)) : y) : y >> (x & 31); break; case 7: r[rd] = (u32)((s32)y >> (x & 31)); break;
            case 8: nn = x; COST(1); break; case 9: r[rd] = npc + 4; nn = x; COST(1); break; case 10: if (!y) r[rd] = x; break; case 11: if (y) r[rd] = x; break; case 13: die("break", i); case 15: break;
            case 16: r[rd] = hi; break; case 17: hi = x; break; case 18: r[rd] = lo; break; case 19: lo = x; break; case 22: r[rd] = x ? (u32)__builtin_clz(x) : 32; break; case 23: r[rd] = ~x ? (u32)__builtin_clz(~x) : 32; break;
            case 24: { s64 m = (s64)(s32)x * (s32)y; lo = (u32)m; hi = (u32)((u64)m >> 32); COST(3); break; } case 25: { u64 m = (u64)x * y; lo = (u32)m; hi = (u32)(m >> 32); COST(3); break; }
            case 26: if (y && !(x == 0x80000000 && y == 0xffffffff)) { lo = (u32)((s32)x / (s32)y); hi = (u32)((s32)x % (s32)y); } else { lo = x; hi = 0; } COST(35); break; case 27: if (y) { lo = x / y; hi = x % y; } COST(35); break;
            case 28: { s64 m = (s64)((u64)hi << 32 | lo) + (s64)(s32)x * (s32)y; lo = (u32)m; hi = (u32)((u64)m >> 32); COST(3); break; } case 29: { u64 m = ((u64)hi << 32 | lo) + (u64)x * y; lo = (u32)m; hi = (u32)(m >> 32); COST(3); break; }
            case 32: case 33: r[rd] = x + y; break; case 34: case 35: r[rd] = x - y; break; case 36: r[rd] = x & y; break; case 37: r[rd] = x | y; break; case 38: r[rd] = x ^ y; break; case 39: r[rd] = ~(x | y); break;
            case 42: r[rd] = (s32)x < (s32)y; break; case 43: r[rd] = x < y; break; case 44: r[rd] = (s32)x > (s32)y ? x : y; break; case 45: r[rd] = (s32)x < (s32)y ? x : y; break; default: die("special", i);
            } break;
        case 1: x = r[rs]; if (rt & 16) r[31] = npc + 4; BR(rt & 1 ? (s32)x >= 0 : (s32)x < 0, rt & 2); break;
        case 2: nn = (npc & 0xf0000000) | (i & 0x3ffffff) << 2; COST(1); break; case 3: r[31] = npc + 4; nn = (npc & 0xf0000000) | (i & 0x3ffffff) << 2; COST(1); break;
        case 4: BR(r[rs] == r[rt], 0); break; case 5: BR(r[rs] != r[rt], 0); break; case 6: BR((s32)r[rs] <= 0, 0); break; case 7: BR((s32)r[rs] > 0, 0); break;
        case 20: BR(r[rs] == r[rt], 1); break; case 21: BR(r[rs] != r[rt], 1); break; case 22: BR((s32)r[rs] <= 0, 1); break; case 23: BR((s32)r[rs] > 0, 1); break;
        case 8: case 9: r[rt] = r[rs] + (u32)im; break; case 10: r[rt] = (s32)r[rs] < im; break; case 11: r[rt] = r[rs] < (u32)im; break; case 12: r[rt] = r[rs] & (u16)im; break; case 13: r[rt] = r[rs] | (u16)im; break; case 14: r[rt] = r[rs] ^ (u16)im; break; case 15: r[rt] = i << 16; break;
        case 17:
            if (rs == 0) { memcpy(&r[rt], &f[rd], 4); lastload = rt; } else if (rs == 4) memcpy(&f[rd], &r[rt], 4); else if (rs == 2) r[rt] = 0; else if (rs == 6) {}
            else if (rs == 8) BR((rt & 1) ? fcc : !fcc, rt & 2);
            else if (rs == 16) { float p = f[rd], q = f[rt], o = 0; s32 k; switch (i & 63) { case 0: o = p + q; COST(1); break; case 1: o = p - q; COST(1); break; case 2: o = p * q; COST(1); break; case 3: o = p / q; COST(27); break; case 4: o = sqrtf(p); COST(27); break; case 5: o = fabsf(p); break; case 6: o = p; break; case 7: o = -p; break;
                case 12: case 13: case 14: case 15: case 36: { double e = (i & 63) == 13 ? trunc(p) : (i & 63) == 14 ? ceil(p) : (i & 63) == 15 ? floor(p) : rint(p); k = e >= 2147483647.0 || p != p ? 0x7fffffff : e <= -2147483648.0 ? (s32)0x80000000 : (s32)e; memcpy(&o, &k, 4); break; }
                default: if ((i & 63) < 48) die("fpu", i); { int c = i & 15, un = p != p || q != q; fcc = ((c & 1) && un) || ((c & 2) && !un && p == q) || ((c & 4) && !un && p < q); goto nofd; } } f[sh] = o; nofd:; }
            else if (rs == 20) { s32 k; memcpy(&k, &f[rd], 4); f[sh] = (float)k; } else die("cop1", i); break;
        case 28: if ((i & 63) == 36) r[rt] = 0; else if ((i & 63) == 38) {} else die("special2", i); break;
        case 31: switch (i & 63) { case 0: r[rt] = r[rs] >> sh & (rd == 31 ? 0xffffffffu : (2u << rd) - 1); break; case 4: { u32 m = ((rd - sh == 31) ? 0xffffffffu : (2u << (rd - sh)) - 1) << sh; r[rt] = (r[rt] & ~m) | (r[rs] << sh & m); break; }
            case 32: y = r[rt]; if (sh == 16) r[rd] = (u32)(s32)(int8_t)y; else if (sh == 24) r[rd] = (u32)(s32)(int16_t)y; else if (sh == 2) r[rd] = (y & 0xff00ff) << 8 | (y >> 8 & 0xff00ff); else if (sh == 3) r[rd] = __builtin_bswap32(y); else die("bshfl", i); break; default: die("special3", i); } break;
        case 47: break;                        /* cache */
        case 32: a = r[rs] + (u32)im; dacc(a, 0, g); r[rt] = (u32)(s32)(int8_t)*at(a); lastload = rt; break; case 36: a = r[rs] + (u32)im; dacc(a, 0, g); r[rt] = *at(a); lastload = rt; break;
        case 33: a = r[rs] + (u32)im; if (a & 1) die("unaligned", a); dacc(a, 0, g); r[rt] = (u32)(s32)*(int16_t *)at(a); lastload = rt; break; case 37: a = r[rs] + (u32)im; if (a & 1) die("unaligned", a); dacc(a, 0, g); r[rt] = *(u16 *)at(a); lastload = rt; break;
        case 35: a = r[rs] + (u32)im; if (a & 3) die("unaligned", a); dacc(a, 0, g); r[rt] = *(u32 *)at(a); lastload = rt; break; case 49: a = r[rs] + (u32)im; if (a & 3) die("unaligned", a); dacc(a, 0, g); memcpy(&f[rt], at(a), 4); break;
        case 40: a = r[rs] + (u32)im; dacc(a, 1, g); *at(a) = (u8)r[rt]; break; case 41: a = r[rs] + (u32)im; if (a & 1) die("unaligned", a); dacc(a, 1, g); *(u16 *)at(a) = (u16)r[rt]; break;
        case 43: a = r[rs] + (u32)im; if (a & 3) die("unaligned", a); dacc(a, 1, g); *(u32 *)at(a) = r[rt]; break; case 57: a = r[rs] + (u32)im; if (a & 3) die("unaligned", a); dacc(a, 1, g); memcpy(at(a), &f[rt], 4); break;
        case 34: case 38: case 42: case 46: { u32 w, k; a = r[rs] + (u32)im; dacc(a, op >= 40, g); w = *(u32 *)at(a & ~3u); k = (a & 3) * 8; x = r[rt];
            if (op == 34) r[rt] = (x & (0x00ffffffu >> k)) | w << (24 - k); else if (op == 38) r[rt] = k ? (x & ~(0xffffffffu >> k)) | w >> k : w; else if (op == 42) *(u32 *)at(a & ~3u) = (w & (k == 24 ? 0 : 0xffffff00u << k)) | x >> (24 - k); else *(u32 *)at(a & ~3u) = (w & ((1u << k) - 1)) | x << k; break; }
        default: die("opcode", i);
        }
        r[0] = 0; (void)ld;
        if (nn != npc + 4 && (op == 3 || (op == 0 && (i & 63) == 9))) {      /* a call */
            int k = nn >= t0 && nn < t1 ? of[(nn - t0) >> 2] : 0xffff; if (sp_ < 4095) { st[sp_].f = k; st[sp_].ret = npc + 4; st[sp_].c = cyc; sp_++; if (k != 0xffff) { fn[k].depth++; if (on) { fn[k].calls++; if (k == who) callers[g - fn]++; } } }
        }
        pc = npc; npc = nn;
        if (0) { ret:; }
        while (sp_ && pc == st[sp_ - 1].ret) { sp_--; if (st[sp_].f != 0xffff) { Fun *h = &fn[st[sp_].f]; if (!--h->depth && on) h->incl += cyc - st[sp_].c; } if (!on && *(u32 *)at(s_frame) >= f0) { on = 1; frame0 = *(u32 *)at(s_frame); } }
    }
}
int main(int c, char **v) {
    FILE *q = fopen(v[1], "rb"); static u8 b[16 << 20]; size_t z = fread(b, 1, sizeof b, q); Elf32_Ehdr *e = (Elf32_Ehdr *)b; Elf32_Shdr *s = (Elf32_Shdr *)(b + e->e_shoff); Elf32_Phdr *p = (Elf32_Phdr *)(b + e->e_phoff); int i, k; u32 stub0 = 0, stub1 = 0; (void)z;
    ram = calloc(1, 0x03800000); vram = calloc(1, 0x200000); root = v[2]; f0 = c > 3 ? (u32)atoi(v[3]) : 1400; if (c > 4) lines = atoi(v[4]);
    for (i = 0; i < e->e_phnum; i++) if (p[i].p_type == PT_LOAD) { memcpy(at(p[i].p_vaddr), b + p[i].p_offset, p[i].p_filesz); if (p[i].p_vaddr + p[i].p_memsz > heap) heap = p[i].p_vaddr + p[i].p_memsz; }
    for (i = 0; i < e->e_shnum; i++) { const char *n = (char *)b + s[e->e_shstrndx].sh_offset + s[i].sh_name; if (!strcmp(n, ".init")) t0 = s[i].sh_addr; if (!strcmp(n, ".sceStub.text")) { stub0 = s[i].sh_addr; stub1 = t1 = stub0 + s[i].sh_size; } }
    of = calloc((t1 - t0) / 4 + 1, 2); fn = calloc(20000, sizeof(Fun));
    for (i = 0; i < e->e_shnum; i++) if (s[i].sh_type == SHT_SYMTAB) { Elf32_Sym *y = (Elf32_Sym *)(b + s[i].sh_offset); char *t = (char *)b + s[s[i].sh_link].sh_offset;
        for (k = 0; k < (int)(s[i].sh_size / sizeof *y); k++) { char *n = t + y[k].st_name; u32 a = y[k].st_value;
            if (!strcmp(n, "g_flip")) s_flip = a; if (!strcmp(n, "g_frame")) s_frame = a; if (!strcmp(n, "g_done")) s_done = a; if (!strcmp(n, "g_sent")) s_sent = a;
            if (a >= stub0 && a < stub1 && ELF32_ST_TYPE(y[k].st_info) != STT_SECTION && *n && nsy < 512) { sy[nsy].a = a; snprintf(sy[nsy++].n, 48, "%s", n); }
            else if (a >= t0 && a < stub0 && (ELF32_ST_TYPE(y[k].st_info) == STT_FUNC || !strcmp(n, "_init"))) { fn[nfn].n = n; fn[nfn++].a = a; } } }
    qsort(fn, (size_t)nfn, sizeof *fn, cmpf); for (i = 0; i < nfn; i++) { u32 a, z2 = i + 1 < nfn ? fn[i + 1].a : stub0; for (a = fn[i].a; a < z2; a += 4) of[(a - t0) / 4] = (u16)i; } for (i = (int)((stub0 - t0) / 4); i < (int)((t1 - t0) / 4); i++) of[i] = 0xffff;
    callers = calloc(20000, 4); for (i = 0; i < nfn; i++) if (getenv("CALLS") && !strcmp(fn[i].n, getenv("CALLS"))) who = i;
    heap = (heap + 0xffff) & ~0xffffu; r[29] = 0x0bff0000; strcpy((char *)at(0x0bff8000), "ms0:/PSP/GAME/SonicChaos/EBOOT.PBP"); r[4] = 35; r[5] = 0x0bff8000; r[28] = 0; run(e->e_entry); printf("start done, thread %08x\n", th_entry); fflush(stdout);
    { u32 g0 = r[28]; u8 args[64]; u32 n = th_argn; memcpy(args, at(th_arg), n < 64 ? n : 64); memcpy(at(0x0bff4000), args, 64); r[29] = 0x0bff0000; r[4] = n; r[5] = 0x0bff4000; r[28] = g0; run(th_entry); } report(); return 0;
}
