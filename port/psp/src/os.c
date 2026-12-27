/* PSP: files, threads, log, buttons, and what is left of SDL. */
#include <stdio.h>
#include <stdlib.h>
#include <malloc.h>
#include "psp.h"
#include <pspsdk.h>
#include <psppower.h>
#include <pspdisplay.h>
#include <pspctrl.h>
PSP_MODULE_INFO("SonicChaos", PSP_MODULE_USER, 1, 5);
PSP_MAIN_THREAD_ATTR(THREAD_ATTR_USER | THREAD_ATTR_VFPU);
PSP_MAIN_THREAD_STACK_SIZE_KB(256);
PSP_HEAP_THRESHOLD_SIZE_KB(1024);               /* left for the stacks of the other threads and the ATRAC library */

/* ---- system */
u32 os_us(void) { return sceKernelGetSystemTimeLow(); }
u64 SDL_GetPerformanceCounter(void) { return (u64)sceKernelGetSystemTimeWide(); }
u64 SDL_GetPerformanceFrequency(void) { return 1000000; }
void os_sleep(u32 us) { sceKernelDelayThread(us); }
void os_exit(void) { sceKernelExitGame(); for (;;) sceKernelDelayThread(1000000); }
void os_print(const char *s) { sceIoWrite(1, s, strlen(s)); }
static SceUID g_sem[2];
void os_locks(void) { g_sem[0] = sceKernelCreateSema("log", 0, 1, 1, 0); g_sem[1] = sceKernelCreateSema("log file", 0, 1, 1, 0); }
void os_lock(int i) { sceKernelWaitSema(g_sem[i], 1, 0); }
void os_unlock(int i) { sceKernelSignalSema(g_sem[i], 1); }
static int run(SceSize n, void *a) { (void)n; pspSdkDisableFPUExceptions(); (*(void (**)(void))a)(); return 0; }
int os_worker(const char *name, void (*f)(void), int prio, u32 stack) {
    SceUID t = sceKernelCreateThread(name, run, prio, (int)stack, THREAD_ATTR_USER | THREAD_ATTR_VFPU, 0); if (t < 0) { host_log("no thread %s: %08x\n", name, (u32)t); return -1; }
    return sceKernelStartThread(t, sizeof f, &f);
}
void os_thread(void (*f)(void)) { os_worker("log", f, 48, 0x4000); }
u32 os_vcount(void) { return sceDisplayGetVcount(); }
void os_vblank(void) { sceDisplayWaitVblankStart(); }
u32 os_memory(void) { return (u32)mallinfo().uordblks / 1024; }

volatile int g_wakes;
static int on_exit_(int a, int b, void *c) { (void)a; (void)b; (void)c; sceKernelExitGame(); return 0; }      /* HOME, "yes" */
static int on_power(int a, int what, void *c) { (void)a; (void)c; if (what & PSP_POWER_CB_RESUME_COMPLETE) { g_wakes++; scePowerSetClockFrequency(333, 333, 166); } return 0; }
static void callbacks(void) {
    sceKernelRegisterExitCallback(sceKernelCreateCallback("exit", on_exit_, 0)); scePowerRegisterCallback(-1, sceKernelCreateCallback("power", on_power, 0)); sceKernelSleepThreadCB();
}

