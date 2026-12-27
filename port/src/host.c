/* What the game imports, on SDL2.  h_* prototypes: gen/host_protos.h */
#include <stdio.h>
#include <stdlib.h>
#include <stdarg.h>
#include <errno.h>
#include "host_protos.h"
#include "host.h"
#include "sdlmin.h"
#include "batch.h"
#include "harness.h"
#include "os.h"
#ifdef __vita__
int _newlib_heap_size_user = 160 * 1024 * 1024;
unsigned int sceUserMainThreadStackSize = 1024 * 1024;
#endif
#define P(x) ((void *)(uintptr_t)(x))
#define S(x) ((char *)(uintptr_t)(x))
#define U(p) ((u32)(uintptr_t)(p))

#ifdef CONSOLE
/* What the log says during play waits in memory and a thread of its own writes it: the card can take longer than a frame. */
static char g_log[8192]; static unsigned g_logn; static int g_logm;
static void log_keep(void) {                   /* the logs of the last three times stay as log1.txt (the newest) to log3.txt */
    static const char *const n[] = { USER_ROOT "log3.txt", USER_ROOT "log2.txt", USER_ROOT "log1.txt", USER_ROOT "log.txt" }; int i;
    os_delete(n[0]); for (i = 1; i < 4; i++) os_rename(n[i], n[i - 1]);
}
static void log_put(const char *b) {
    unsigned n = (unsigned)strlen(b); if (!g_logm) { g_logm = 1; os_locks(); log_keep(); }
    os_lock(0); if (g_logn + n <= sizeof g_log) { memcpy(g_log + g_logn, b, n); g_logn += n; } os_unlock(0);
}
static void log_write(void) {
    static char b[sizeof g_log]; unsigned n; if (!g_logm) return;
    os_lock(1);
    os_lock(0); n = g_logn; memcpy(b, g_log, n); g_logn = 0; os_unlock(0);
    if (n) os_append(USER_ROOT "log.txt", b, n);
    os_unlock(1);
}
static void log_thread(void) { for (;;) { os_sleep(1000000); if (g_logn) log_write(); } }
void host_log(const char *fmt, ...) { char b[400]; va_list ap; va_start(ap, fmt); vsnprintf(b, sizeof b, fmt, ap); va_end(ap); os_print(b); log_put(b); log_write(); }
#else
static FILE *g_logf;
void host_log(const char *fmt, ...) {
    va_list ap;
    if (!g_logf) g_logf = fopen("log.txt", "w");
    if (!g_logf) return;
    va_start(ap, fmt); vfprintf(g_logf, fmt, ap); va_end(ap); fflush(g_logf);
}
#endif
void host_fatal(void) {
#ifdef CONSOLE
    log_write(); os_exit();
#endif
    exit(3);
}
#ifdef __vita__
/* the game's "cd/..." : in the package; the save, next to the log. A file put in ux0:data/sonicchaos/cd/ wins (mods). */
static const char *path(u32 a) {
    static char b[4][320]; static int n; char *q = b[n++ & 3]; SceIoStat st;
    snprintf(q, 320, USER_ROOT "%s", S(a));
    if (strcmp(S(a), "cd/save.scs") && sceIoGetstat(q, &st) < 0) snprintf(q, 320, "app0:%s", S(a));
    return q;
}
static void first_run(void) {
    FILE *f, *g; static char b[4096]; size_t n;
    sceIoMkdir("ux0:data", 0777); sceIoMkdir("ux0:data/sonicchaos", 0777); sceIoMkdir(USER_ROOT "cd", 0777);
    if ((f = fopen(USER_ROOT "cd/save.scs", "rb"))) { fclose(f); return; }
    f = fopen("app0:cd/save.scs", "rb"); g = fopen(USER_ROOT "cd/save.scs", "wb");
    if (f && g) while ((n = fread(b, 1, sizeof b, f)) > 0) fwrite(b, 1, n, g);
    if (f) fclose(f);
    if (g) fclose(g);
}
#elif defined(_XBOX)                            /* the same: next to default.xex, and the save in user\\, which a new version of the game does not touch */
static int g_mods;                             /* there is more than the save in user\\cd: only then is it worth asking for every file */
static const char *path(u32 a) {
    static char b[4][320]; static int n; char *q = b[n++ & 3], *c;
    snprintf(q, 320, USER_ROOT "%s", S(a)); for (c = q; *c; c++) if (*c == '/') *c = '\\';
    if (strcmp(S(a), "cd/save.scs") && !(g_mods && os_exists(q))) { snprintf(q, 320, "game:\\%s", S(a)); for (c = q; *c; c++) if (*c == '/') *c = '\\'; }
    return q;
}
static void first_run(void) {
    void *p; u32 n; os_mkdir("game:\\user"); os_mkdir("game:\\user\\cd"); g_mods = os_count("game:\\user\\cd\\*") > os_exists(USER_ROOT "cd\\save.scs"); if (os_exists(USER_ROOT "cd\\save.scs")) return;
    if ((p = os_load("game:\\cd\\save.scs", &n))) { os_save(USER_ROOT "cd\\save.scs", p, n); free(p); }
}
#elif defined(__PSP__)                         /* the game's files are all in data.bin (os_load); the save is in user/, which a new version of the game does not touch */
#define path(a) (strcmp(S(a), "cd/save.scs") ? S(a) : USER_ROOT "cd/save.scs")
static void first_run(void) {
    void *p; u32 n; os_mkdir("user"); os_mkdir("user/cd"); if (os_exists(USER_ROOT "cd/save.scs")) return;
    if ((p = os_load("cd/save.scs", &n))) { os_save(USER_ROOT "cd/save.scs", p, n); free(p); }
}
#else
#define path(a) S(a)
#endif
#ifndef CONSOLE
static void prof_end(void);
#endif
void hz_exit(void) {
#ifdef CONSOLE
    log_write(); os_exit();
#else
    if (getenv("SC_PROF")) prof_end();
#endif
    exit(0);
}

#ifdef CONSOLE
static u32 t_snd, t_io;                        /* us in the current frame */
#define SOUND(x) u32 t_ = os_us(); x; t_snd += os_us() - t_
#define FILES(x) u32 t_ = os_us(); x; t_io += os_us() - t_
#else
#define SOUND(x) x
#define FILES(x) x
#endif
/* Every texture, sound and music the game holds. One it already freed is never handed to SDL: on Windows that was refused or
   passed unseen, here it is a crash now and then. A slot is one word and only the main thread writes, so the end-of-music
   function, on the audio thread, may ask too. */
