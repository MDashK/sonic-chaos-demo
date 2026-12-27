/* Xbox 360: files, threads, log, controllers, and what is left of SDL. */
#include <xtl.h>
#include <stdio.h>
#include <stdlib.h>
#undef min
#undef max
#include "sdl360.h"
extern "C" ULONG DbgPrint(const char *format, ...);

/* ---- system */
static CRITICAL_SECTION g_cs[2]; static LARGE_INTEGER g_freq;
volatile u32 g_vblanks;
u64 SDL_GetPerformanceCounter(void) { LARGE_INTEGER t; QueryPerformanceCounter(&t); return (u64)t.QuadPart; }
u64 SDL_GetPerformanceFrequency(void) { if (!g_freq.QuadPart) QueryPerformanceFrequency(&g_freq); return (u64)g_freq.QuadPart; }
u32 os_us(void) { return (u32)(SDL_GetPerformanceCounter() * 1000000u / SDL_GetPerformanceFrequency()); }
void os_sleep(u32 us) { Sleep(us < 1000 ? 1 : us / 1000); }
void os_exit(void) { XLaunchNewImage(XLAUNCH_KEYWORD_DEFAULT_APP, 0); for (;;) Sleep(1000); }      /* back to the dashboard: to return from main restarts the console */
void os_print(const char *s) { DbgPrint("%s", s); }
void os_locks(void) { InitializeCriticalSection(&g_cs[0]); InitializeCriticalSection(&g_cs[1]); }
void os_lock(int i) { EnterCriticalSection(&g_cs[i]); }
void os_unlock(int i) { LeaveCriticalSection(&g_cs[i]); }
void os_worker(u32 (__stdcall *f)(void *), void *a, u32 stack, int cpu, int prio) {
    HANDLE t = CreateThread(0, stack, (LPTHREAD_START_ROUTINE)f, a, CREATE_SUSPENDED, 0); if (!t) { host_log("no thread: %u\n", (u32)GetLastError()); return; }
    XSetThreadProcessor(t, (DWORD)cpu); SetThreadPriority(t, prio); ResumeThread(t); CloseHandle(t);
}
static u32 __stdcall run(void *f) { ((void (*)(void))f)(); return 0; }
void os_thread(void (*f)(void)) { os_worker(run, (void *)f, 64 * 1024, 5, THREAD_PRIORITY_NORMAL); }
u32 os_vcount(void) { return g_vblanks; }
void os_vblank(void) { u32 v = g_vblanks; int i; for (i = 0; i < 20 && g_vblanks == v; i++) Sleep(1); }
u32 os_memory(void) { MEMORYSTATUS m; memset(&m, 0, sizeof m); m.dwLength = sizeof m; GlobalMemoryStatus(&m); return (u32)((m.dwTotalPhys - m.dwAvailPhys) / 1024); }

/* ---- files */
void os_delete(const char *n) { DeleteFileA(n); }
void os_rename(const char *a, const char *b) { MoveFileA(a, b); }
void os_mkdir(const char *n) { CreateDirectoryA(n, 0); }
int os_exists(const char *n) { return GetFileAttributesA(n) != (DWORD)-1; }
int os_count(const char *pattern) { WIN32_FIND_DATAA d; int n = 0; HANDLE h = FindFirstFileA(pattern, &d); if (h == INVALID_HANDLE_VALUE) return 0; do n += d.cFileName[0] != '.'; while (FindNextFileA(h, &d)); FindClose(h); return n; }
void os_append(const char *name, const void *p, u32 n) {
    DWORD k; HANDLE f = CreateFileA(name, GENERIC_WRITE, FILE_SHARE_READ, 0, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, 0); if (f == INVALID_HANDLE_VALUE) return;
    SetFilePointer(f, 0, 0, FILE_END); WriteFile(f, p, n, &k, 0); CloseHandle(f);
}
void *os_load(const char *name, u32 *n) {
    HANDLE f = CreateFileA(name, GENERIC_READ, FILE_SHARE_READ, 0, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, 0); u8 *p; DWORD k = 0, z; *n = 0; if (f == INVALID_HANDLE_VALUE) return 0;
    z = GetFileSize(f, 0); p = (u8 *)malloc(z + 1); if (p && ((z && !ReadFile(f, p, z, &k, 0)) || k != z)) { free(p); p = 0; } CloseHandle(f);
    if (p) { p[z] = 0; *n = z; } return p;
}
int os_save(const char *name, const void *p, u32 n) {
    DWORD k = 0; HANDLE f = CreateFileA(name, GENERIC_WRITE, 0, 0, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, 0); if (f == INVALID_HANDLE_VALUE) return 0;
    if (n) WriteFile(f, p, n, &k, 0); FlushFileBuffers(f); CloseHandle(f); return k == n;
}