/* ---- files. Names without a drive are in the game's folder: a thread may have no current folder, after sleep mode */
static char g_root[256] = ""; static SceUID g_pack = -1, g_packsem; static Entry *g_ent; static u32 g_nent;
const char *os_full(const char *n, char *b) { if (strchr(n, ':')) return n; snprintf(b, 512, "%s%s", g_root, n); return b; }
static void pack_open(void) { char b[512]; g_pack = sceIoOpen(os_full("data.bin", b), PSP_O_RDONLY, 0); }
int pack_read(u32 at, void *p, u32 n) {
    int k = -1, i; sceKernelWaitSema(g_packsem, 1, 0);
    for (i = 0; i < 100; i++) {                /* back from sleep mode the file has to be opened again, once the card answers */
        if (g_pack >= 0 && sceIoLseek32(g_pack, (int)at, PSP_SEEK_SET) == (int)at && (k = sceIoRead(g_pack, p, n)) >= 0) break;
        if (g_pack >= 0) sceIoClose(g_pack); sceKernelDelayThread(i ? 50000 : 0); pack_open();
    }
    sceKernelSignalSema(g_packsem, 1); return k;
}
const Entry *pack_find(const char *name) {
    u32 h = 2166136261u, lo = 0, hi = g_nent, m; const char *c; for (c = name; *c; c++) h = (h ^ (u8)(*c == '\\' ? '/' : *c >= 'A' && *c <= 'Z' ? *c + 32 : *c)) * 16777619u;
    while (lo < hi) { m = (lo + hi) / 2; if (g_ent[m].hash < h) lo = m + 1; else hi = m; } return lo < g_nent && g_ent[lo].hash == h ? &g_ent[lo] : 0;
}
void os_delete(const char *n) { char b[512]; sceIoRemove(os_full(n, b)); }
void os_rename(const char *a, const char *b) { char x[512], y[512]; sceIoRename(os_full(a, x), os_full(b, y)); }
void os_mkdir(const char *n) { char b[512]; sceIoMkdir(os_full(n, b), 0777); }
int os_exists(const char *n) { char b[512]; SceIoStat s; return sceIoGetstat(os_full(n, b), &s) >= 0; }
void os_append(const char *n, const void *p, u32 k) { char b[512]; SceUID f = sceIoOpen(os_full(n, b), PSP_O_WRONLY | PSP_O_CREAT | PSP_O_APPEND, 0777); if (f >= 0) { sceIoWrite(f, p, k); sceIoClose(f); } }
void *os_load(const char *n, u32 *k) {         /* of the game's files, and the save */
    char b[512]; const Entry *e; u8 *p; SceUID f; int z, r; *k = 0;
    if (!strncmp(n, "cd/", 3)) { if (!(e = pack_find(n))) return 0; while (!(p = (u8 *)malloc(e->size + 1))) if (!video_room(e->size)) return 0; if (pack_read(e->at, p, e->size) != (int)e->size) { free(p); return 0; } p[e->size] = 0; *k = e->size; return p; }
    if ((f = sceIoOpen(os_full(n, b), PSP_O_RDONLY, 0)) < 0) return 0;
    z = sceIoLseek32(f, 0, PSP_SEEK_END); sceIoLseek32(f, 0, PSP_SEEK_SET); p = (u8 *)malloc((u32)z + 1); r = p ? sceIoRead(f, p, (u32)z) : -1; sceIoClose(f); if (r != z) { free(p); return 0; } p[z] = 0; *k = (u32)z; return p;
}
int os_save(const char *n, const void *p, u32 k) {      /* to a new file first: a battery that ends in the middle leaves the old one */
    char b[512], t[512]; int r; SceUID f; snprintf(t, sizeof t, "%s.new", os_full(n, b)); os_full(n, b); scePowerLock(0);
    f = sceIoOpen(t, PSP_O_WRONLY | PSP_O_CREAT | PSP_O_TRUNC, 0777); r = f < 0 ? f : sceIoWrite(f, p, k); if (f >= 0 && sceIoClose(f) < 0) r = -1;
    if (r == (int)k) { sceIoRemove(b); r = sceIoRename(t, b) < 0 ? -1 : r; } scePowerUnlock(0); return r == (int)k;
}
void os_start(const char *self) {
    struct { char magic[4]; u32 n; u32 rest[6]; } h; char *s; pspSdkDisableFPUExceptions();      /* the PC does not stop at 0/0 either */
    snprintf(g_root, sizeof g_root, "%s", self ? self : ""); if ((s = strrchr(g_root, '/'))) s[1] = 0; else g_root[0] = 0;
    scePowerSetClockFrequency(333, 333, 166); os_worker("callbacks", callbacks, 17, 0x1000);
    g_packsem = sceKernelCreateSema("data", 0, 1, 1, 0); pack_open();
    if (pack_read(0, &h, sizeof h) == sizeof h && !memcmp(h.magic, "SCPK", 4) && (g_ent = (Entry *)memalign(64, h.n * sizeof(Entry)))) { if (pack_read(32, g_ent, h.n * sizeof(Entry)) == (int)(h.n * sizeof(Entry))) g_nent = h.n; }
    sceCtrlSetSamplingCycle(0); sceCtrlSetSamplingMode(PSP_CTRL_MODE_ANALOG);
}
int os_data(void) { return g_nent != 0; }
u32 os_free(void) { return (u32)sceKernelTotalFreeMemSize() / 1024; }