#define NLIVE 4096
static volatile u32 g_live[NLIVE];
#define LIVE_AT(h) (((h) * 2654435761u) >> 20)
static u32 live_add(void *p) { u32 h = U(p), i; if (h) { for (i = LIVE_AT(h); g_live[i] > 1; i = (i + 1) % NLIVE) {} g_live[i] = h; } return h; }
static int live_find(u32 h) { u32 i = LIVE_AT(h), n; for (n = 0; n < NLIVE && g_live[i]; n++, i = (i + 1) % NLIVE) if (g_live[i] == h) return (int)i; return -1; }
#ifdef CHECK
static void who(void);
#else
#define who()
#endif
static int dead(u32 h, const char *what) { static int n; if (h && live_find(h) >= 0) return 0; if (h && n < 40) { n++; host_log("%s: already freed, %08x\n", what, h); who(); } return 1; }
static int live_del(u32 h, const char *what) { if (dead(h, what)) return 0; g_live[live_find(h)] = 1; return 1; }

/* ---- C library */
#ifdef OWN_SDL
typedef struct { u8 *p; u32 n, at, room; int out; char name[320]; } File;
static void *load(const char *n, long *k) { u32 c = 0; void *p = os_load(n, &c); *k = (long)c; return p; }
u32 h_fopen(u32 n, u32 m) {
    File *f = (File *)calloc(1, sizeof(File)); FILES(snprintf(f->name, sizeof f->name, "%s", path(n)); f->out = *S(m) == 'w'; if (!f->out) f->p = (u8 *)os_load(f->name, &f->n));
    if (!f->out && !f->p) { host_log("fopen failed: %s\n", S(n)); free(f); return 0; } return U(f);
}
u32 h_fclose(u32 h) { File *f = (File *)P(h); if (!f) return 0; if (f->out && !os_save(f->name, f->p, f->n)) host_log("not saved: %s\n", f->name); free(f->p); free(f); return 0; }
u32 h_fread(u32 p, u32 s, u32 n, u32 h) { File *f = (File *)P(h); u32 k = s * n; if (!s) return 0; if (k > f->n - f->at) k = f->n - f->at; memcpy(P(p), f->p + f->at, k); f->at += k; return k / s; }
u32 h_fwrite(u32 p, u32 s, u32 n, u32 h) {
    File *f = (File *)P(h); u32 k = s * n; if (f->at + k > f->room) f->p = (u8 *)realloc(f->p, f->room = (f->at + k) * 2 + 256);
    memcpy(f->p + f->at, P(p), k); f->at += k; if (f->at > f->n) f->n = f->at; return n;
}
u32 h_fseek(u32 h, u32 o, u32 w) { File *f = (File *)P(h); s32 a = (s32)o + (w == 1 ? (s32)f->at : w == 2 ? (s32)f->n : 0); if (a < 0 || a > (s32)f->n) return (u32)-1; f->at = (u32)a; return 0; }
u32 h_ftell(u32 h) { return ((File *)P(h))->at; }
#else
static void *load(const char *n, long *k) {
    FILE *f = fopen(n, "rb"); void *b = 0; *k = 0;
    if (f) { fseek(f, 0, SEEK_END); *k = ftell(f); fseek(f, 0, SEEK_SET); if (*k > 0 && (b = malloc((size_t)*k)) && fread(b, 1, (size_t)*k, f) != (size_t)*k) { free(b); b = 0; } fclose(f); }
    return b;
}
u32 h_fopen(u32 n, u32 m) { FILE *f; FILES(f = fopen(path(n), S(m))); if (!f) host_log("fopen failed: %s\n", S(n)); return U(f); }
u32 h_fclose(u32 f) { return f ? (u32)fclose(P(f)) : 0; }
u32 h_fread(u32 p, u32 s, u32 n, u32 f) { u32 r; FILES(r = (u32)fread(P(p), s, n, P(f))); return r; }
u32 h_fwrite(u32 p, u32 s, u32 n, u32 f) { return (u32)fwrite(P(p), s, n, P(f)); }
u32 h_fseek(u32 f, u32 o, u32 w) { return (u32)fseek(P(f), (long)(s32)o, (int)w); }
u32 h_ftell(u32 f) { return (u32)ftell(P(f)); }
#endif
/* The exe was built against the debug CRT and reads memory it never wrote (Beeton's hover counter...): same fill
   bytes as that heap, so it finds the same values. 0xCD new, 0xDD freed, 0xFD guards on both sides.

   A block keeps its capacity: the game writes past the end of its object lists, which corrupts the heap and
   crashes the original now and then. Here it lands in memory that still belongs to the list:
   - 0x450c70 (motospring) fills in entry n before adding it: covered by SLACK;
   - 0x481450 (list add) returns an index from before it shrank the list; losing rings (0x46a620) writes there.
   FRONT: "no save" in the menu (0x461ec0) is slot -1 of the save list, 0x88 bytes before it: zeros there, except the level of the
   save, NOLEVEL: the menu has already loaded the first level, and with 0 to 6 it threw it away and loaded one more. */
#define FRONT 0x90
#define NOLEVEL (FRONT + 0x20 - 0x88 + 0x15)
#define SLACK 128
typedef struct { u8 front[FRONT]; u32 cap, prev, file, line, size, use, req; u8 gap[4]; } Blk;
static u32 blk_init(Blk *b, u32 n) { b->size = n; b->use = 1; memset(b->gap, 0xFD, 4); memset((u8 *)(b + 1) + n, 0xFD, 4); return U(b + 1); }
static Blk *blk_new(u32 cap) {
    Blk *b = (Blk *)malloc(sizeof(Blk) + cap + 4);
#ifdef __PSP__
    while (!b && video_room(cap)) b = (Blk *)malloc(sizeof(Blk) + cap + 4);
#endif
    if (!b) { host_log("malloc %u failed\n", cap); return 0; }
    b->cap = cap; memset(b->front, 0, FRONT); b->front[NOLEVEL] = 0xff; R_mark(U(b->front), FRONT, 1); memset(b + 1, 0xCD, cap); R_mark(U(b + 1), cap + 4, 1); return b;
}
#ifdef CHECK
#define blk_free(b) ((void)(b))                /* never reused: an old pointer to it is always seen */
#else
#define blk_free(b) free(b)
#endif
u32 h_malloc(u32 n) { Blk *b = blk_new(n + SLACK); return b ? blk_init(b, n) : 0; }
/* 0x487340 (.cra loader) asks for "address of the name + length" bytes for a path, instead of the two lengths: some MB
   wasted on the PC, 2 GB where the heap is at 0x81000000. Nothing in the game needs a block this big. */