/* ---- a crash leaves in the log where it was: x360/sym.py turns the numbers into names */
static u32 slot(u32 a) { const u32 *p = (const u32 *)(uintptr_t)a; return p[0] ? p[0] : p[1]; }      /* 32 or 64 bits, by compiler */
static LONG WINAPI crash(EXCEPTION_POINTERS *e) {
    const CONTEXT *c = e->ContextRecord; u32 sp = (u32)c->Gpr1, lo = sp & ~0xfffffu, i; char b[400]; int n;
    n = snprintf(b, sizeof b, "CRASH %08x at %08x (%08x) lr %08x from", (u32)e->ExceptionRecord->ExceptionCode, (u32)c->Iar, e->ExceptionRecord->NumberParameters > 1 ? (u32)e->ExceptionRecord->ExceptionInformation[1] : 0, (u32)c->Lr);
    for (i = 0; i < 16; i++) { u32 up = slot(sp); if (up <= sp || up - lo > 0x200000 || (up & 7)) break; n += snprintf(b + n, sizeof b - (size_t)n, " %08x", slot(up - 8)); sp = up; }
    host_log("%s\n", b); return EXCEPTION_CONTINUE_SEARCH;
}
void os_start(void) { XSetThreadProcessor(GetCurrentThread(), 0); SetUnhandledExceptionFilter(crash); }

/* ---- controllers. The first one connected is player 1, the next one takes over Tails when he follows Sonic. The game reads player 2 from the
   keyboard, so his buttons become the keys it expects. */
