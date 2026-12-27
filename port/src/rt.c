#include "funcs.h"
#include "host.h"

double g_st0;
static RT_ALIGN16 u8 g_stack[1024 * 1024];
static RT_ALIGN16 u8 g_astack[64 * 1024];        /* callbacks from the audio thread */

u64 R_icall(u32 va, u32 esp) {
    static u32 last; u32 lo = 0, hi = g_fn_n;
    u32 l = last;
    if (l < g_fn_n && g_fn[l].va == va) return g_fn[l].fn(esp);
    while (lo < hi) { u32 m = (lo + hi) / 2; if (g_fn[m].va < va) lo = m + 1; else hi = m; }
    if (lo < g_fn_n && g_fn[lo].va == va) { last = lo; return g_fn[lo].fn(esp); }
    R_trap(va); return 0;
}
void R_trap(u32 va) { host_log("TRAP: no code for %08x\n", va); host_fatal(); }

#ifdef CHECK
#include <stdlib.h>
static u8 *g_ok;                              /* one bit per byte of the low 4 GB, committed on demand */
static u8 *okp(u32 a) { static u8 *pg[4096]; u8 **p = &pg[a >> 20]; if (!*p) *p = (u8 *)calloc(1, 1 << 17); return *p + ((a & 0xfffff) >> 3); }
void R_mark(u32 a, u32 n, int v) { for (; n; n--, a++) if (v) *okp(a) |= 1 << (a & 7); else *okp(a) &= ~(1 << (a & 7)); }
void *R_chk(u32 a, u32 n, const char *fn, int line) {
    static struct { const char *f; int l; u32 c; } seen[512]; static int ns; static u8 junk[16]; int i;
    if ((n >= 4 && (a & 3)) || (n == 2 && (a & 1))) {      /* the x86 does not mind; the ARM's float and paired loads crash the app */
        static struct { const char *f; int l; } odd[256]; static int no;
        for (i = 0; i < no; i++) if (odd[i].l == line && odd[i].f == fn) break;
        if (i == no && no < 256) { odd[no].f = fn; odd[no++].l = line; host_log("UNALIGNED %s:%d size %u at %08x\n", fn, line, n, a); }
    }
    if ((*okp(a) >> (a & 7) & 1) && (*okp(a + n - 1) >> ((a + n - 1) & 7) & 1)) return (void *)(uintptr_t)a;
    for (i = 0; i < ns; i++) if (seen[i].l == line && seen[i].f == fn) return junk;
    if (ns < 512) { seen[ns].f = fn; seen[ns++].l = line; } host_log("BAD ACCESS %s:%d size %u at %08x\n", fn, line, n, a); memset(junk, 0, 16); return junk;
}
#else
void R_mark(u32 a, u32 n, int v) { (void)a; (void)n; (void)v; }
#endif
void R_init(void) {
    u32 i;
#ifdef CHECK
    R_mark(G(IMG_BASE), 0x5b0000 - IMG_BASE, 1); R_mark((u32)(uintptr_t)g_stack, sizeof g_stack, 1); R_mark((u32)(uintptr_t)g_astack, sizeof g_astack, 1);
#endif
    for (i = 0; i < g_datarel_n; i++) { u32 p = G(g_datarel[i]); M32(p) = G(M32(p)); }
}
/* a guest function without arguments, called by the host on another thread */
void R_callback(u32 va) { u32 esp = (u32)(uintptr_t)(g_astack + sizeof g_astack - 64); R_icall(va, esp - 4); }

u32 R_main(void) {
    static char name[] = "sonicchaos"; static u32 argv[2];
    u32 esp = (u32)(uintptr_t)(g_stack + sizeof g_stack - 256);
    argv[0] = (u32)(uintptr_t)name;
    M32(esp) = 1; M32(esp + 4) = (u32)(uintptr_t)argv;
    return (u32)f_44e1d0(esp - 4);
}