u32 h_calloc(u32 c, u32 s) { u32 p; if (s == 1 && c > 0x100000) c = 1024; p = h_malloc(c * s); if (p) memset(P(p), 0, c * s); return p; }
void h_free(u32 p) {
    Blk *b; if (!p) return; b = (Blk *)P(p) - 1;
    if (b->use != 1) { host_log("free of a bad block %08x\n", p); return; }
    R_mark(p, b->cap + 4, 0); R_mark(U(b->front), FRONT, 0); memset(b, 0xDD, sizeof(Blk) + b->size + 4); blk_free(b);
}
u32 h_realloc(u32 p, u32 n) {
    Blk *b, *q; u32 old; if (!p) return h_malloc(n); if (!n) { h_free(p); return 0; }
    b = (Blk *)P(p) - 1; old = b->size;
    if (n > b->cap) {
        q = blk_new(n + n / 2 + SLACK); if (!q) return 0;
        memcpy(q + 1, b + 1, old); h_free(p); b = q;
    }
    if (n > old) memset((u8 *)(b + 1) + old, 0xCD, n - old);
    return blk_init(b, n);
}
static u32 g_seed = 1;
u32 h_rand(void) { g_seed = g_seed * 214013u + 2531011u; return (g_seed >> 16) & 0x7fff; }        /* MSVC's */
u32 h_abs(u32 v) { return (s32)v < 0 ? 0u - v : v; }
u32 h_strlen(u32 s) { return (u32)strlen(S(s)); }
u32 h_strcpy(u32 d, u32 s) { strcpy(S(d), S(s)); return d; }
u32 h_strcat(u32 d, u32 s) { strcat(S(d), S(s)); return d; }
u32 h_strncpy(u32 d, u32 s, u32 n) { strncpy(S(d), S(s), n); return d; }
u32 h_strrchr(u32 s, u32 c) { return U(strrchr(S(s), (int)c)); }
u32 h_strcpy_s(u32 d, u32 n, u32 s) { if (strlen(S(s)) + 1 > n) { host_log("strcpy_s overflow\n"); return 34; } strcpy(S(d), S(s)); return 0; }
u32 h_strcat_s(u32 d, u32 n, u32 s) { if (strlen(S(d)) + strlen(S(s)) + 1 > n) { host_log("strcat_s overflow\n"); return 34; } strcat(S(d), S(s)); return 0; }
u32 h_memset(u32 d, u32 v, u32 n) { memset(P(d), (int)v, n); return d; }
u32 h_memcpy(u32 d, u32 s, u32 n) { memcpy(P(d), P(s), n); return d; }
u32 h__errno(void) { return U(&errno); }
void h__invalid_parameter_noinfo(void) { host_log("CRT: invalid parameter\n"); }
double h_atan2(double a, double b) { return atan2(a, b); }
double h_ceil(double a) { return ceil(a); }
double h_floor(double a) { return floor(a); }
double h_fabs(double a) { return fabs(a); }
#ifdef OWN_SDL
void h_exit(u32 c) { hz_exit(); }
#else
void h_exit(u32 c) { exit((int)c); }
#endif
u32 h___acrt_iob_func(u32 i) { return i; }
u32 h___stdio_common_vfprintf(u32 lo, u32 hi, u32 f, u32 fmt, u32 loc, u32 ap) { (void)lo; (void)hi; (void)f; (void)loc; (void)ap; (void)fmt; return 0; }   /* debug prints */