static XINPUT_GAMEPAD g_pad[4]; static int g_on[4], g_who[2] = { -1, -1 }; static u8 g_keys[512];
#ifdef BENCH                                   /* the emulator does not hand exceptions to the game: the report as if there had been one here */
static __attribute__((noinline)) void fake(void) {
    static CONTEXT c; static EXCEPTION_RECORD x; EXCEPTION_POINTERS e = { &x, &c }; u64 sp, lr; __asm__ volatile("mr %0, 1\n\tmflr %1" : "=r"(sp), "=r"(lr)); x.ExceptionCode = 0xc0000005u; x.NumberParameters = 2; x.ExceptionInformation[1] = 16;
    c.Gpr1 = sp; c.Lr = lr; c.Iar = (u32)(uintptr_t)fake; crash(&e);
}
#endif
#ifdef BENCH                                   /* user\pad.txt, lines "from to pad buttons lx ly": frames since the first picture, XINPUT_ bits in hex: pads for the tests */
static void script(void) {
    static struct { int a, b, i; unsigned k; int x, y; } l[100]; static int n = -1, f; static char *t; u32 z;
    static u32 t0; u32 now = os_us(); extern int g_draws, g_quads, g_made; if (f % 100 == 0) { host_log("picture %d: %u ms, %d draws, %d sprites, %d textures made\n", f, (now - t0) / 1000, g_draws, g_quads, g_made); t0 = now; g_draws = g_quads = g_made = 0; }
    static u32 last; if (f && now - last > 250000) host_log("picture %d came %u ms after the one before\n", f, (now - last) / 1000); last = now;
    if (n < 0) { n = 0; if ((t = (char *)os_load(USER_ROOT "pad.txt", &z))) for (char *p = t; p && n < 100 && sscanf(p, "%d %d %d %x %d %d", &l[n].a, &l[n].b, &l[n].i, &l[n].k, &l[n].x, &l[n].y) == 6; p = strchr(p, '\n') ? strchr(p, '\n') + 1 : 0) n++; }
    for (int j = 0; j < n; j++) if (l[j].i == 9) { if (f == l[j].a) fake(); }                /* pad 9: a crash, to see that it is reported */
    else { g_on[l[j].i] = 1; if (f >= l[j].a && f < l[j].b) { XINPUT_GAMEPAD &g = g_pad[l[j].i]; g.wButtons |= (WORD)l[j].k; g.sThumbLX = (SHORT)l[j].x; g.sThumbLY = (SHORT)l[j].y; } } f++;
}
#else
#define script()
#endif
void pads_read(void) {                         /* once a frame */
    int i, k; XINPUT_STATE s;
    for (i = 0; i < 4; i++) { memset(&s, 0, sizeof s); g_on[i] = XInputGetState((DWORD)i, &s) == ERROR_SUCCESS; g_pad[i] = s.Gamepad; }
    script();
    for (k = 0; k < 2; k++) if (g_who[k] >= 0 && !g_on[g_who[k]]) g_who[k] = -1;
    if (g_who[0] < 0) { g_who[0] = g_who[1]; g_who[1] = -1; }
    for (k = 0; k < 2; k++) for (i = 0; i < 4 && g_who[k] < 0; i++) if (g_on[i] && i != g_who[!k]) g_who[k] = i;
}
static int axis(int player, int a) { int i = g_who[player]; if (i < 0) return 0; return a == 0 ? g_pad[i].sThumbLX : a == 1 ? -(int)g_pad[i].sThumbLY : 0; }
static int button(int player, int b) {
    static const u16 m[15] = { XINPUT_GAMEPAD_A, XINPUT_GAMEPAD_B, XINPUT_GAMEPAD_X, XINPUT_GAMEPAD_Y, XINPUT_GAMEPAD_BACK, 0, XINPUT_GAMEPAD_START, XINPUT_GAMEPAD_LEFT_THUMB, XINPUT_GAMEPAD_RIGHT_THUMB,
        XINPUT_GAMEPAD_LEFT_SHOULDER, XINPUT_GAMEPAD_RIGHT_SHOULDER, XINPUT_GAMEPAD_DPAD_UP, XINPUT_GAMEPAD_DPAD_DOWN, XINPUT_GAMEPAD_DPAD_LEFT, XINPUT_GAMEPAD_DPAD_RIGHT };
    int i = g_who[player]; return i >= 0 && b >= 0 && b < 15 && (g_pad[i].wButtons & m[b]) != 0;
}
u8 SDL_GameControllerGetButton(void *, int b) { return (u8)button(0, b); }
s16 SDL_GameControllerGetAxis(void *, int a) { int v = axis(0, a); return (s16)(v > 32767 ? 32767 : v); }
const u8 *SDL_GetKeyboardState(int *) {
    static const struct { u8 key, button; } k[] = { { 6, 0 }, { 0x19, 1 }, { 7, 2 }, { 9, 3 }, { 0xc, 11 }, { 0xe, 12 }, { 0xd, 13 }, { 0xf, 14 } };
    int x = axis(1, 0), y = axis(1, 1); u32 i;
    for (i = 0; i < 8; i++) g_keys[k[i].key] = (u8)button(1, k[i].button);
    if (abs(x) > 12000 && abs(x) * 2 > abs(y)) g_keys[x < 0 ? 0xd : 0xf] = 1;
    if (abs(y) > 12000 && abs(y) * 2 > abs(x)) g_keys[y < 0 ? 0xc : 0xe] = 1;
    return g_keys;
}
int SDL_NumJoysticks(void) { return 1; }       /* the game only asks when it starts, and a wireless one may still be off */
void *SDL_GameControllerOpen(int) { return g_pad; }
void SDL_GameControllerClose(void *) {}

/* ---- the rest of SDL */
static char g_err[100] = "";
void sdl_error(const char *what, u32 code) { snprintf(g_err, sizeof g_err, "%s (%08x)", what, code); }
const char *SDL_GetError(void) { return g_err; }
int SDL_Init(u32) { return 0; }
void SDL_Quit(void) {}
int SDL_SetHint(const char *, const char *) { return 1; }
void *SDL_CreateWindow(const char *, int, int, int, int, u32) { return g_err; }
void SDL_DestroyWindow(void *) {}
u32 SDL_GetWindowID(void *) { return 1; }
int SDL_GetWindowDisplayIndex(void *) { return 0; }
int SDL_GetNumVideoDisplays(void) { return 1; }