/* ---- buttons */
static SceCtrlData g_pad;
#ifdef BENCH                                   /* user/pad.txt, as x360/src/os.cpp: from picture, to picture, pad, buttons of an Xbox (hex), stick x and y. Pad 9: a crash */
static void script(void) {
    static struct { int a, b, i; unsigned k; int x, y; } l[100]; static int n = -1, f; u32 z; int j; char *p;
    static const struct { u16 x; u32 p; } m[] = { { 1, PSP_CTRL_UP }, { 2, PSP_CTRL_DOWN }, { 4, PSP_CTRL_LEFT }, { 8, PSP_CTRL_RIGHT }, { 0x10, PSP_CTRL_START }, { 0x20, PSP_CTRL_SELECT }, { 0x1000, PSP_CTRL_CROSS }, { 0x2000, PSP_CTRL_CIRCLE }, { 0x4000, PSP_CTRL_SQUARE }, { 0x8000, PSP_CTRL_TRIANGLE } };
    if (n < 0) for (n = 0, p = (char *)os_load(USER_ROOT "pad.txt", &z); p && n < 100 && sscanf(p, "%d %d %d %x %d %d", &l[n].a, &l[n].b, &l[n].i, &l[n].k, &l[n].x, &l[n].y) == 6; p = strchr(p, '\n') ? strchr(p, '\n') + 1 : 0) n++;
    for (j = 0; j < n; j++) if (f >= l[j].a && f < l[j].b) { u32 k; if (l[j].i == 9) *(volatile int *)1 = 0; if (l[j].i) continue; for (k = 0; k < sizeof m / sizeof *m; k++) if (l[j].k & m[k].x) g_pad.Buttons |= m[k].p; if (l[j].x || l[j].y) { g_pad.Lx = (u8)((l[j].x + 32768) >> 8); g_pad.Ly = (u8)((32767 - l[j].y) >> 8); } }
    f++;
}
#else
#define script()
#endif
void pads_read(void) { sceCtrlPeekBufferPositive(&g_pad, 1); script(); }      /* once a frame */
u8 SDL_GameControllerGetButton(void *c, int b) {
    static const u32 m[15] = { PSP_CTRL_CROSS, PSP_CTRL_CIRCLE, PSP_CTRL_SQUARE, PSP_CTRL_TRIANGLE, PSP_CTRL_SELECT, 0, PSP_CTRL_START, 0, 0, PSP_CTRL_LTRIGGER, PSP_CTRL_RTRIGGER, PSP_CTRL_UP, PSP_CTRL_DOWN, PSP_CTRL_LEFT, PSP_CTRL_RIGHT };
    (void)c; return b >= 0 && b < 15 && (g_pad.Buttons & m[b]) != 0;
}
s16 SDL_GameControllerGetAxis(void *c, int a) { (void)c; return (s16)(a == 0 ? (g_pad.Lx - 128) * 256 : a == 1 ? (g_pad.Ly - 128) * 256 : 0); }
const u8 *SDL_GetKeyboardState(int *n) { static u8 k[512]; (void)n; return k; }
int SDL_NumJoysticks(void) { return 1; }
void *SDL_GameControllerOpen(int i) { (void)i; return &g_pad; }
void SDL_GameControllerClose(void *c) { (void)c; }

/* ---- the rest of SDL */
static char g_err[100] = "";
void sdl_error(const char *what, u32 code) { snprintf(g_err, sizeof g_err, "%s (%08x)", what, code); }
const char *SDL_GetError(void) { return g_err; }
int SDL_Init(uint32_t f) { (void)f; return 0; }
void SDL_Quit(void) {}
int SDL_SetHint(const char *a, const char *b) { (void)a; (void)b; return 1; }
void *SDL_CreateWindow(const char *t, int x, int y, int w, int h, uint32_t f) { (void)t; (void)x; (void)y; (void)w; (void)h; (void)f; return g_err; }
void SDL_DestroyWindow(void *w) { (void)w; }
uint32_t SDL_GetWindowID(void *w) { (void)w; return 1; }
int SDL_GetWindowDisplayIndex(void *w) { (void)w; return 0; }
int SDL_GetNumVideoDisplays(void) { return 1; }