/* ---- video */
static void *g_ren;
#ifdef CONSOLE
#define nodraw 0
#else
static int nodraw;                            /* SC_NODRAW: logic only, for the memory checks */
#endif
u32 h_SDL_Init(u32 f) {
#ifdef __vita__
    static int once; if (!once) { once = 1; scePowerSetArmClockFrequency(444); scePowerSetBusClockFrequency(222); scePowerSetGpuClockFrequency(222); scePowerSetGpuXbarClockFrequency(166); }
    f = 0x7230 & ~0x1000u;                    /* no haptic */
#endif
    hz_init();
#ifndef CONSOLE
    nodraw = getenv("SC_NODRAW") != 0;
#endif
    { int r = SDL_Init(f); if (r) host_log("SDL_Init(%x): %s\n", f, SDL_GetError()); return (u32)r; }
}
void h_SDL_Quit(void) { SDL_Quit(); }
u32 h_SDL_SetHint(u32 a, u32 b) { return (u32)SDL_SetHint(S(a), S(b)); }
u32 h_SDL_CreateWindow(u32 t, u32 x, u32 y, u32 w, u32 h, u32 f) {
    void *p;
#ifdef __vita__
    w = 960; h = 544; f = 0;
#endif
    p = SDL_CreateWindow(S(t), (int)x, (int)y, (int)w, (int)h, f); if (!p) host_log("CreateWindow: %s\n", SDL_GetError()); return U(p);
}
void h_SDL_DestroyWindow(u32 w) { SDL_DestroyWindow(P(w)); }
u32 h_SDL_GetWindowID(u32 w) { return SDL_GetWindowID(P(w)); }
u32 h_SDL_GetWindowDisplayIndex(u32 w) { return (u32)SDL_GetWindowDisplayIndex(P(w)); }
u32 h_SDL_GetNumVideoDisplays(void) { return (u32)SDL_GetNumVideoDisplays(); }
#ifdef OWN_SDL                                  /* numbers in the game's memory: not to be written by SDL */
u32 h_SDL_GetCurrentDisplayMode(u32 i, u32 m) { M32(m) = 0x16362004u; M32(m + 4) = 1280; M32(m + 8) = 720; M32(m + 12) = 60; M32(m + 16) = 0; return 0; }
u32 h_SDL_QueryTexture(u32 t, u32 f, u32 a, u32 w, u32 h) { int x, y; if (dead(t, "QueryTexture")) return (u32)-1; SDL_QueryTexture(P(t), 0, 0, &x, &y); if (w) M32(w) = (u32)x; if (h) M32(h) = (u32)y; return 0; }
u32 h_SDL_PollEvent(u32 e) { return 0; }
u32 h_SDL_RenderCopyEx(u32 r, u32 t, u32 s, u32 d, double a, u32 c, u32 f) {
    int i, v[4], w[4], o[2]; if (!t || !s) return 0; for (i = 0; i < 4; i++) { v[i] = (int)(u32)M32(s + i * 4); w[i] = (int)(u32)M32(d + i * 4); if (c && i < 2) o[i] = (int)(u32)M32(c + i * 4); }
    host_draw(t, v, w, (Angle)a, c ? o : 0, f); return 0;
}
#else
u32 h_SDL_GetCurrentDisplayMode(u32 i, u32 m) { return (u32)SDL_GetCurrentDisplayMode((int)i, P(m)); }
#endif
#ifdef CONSOLE
u32 h_SDL_SetWindowFullscreen(u32 w, u32 f) { return 0; }
void h_SDL_RestoreWindow(u32 w) {}
void h_SDL_SetWindowSize(u32 w, u32 x, u32 y) {}
#else
u32 h_SDL_SetWindowFullscreen(u32 w, u32 f) { return (u32)SDL_SetWindowFullscreen(P(w), f); }
void h_SDL_RestoreWindow(u32 w) { SDL_RestoreWindow(P(w)); }
void h_SDL_SetWindowSize(u32 w, u32 x, u32 y) { SDL_SetWindowSize(P(w), (int)x, (int)y); }
#endif
int host_tw = 0x7fffffff; static int g_tw, g_th;      /* size of the current render target; 0: the screen */
#ifdef __vita__
/* 424x240 on 960x544 is x2.26: enlarged x2 with hard pixels, and the rest with a linear filter */
static void *g_x2;
u32 h_SDL_CreateRenderer(u32 w, u32 i, u32 f) {
    SDL_SetHint("SDL_RENDER_DRIVER", "VITA gxm");
    SDL_SetHint("SDL_RENDER_BATCHING", hz_batch() ? "1" : "0");   /* naming the driver turns it off, and then every call is a GPU scene of its own: 25 a frame */
    g_ren = SDL_CreateRenderer(P(w), -1, f); if (!g_ren) { host_log("CreateRenderer: %s\n", SDL_GetError()); return 0; }
    g_x2 = SDL_CreateTexture(g_ren, 0x16462004, 2, 848, 480); if (g_x2) SDL_SetTextureScaleMode(g_x2, 1);
    return U(g_ren);
}
u32 h_SDL_RenderSetLogicalSize(u32 r, u32 w, u32 h) { return 0; }
u32 h_SDL_RenderCopy(u32 r, u32 t, u32 s, u32 d) {
    batch_flush(P(r));
    if (g_tw || s || d || !g_x2) return (u32)SDL_RenderCopy(P(r), P(t), P(s), P(d));
    SDL_SetRenderTarget(P(r), g_x2); SDL_RenderCopy(P(r), P(t), 0, 0); SDL_SetRenderTarget(P(r), 0); return (u32)SDL_RenderCopy(P(r), g_x2, 0, 0);
}
#else
u32 h_SDL_RenderSetLogicalSize(u32 r, u32 w, u32 h) { return (u32)SDL_RenderSetLogicalSize(P(r), (int)w, (int)h); }
u32 h_SDL_RenderCopy(u32 r, u32 t, u32 s, u32 d) { if (nodraw) return 0; batch_flush(P(r)); return (u32)SDL_RenderCopy(P(r), P(t), (SDL_Rect *)P(s), (SDL_Rect *)P(d)); }      /* s and d are always 0 */
u32 h_SDL_CreateRenderer(u32 w, u32 i, u32 f) {
    g_ren = SDL_CreateRenderer(P(w), (int)i, hz_on ? 1 | 8 : f); if (!g_ren) host_log("CreateRenderer: %s\n", SDL_GetError()); return U(g_ren);
}
#endif
void h_SDL_DestroyRenderer(u32 r) { SDL_DestroyRenderer(P(r)); }
#ifdef CONSOLE
/* a line in the log every 30 s, for the tests on the console: what the frames cost and how often the screen had to show one
   twice; then the slowest ones, with the time in the picture, sounds and files, and where the player was */
#define now_us os_us
#define SLOW 6
#ifndef __PSP__
static u32 os_waited;
#endif
static u32 pf_t0, pf_n, pf_sum, pf_sdl, pf_sdl0, pf_rep, pf_shown, pf_kn;
static struct { u32 t, us, sdl, snd, io; s32 x, y; } pf_k[SLOW];
static void perf_begin(void) { pf_t0 = now_us(); pf_sdl0 = pf_sdl; t_snd = t_io = os_waited = 0; }
static void perf_end(void) {
    u32 d = now_us() - pf_t0 - os_waited, i, m = 0; pf_sum += d; if (d < 12000 || t_io > 50000) return;      /* not the loads */
    if (pf_kn < SLOW) m = pf_kn++; else { for (i = 1; i < SLOW; i++) if (pf_k[i].us < pf_k[m].us) m = i; if (pf_k[m].us >= d) return; }
    pf_k[m].t = now_us() / 1000; pf_k[m].us = d; pf_k[m].sdl = pf_sdl - pf_sdl0; pf_k[m].snd = t_snd; pf_k[m].io = t_io; pf_k[m].x = (s32)MF(G(0x597cccu)); pf_k[m].y = (s32)MF(G(0x597cd0u));
}
static void flush(void *r) { u32 t = now_us(); batch_flush(r); pf_sdl += now_us() - t; }
static void perf_shown(void) {
    u32 i; char b[200]; ++pf_n;
    if (pf_n % 300 == 0) {                     /* every 5 s, where he is: what is left to tell of a crash */
        u32 p = G(0x597cc0u); snprintf(b, sizeof b, "%us act %d player %d,%d speed %d %d state %u/%u picture %u rings %u\n", now_us() / 1000000, M32(G(0x5af960u)) == M32(G(0x597640u)) ? 1 : M32(G(0x5af960u)) == M32(G(0x597600u)) ? 2 : 0, (s32)MF(p + 0xc), (s32)MF(p + 0x10), (s32)MF(p + 0x14), (s32)MF(p + 0x18), (u32)M16(p + 0x7c90), (u32)M16(p + 0x7c92), (u32)M16(p + 0x7c5c), (u32)M32(G(0x596f80u))); log_put(b);
        if (M8(G(0x59786cu)) == 1) { p += 0x7d90; snprintf(b, sizeof b, "    Tails %d,%d follows %u own %u\n", (s32)MF(p + 0xc), (s32)MF(p + 0x10), (u32)M16(p + 0x7d3e), (u32)M16(p + 0x7d4c)); log_put(b); }
    }
    if (pf_n < 1800) return;
    snprintf(b, sizeof b, "%us: %.1f ms a frame (%.1f the picture); %u of 1800 shown twice; memory %u KB\n", now_us() / 1000000, pf_sum / 1800000.0, pf_sdl / 1800000.0, pf_rep, os_memory()); log_put(b);
#ifdef __PSP__
    snprintf(b, sizeof b, "    the GE went on for %.1f ms; free memory %u KB\n", video_ge / 1800000.0, os_free()); log_put(b); video_ge = 0;
#endif
    for (i = 0; i < pf_kn; i++) { snprintf(b, sizeof b, "    slow at %u.%us: %.1f ms (picture %.1f, sounds %.1f, files %.1f) player %d %d\n", pf_k[i].t / 1000, pf_k[i].t / 100 % 10, pf_k[i].us / 1000.0, pf_k[i].sdl / 1000.0, pf_k[i].snd / 1000.0, pf_k[i].io / 1000.0, pf_k[i].x, pf_k[i].y); log_put(b); }
    pf_n = pf_sum = pf_sdl = pf_rep = pf_kn = 0;
}
/* The pace is the screen's. The game waited for 1/60 s on a clock of its own, a little faster than the 59.94 Hz of the console: every
   hiccup was seen, since the pictures ready in advance (SDL keeps two) took seconds to pile up again. Now it does not wait: SDL's
   queue holds it back, and the count of screen refreshes, should the queue ever not. */
#ifdef _XBOX
#define LEAD 2                                 /* pictures ready ahead of the screen: the console's own queue is on top of this */
#else
#define LEAD 3
#endif
#ifdef __PSP__                                 /* late: the game goes on at its speed and the next picture is not drawn, never two in a row. Later than that it slows down */
static void pace(void) {
    static u32 made; static int skip; u32 seen = os_vcount(), i = 0; made++;
    s32 late = (s32)(seen - made); if (skip) pf_rep++;
    if (late > 4 || !pf_shown) late = 0, made = seen;      /* a load */
    skip = !skip && late > (video_ready() ? 1 : 0) && (!hz_on || hz_real); video_skip(skip); pf_shown = 1;
    while ((s32)(made - seen) > 1 && i++ < 8 && (!hz_on || hz_real)) { os_vblank(); seen = os_vcount(); }
}
#else
static void pace(void) {
    static u32 made; u32 seen = os_vcount(); made++;
    if ((s32)(seen - made) > 0) { if (pf_shown && seen - made < 30) pf_rep += seen - made; made = seen; }
    pf_shown = 1;
    u32 i = 0; while ((s32)(made - seen) > LEAD && i++ < 8) { os_vblank(); seen = os_vcount(); }
    if (i > 8) made = seen + LEAD;             /* the screen's clock has stopped: go on without it */
}
#endif
#else
#define perf_begin()
#define perf_end()
#define pace()
#define perf_shown()
#define flush(r) batch_flush(r)
#endif
static volatile int g_idle = 1;                /* between two frames */
u32 h_SDL_SetRenderTarget(u32 r, u32 t) { if (g_idle) { g_idle = 0; hz_begin(); perf_begin(); } flush(P(r)); g_tw = g_th = 0; if (t && dead(t, "RenderTarget")) t = 0; if (t) SDL_QueryTexture(P(t), 0, 0, &g_tw, &g_th); host_tw = g_tw ? g_tw : 0x7fffffff;
#ifdef VDEBUG
    { int q = SDL_SetRenderTarget(P(r), P(t)); static int n; SDL_Rect v; SDL_RenderGetViewport(P(r), &v); if (n++ < 6) host_log("target %x %dx%d -> %d, viewport %d %d %d %d\n", t, g_tw, g_th, q, v.x, v.y, v.w, v.h); return (u32)q; }
#endif
    return (u32)SDL_SetRenderTarget(P(r), P(t)); }
u32 h_SDL_SetRenderDrawBlendMode(u32 r, u32 m) { return (u32)SDL_SetRenderDrawBlendMode(P(r), (int)m); }
u32 h_SDL_SetRenderDrawColor(u32 r, u32 a, u32 b, u32 c, u32 d) { return (u32)SDL_SetRenderDrawColor(P(r), (u8)a, (u8)b, (u8)c, (u8)d); }
u32 h_SDL_RenderClear(u32 r) { if (nodraw) return 0; batch_flush(P(r)); return (u32)SDL_RenderClear(P(r)); }
#ifndef CONSOLE
static void draw_log(u32 t, int *s, int *d, double g, u32 f);  /* SC_DRAWS=frame */
#define DRAW_LOG(t, s, d) if (hz_draws()) draw_log(t, P(s), P(d), a, f)
#elif defined(VDEBUG)
#define DRAW_LOG(t, s, d) if (hz_draws()) { int *u = P(s), *v = P(d), w, h; SDL_QueryTexture(P(t), 0, 0, &w, &h); host_log("draw %08x (%dx%d) src %d,%d %dx%d dst %d,%d %dx%d a %g f %u\n", t, w, h, u[0], u[1], u[2], u[3], v[0], v[1], v[2], v[3], a, f); }
#else
#define DRAW_LOG(t, s, d)
#endif
int host_dead(u32 t) { return dead(t, "RenderCopy"); }
void host_draw(u32 t, int *s, int *q, Angle a, int *c, u32 f) {
    if (nodraw) return;
    if (dead(t, "RenderCopy")) return;
    DRAW_LOG(t, U(s), U(q));
    if (a == 0 && g_tw && (q[0] >= g_tw || q[1] >= g_th || q[0] + q[2] <= 0 || q[1] + q[3] <= 0)) return;      /* more than half of the sprites */
    batch_add(g_ren, P(t), (SDL_Rect *)s, (SDL_Rect *)q, a, (SDL_Point *)c, (int)f);
}
#ifndef OWN_SDL
u32 h_SDL_RenderCopyEx(u32 r, u32 t, u32 s, u32 d, double a, u32 c, u32 f) { if (t && s) host_draw(t, P(s), P(d), a, P(c), f); return 0; }
#endif
void pad_start(void);                          /* padtest.c */
#ifdef STRESS
static void stress(void);
#endif
void h_SDL_RenderPresent(u32 r) {
#ifdef PADTEST
    pad_start();
#endif
#ifdef STRESS
    stress();
#endif
    flush(P(r)); perf_end();
#ifdef VDEBUG
    { static int fr; if (++fr % 60 == 0) sceClibPrintf("frame %d: %d sprites in %d calls\n", fr, batch_draws, batch_calls); batch_draws = batch_calls = 0; }
#endif
#ifndef CONSOLE
    { static int fr, top; fr++; if (hz_on && batch_calls > top) { top = batch_calls; host_log("frame %d: %d sprites in %d calls\n", fr, batch_draws, batch_calls); } batch_draws = batch_calls = 0; }
#endif
    if (hz_on) hz_present(P(r), g_img + (0x4a8000 - IMG_BASE));
#ifndef CONSOLE
    if (!hz_on || hz_real)                     /* the bench does not show the picture, it reads it */
#endif
    { g_idle = 1; SDL_RenderPresent(P(r)); }
#ifdef __vita__
    if (hz_on) hz_hold();
#endif
    pace(); perf_shown(); g_idle = 1;
}
u32 h_SDL_CreateTexture(u32 r, u32 f, u32 a, u32 w, u32 h) {
    void *t = SDL_CreateTexture(P(r), f, (int)a, (int)w, (int)h); if (!t) host_log("CreateTexture %ux%u: %s\n", w, h, SDL_GetError()); return live_add(t);
}
u32 h_SDL_CreateTextureFromSurface(u32 r, u32 s) { void *t = SDL_CreateTextureFromSurface(P(r), P(s)); if (!t) host_log("TextureFromSurface: %s\n", SDL_GetError()); return live_add(t); }
static u32 g_bt, g_bm, g_at, g_am;             /* the last texture given a blend mode, an alpha */
void h_SDL_DestroyTexture(u32 t) { if (!live_del(t, "DestroyTexture")) return; batch_flush(g_ren); g_bt = g_at = 0; SDL_DestroyTexture(P(t)); }
/* the queue sets them again for every sprite */
#ifdef __PSP__
#define ONCE 0                                 /* there video_queue sets them */
#else
#define ONCE 1
#endif
u32 h_SDL_SetTextureBlendMode(u32 t, u32 m) {
    if (t == g_bt && m == g_bm && ONCE) return 0;
    if (dead(t, "TextureBlendMode")) return (u32)-1;
    batch_look(); g_bt = t; g_bm = m; return (u32)SDL_SetTextureBlendMode(P(t), (int)m);
}
u32 h_SDL_SetTextureAlphaMod(u32 t, u32 a) {
    if (t == g_at && (a & 0xff) == g_am && ONCE) return 0;
    if (dead(t, "TextureAlphaMod")) return (u32)-1;
    batch_look(); g_at = t; g_am = a & 0xff; return (u32)SDL_SetTextureAlphaMod(P(t), (u8)a);
}
#ifndef OWN_SDL
u32 h_SDL_QueryTexture(u32 t, u32 f, u32 a, u32 w, u32 h) { if (dead(t, "QueryTexture")) return (u32)-1; return (u32)SDL_QueryTexture(P(t), P(f), P(a), P(w), P(h)); }
#endif
u32 h_SDL_SetColorKey(u32 s, u32 f, u32 k) { return (u32)SDL_SetColorKey(P(s), (int)f, k); }
u32 h_SDL_MapRGB(u32 f, u32 r, u32 g, u32 b) { return SDL_MapRGB(P(f), (u8)r, (u8)g, (u8)b); }
void h_SDL_FreeSurface(u32 s) { if (!live_del(s, "FreeSurface")) return; R_mark(s, 60, 0); SDL_FreeSurface(P(s)); }
u32 h_SDL_RWFromFile(u32 n, u32 m) { void *p = SDL_RWFromFile(path(n), S(m)); if (!p) host_log("RWFromFile failed: %s\n", S(n)); return U(p); }
u32 h_IMG_Init(u32 f) { return (u32)IMG_Init((int)f); }
void h_IMG_Quit(void) { IMG_Quit(); }
u32 h_IMG_Load(u32 n) { void *p; FILES(p = IMG_Load(path(n))); if (!p) host_log("IMG_Load failed: %s\n", S(n)); else R_mark(U(p), 60, 1); return live_add(p); }

/* ---- input, time */
#ifndef OWN_SDL
u32 h_SDL_PollEvent(u32 e) { if (hz_on) { int r; while ((r = SDL_PollEvent(P(e)))) {} return 0; } return (u32)SDL_PollEvent(P(e)); }
#endif
u32 h_SDL_GetKeyboardState(u32 n) { if (hz_on) R_mark(U(hz_keys()), 512, 1); return hz_on ? U(hz_keys()) : U(SDL_GetKeyboardState((int *)P(n))); }
u32 h_SDL_NumJoysticks(void) { return hz_on ? 0 : (u32)SDL_NumJoysticks(); }
u32 h_SDL_GameControllerOpen(u32 i) { void *c = SDL_GameControllerOpen((int)i); host_log("controller %u: %s\n", i, c ? "ok" : SDL_GetError()); return U(c); }
void h_SDL_GameControllerClose(u32 c) { SDL_GameControllerClose(P(c)); }
u32 h_SDL_GameControllerGetButton(u32 c, u32 b) {
    if (SDL_GameControllerGetButton(P(c), (int)b)) return 1;
#ifdef CONSOLE                                 /* the game only knows the d-pad: the left stick counts as one (8 ways) */
    if (b >= 11 && b <= 14) {
        int v = SDL_GameControllerGetAxis(P(c), b < 13), o = SDL_GameControllerGetAxis(P(c), b >= 13);
        if (b == 11 || b == 13) v = -v;
        if (o < 0) o = -o;
        return v > 12000 && v * 2 > o;
    }
#endif
    return 0;
}
u64 h_SDL_GetPerformanceFrequency(void) { return hz_on ? 1000000u : SDL_GetPerformanceFrequency(); }
#ifdef CONSOLE
u64 h_SDL_GetPerformanceCounter(void) { static u64 c; return hz_on ? hz_counter() : (c += SDL_GetPerformanceFrequency()); }       /* always time for a frame: see pace() */
#else
u64 h_SDL_GetPerformanceCounter(void) { return hz_on ? hz_counter() : SDL_GetPerformanceCounter(); }
#endif

/* ---- audio */
static u32 g_musfin;
#if defined(__vita__) && defined(STRESS)     /* test builds: every music is sent to its end twice a second, and the audio thread's stack is measured */
#include <psp2/kernel/threadmgr.h>
double Mix_MusicDuration(void *);
static void SC music_finished(void) {
    static unsigned n, low; static char *b; char here; char *p; SceKernelThreadInfo i; memset(&i, 0, sizeof i); i.size = sizeof i;
    if (sceKernelGetThreadInfo(sceKernelGetThreadId(), &i) >= 0 && i.stackSize <= 0x20000) {
        if (b != (char *)i.stack) { b = (char *)i.stack; for (p = b + 64; p < &here - 1024; p++) *p = 0x5a; }
        else { for (p = b + 64; *p == 0x5a; p++) {} low = (unsigned)(p - b); }
    }
    if (++n % 50 == 0) { char t[100]; snprintf(t, sizeof t, "music ended %u times; stack %u, never used %u\n", n, (unsigned)i.stackSize, low); log_put(t); }
    if (g_musfin) R_callback(g_musfin);
}
static void stress(void) { static int n; double d; if (++n % 30 == 0 && (d = Mix_MusicDuration(0)) > 1) Mix_SetMusicPosition(d - 0.15); }
#else
static void SC music_finished(void) { if (g_musfin) R_callback(g_musfin); }
#endif
u32 h_Mix_OpenAudio(u32 f, u32 fmt, u32 ch, u32 n) { int r = Mix_OpenAudio((int)f, (u16)fmt, (int)ch, (int)n); if (r) host_log("Mix_OpenAudio: %s\n", SDL_GetError());
#ifdef PADTEST
    { void audio_start(void); audio_start(); }
#endif
    return (u32)r; }
void h_Mix_Quit(void) { Mix_Quit(); }
u32 h_Mix_AllocateChannels(u32 n) { return (u32)Mix_AllocateChannels((int)n); }
u32 h_Mix_ReserveChannels(u32 n) { return (u32)Mix_ReserveChannels((int)n); }
u32 h_Mix_LoadWAV_RW(u32 r, u32 f) { void *c = Mix_LoadWAV_RW(P(r), (int)f); if (!c) host_log("LoadWAV: %s\n", SDL_GetError()); return live_add(c); }
/* Music is read whole: SDL_mixer would read it from the card as it plays, with the sound locked, and a sound effect of the game waits for that lock. */
static struct { void *m, *b; } g_mus[32];
#ifdef __PSP__                                 /* there it is read a piece at a time, by a thread of its own */
u32 h_Mix_LoadMUS(u32 n) { void *m = Mix_LoadMUS(path(n)); if (!m) host_log("LoadMUS %s: %s\n", S(n), SDL_GetError()); return live_add(m); }
#else
u32 h_Mix_LoadMUS(u32 n) {
    long k = 0; void *b = load(path(n), &k), *m = 0; int i;
    for (i = 0; i < 32 && g_mus[i].m; i++) {}
    if (b && i < 32 && (m = Mix_LoadMUS_RW(SDL_RWFromConstMem(b, (int)k), 1))) { g_mus[i].m = m; g_mus[i].b = b; }
    else { free(b); m = Mix_LoadMUS(path(n)); }
    if (!m) host_log("LoadMUS %s: %s\n", S(n), SDL_GetError());
    return live_add(m);
}
#endif
void h_Mix_FreeChunk(u32 c) { if (live_del(c, "FreeChunk")) Mix_FreeChunk(P(c)); }
void h_Mix_FreeMusic(u32 m) { int i; if (!live_del(m, "FreeMusic")) return; Mix_FreeMusic(P(m)); for (i = 0; i < 32; i++) if (g_mus[i].m == P(m)) { free(g_mus[i].b); g_mus[i].m = g_mus[i].b = 0; } }
u32 h_Mix_PlayChannelTimed(u32 c, u32 k, u32 l, u32 t) { u32 r; if (dead(k, "PlayChannel")) return (u32)-1; SOUND(r = (u32)Mix_PlayChannelTimed((int)c, P(k), (int)l, (int)t)); return r; }
u32 h_Mix_PlayMusic(u32 m, u32 l) { u32 r; if (dead(m, "PlayMusic")) return (u32)-1; SOUND(r = (u32)Mix_PlayMusic(P(m), (int)l)); return r; }
u32 h_Mix_HaltChannel(u32 c) { u32 r; SOUND(r = (u32)Mix_HaltChannel((int)c)); return r; }
u32 h_Mix_HaltMusic(void) { u32 r; SOUND(r = (u32)Mix_HaltMusic()); return r; }
void h_Mix_HookMusicFinished(u32 f) { g_musfin = f; Mix_HookMusicFinished(f ? music_finished : 0); }
u32 h_Mix_VolumeMusic(u32 v) { return (u32)Mix_VolumeMusic((int)v); }
void h_Mix_Pause(u32 c) { Mix_Pause((int)c); }
void h_Mix_Resume(u32 c) { Mix_Resume((int)c); }
void h_Mix_PauseMusic(void) { Mix_PauseMusic(); }
void h_Mix_ResumeMusic(void) { Mix_ResumeMusic(); }
u32 h_Mix_SetMusicPosition(double p) { u32 r; SOUND(r = (u32)Mix_SetMusicPosition(p)); return r; }

#if defined(_WIN32) && !defined(CONSOLE)
#include <windows.h>
#include <dbghelp.h>
#include <mmsystem.h>
#pragma comment(lib, "dbghelp.lib")
static void draw_log(u32 t, int *s, int *d, double g, u32 f) {
    void *a[12]; int i, n = CaptureStackBackTrace(1, 12, a, 0), w = 0, h = 0, k = 0;
    static union { SYMBOL_INFO s; char b[512]; } u; static int once; if (!once) { once = 1; SymInitialize(GetCurrentProcess(), 0, 1); }
    SDL_QueryTexture(P(t), 0, 0, &w, &h);
    host_log("draw %08x (%dx%d) src %d,%d %dx%d dst %d,%d %dx%d a %g f %u :", t, w, h, s[0], s[1], s[2], s[3], d[0], d[1], d[2], d[3], g, f);
    for (i = 0; i < n && k < 5; i++) {
        DWORD64 o; u.s.SizeOfStruct = sizeof(SYMBOL_INFO); u.s.MaxNameLen = 200;
        if (SymFromAddr(GetCurrentProcess(), (DWORD)(uintptr_t)a[i], &o, &u.s) && !strncmp(u.s.Name, "f_", 2)) { host_log(" %s", u.s.Name); k++; }
    }
    host_log("\n");
}
#ifdef CHECK
static void who(void) {                        /* the game's functions on the stack */
    void *a[14]; int i, n = CaptureStackBackTrace(2, 14, a, 0); static union { SYMBOL_INFO s; char b[512]; } u; static int once; if (!once) { once = 1; SymInitialize(GetCurrentProcess(), 0, 1); }
    for (i = 0; i < n; i++) { DWORD64 o; u.s.SizeOfStruct = sizeof(SYMBOL_INFO); u.s.MaxNameLen = 200; if (SymFromAddr(GetCurrentProcess(), (DWORD)(uintptr_t)a[i], &o, &u.s)) host_log(" %s", u.s.Name); }
    host_log(" (frame %d)\n", hz_frame());
}
#endif
static LONG WINAPI crash(EXCEPTION_POINTERS *e) {          /* symbolic stack into log.txt */
    void *fr = 0; HANDLE p = GetCurrentProcess(); STACKFRAME sf; CONTEXT c = *e->ContextRecord; int i; char b[sizeof(SYMBOL_INFO) + 200]; SYMBOL_INFO *si = (SYMBOL_INFO *)b;
    host_log("CRASH %08x at %p, access %p\n", e->ExceptionRecord->ExceptionCode, e->ExceptionRecord->ExceptionAddress, (void *)e->ExceptionRecord->ExceptionInformation[1]);
    SymSetOptions(SYMOPT_LOAD_LINES); SymInitialize(p, 0, TRUE); memset(&sf, 0, sizeof sf);
    sf.AddrPC.Offset = c.Eip; sf.AddrPC.Mode = AddrModeFlat; sf.AddrFrame.Offset = c.Ebp; sf.AddrFrame.Mode = AddrModeFlat; sf.AddrStack.Offset = c.Esp; sf.AddrStack.Mode = AddrModeFlat;
    for (i = 0; i < 16 && StackWalk(IMAGE_FILE_MACHINE_I386, p, GetCurrentThread(), &sf, &c, 0, SymFunctionTableAccess, SymGetModuleBase, 0); i++) {
        IMAGEHLP_LINE l; DWORD d; DWORD64 dd; l.SizeOfStruct = sizeof l; si->SizeOfStruct = sizeof(SYMBOL_INFO); si->MaxNameLen = 199;
        if (SymFromAddr(p, sf.AddrPC.Offset, &dd, si)) { host_log("  %s", si->Name); if (SymGetLineFromAddr(p, sf.AddrPC.Offset, &d, &l)) host_log("  %s:%u", strrchr(l.FileName, '\\') ? strrchr(l.FileName, '\\') + 1 : l.FileName, l.LineNumber); host_log("\n"); }
    }
    TerminateProcess(p, 139); return 0;
}
#endif
#if defined(_WIN32) && !defined(CONSOLE)
/* SC_PROF=n: samples the main thread inside the frames from n on; time per function in log.txt at the end */
static HANDLE g_mt; static DWORD g_smp[60000]; static volatile int g_ns;
static DWORD WINAPI prof(void *x) {
    CONTEXT c; LARGE_INTEGER a, b, f; int from = atoi(getenv("SC_PROF")); (void)x; QueryPerformanceFrequency(&f); QueryPerformanceCounter(&a);
    while (g_ns < 60000) {
        do { QueryPerformanceCounter(&b); if (hz_frame() < from) Sleep(1); } while ((b.QuadPart - a.QuadPart) * 20000 < f.QuadPart); a = b;
        if (g_idle || hz_frame() < from) continue;
        SuspendThread(g_mt); c.ContextFlags = CONTEXT_CONTROL; if (!g_idle && GetThreadContext(g_mt, &c)) g_smp[g_ns++] = c.Eip; ResumeThread(g_mt);
    }
    return 0;
}
static void prof_end(void) {
    static char nm[4000][40]; static int cnt[4000]; g_idle = 1; int n = 0, i, k, r; static union { SYMBOL_INFO s; char b[512]; } u;
    SymInitialize(GetCurrentProcess(), 0, 1);
    for (i = 0; i < g_ns; i++) {
        DWORD64 o; u.s.SizeOfStruct = sizeof(SYMBOL_INFO); u.s.MaxNameLen = 200;
        if (!SymFromAddr(GetCurrentProcess(), g_smp[i], &o, &u.s)) strcpy(u.s.Name, "?");
        u.s.Name[39] = 0; for (k = 0; k < n && strcmp(nm[k], u.s.Name); k++) {}
        if (k == n && n < 4000) strcpy(nm[n++], u.s.Name);
        if (k < 4000) cnt[k]++;
    }
    host_log("samples %d\n", g_ns);
    for (r = 0; r < 45; r++) { int b = 0; for (k = 1; k < n; k++) if (cnt[k] > cnt[b]) b = k; if (!cnt[b]) break; host_log("%5.1f%% %s\n", 100.0 * cnt[b] / g_ns, nm[b]); cnt[b] = 0; }
}
#pragma comment(lib, "winmm.lib")
#endif
int main(int argc, char **argv) {
    (void)argc; (void)argv;
#ifdef _XBOX
    os_start();
#elif defined(__PSP__)
    os_start(argc > 0 ? argv[0] : 0);
#endif
#ifdef CONSOLE
    first_run();
#endif
    host_log("Sonic Chaos port\n");
#ifdef CONSOLE
    os_thread(log_thread);
#elif defined(_WIN32)
    SetUnhandledExceptionFilter(crash);
    if (getenv("SC_PROF")) { DuplicateHandle(GetCurrentProcess(), GetCurrentThread(), GetCurrentProcess(), &g_mt, 0, 0, DUPLICATE_SAME_ACCESS); CreateThread(0, 0, prof, 0, 0, 0); }
#endif
    R_init();
#ifdef OWN_SDL
    R_main(); hz_exit();
#endif
    return (int)R_main();
}
