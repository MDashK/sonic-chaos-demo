/* What the port asks from a console apart from SDL. Vita: here; Xbox 360: x360/src/os.cpp, and PSP: psp/src/os.c, together with the part of SDL that host.c uses (OWN_SDL). */
#pragma once
#include "rt.h"
#ifdef __vita__
#define CONSOLE
#define USER_ROOT "ux0:data/sonicchaos/"      /* save, log */
#include <psp2/kernel/processmgr.h>
#include <psp2/kernel/clib.h>
#include <psp2/io/stat.h>
#include <psp2/io/fcntl.h>
#include <psp2/power.h>
#include <psp2/display.h>
#include <psp2/kernel/threadmgr.h>
#include <malloc.h>
static SceUID os_m[2];
static u32 os_us(void) { return sceKernelGetProcessTimeLow(); }
static void os_sleep(u32 us) { sceKernelDelayThread(us); }
static void os_exit(void) { sceKernelExitProcess(0); }
static void os_print(const char *s) { sceClibPrintf("%s", s); }
static void os_lock(int i) { sceKernelLockMutex(os_m[i], 1, 0); }
static void os_unlock(int i) { sceKernelUnlockMutex(os_m[i], 1); }
static void os_locks(void) { os_m[0] = sceKernelCreateMutex("log", 0, 0, 0); os_m[1] = sceKernelCreateMutex("log file", 0, 0, 0); }
static void os_delete(const char *n) { sceIoRemove(n); }
static void os_rename(const char *a, const char *b) { sceIoRename(a, b); }
static void os_append(const char *name, const void *p, u32 n) { SceUID f = sceIoOpen(name, SCE_O_WRONLY | SCE_O_CREAT | SCE_O_APPEND, 0777); if (f >= 0) { sceIoWrite(f, p, n); sceIoClose(f); } }
static int os_run(SceSize n, void *a) { (void)n; (*(void (**)(void))a)(); return 0; }
static void os_thread(void (*f)(void)) { SceUID t = sceKernelCreateThread("log", os_run, 0x10000100 + 20, 0x4000, 0, 0, 0); if (t >= 0) sceKernelStartThread(t, sizeof f, &f); }      /* below the game */
static u32 os_vcount(void) { return (u32)sceDisplayGetVcount(); }
static void os_vblank(void) { sceDisplayWaitVblankStart(); }
static u32 os_memory(void) { return (u32)mallinfo().uordblks / 1024; }
#endif
#if defined(_XBOX) || defined(__PSP__)
#define CONSOLE
#define OWN_SDL
#ifdef _XBOX
#define USER_ROOT "game:\\user\\"
#else
#define USER_ROOT "user/"                     /* next to EBOOT.PBP */
#endif
u32 os_us(void); void os_sleep(u32 us); void os_exit(void); void os_print(const char *s);
void os_lock(int i); void os_unlock(int i); void os_locks(void);
void os_delete(const char *n); void os_rename(const char *a, const char *b); void os_append(const char *name, const void *p, u32 n);
void os_thread(void (*f)(void)); u32 os_vcount(void); void os_vblank(void); u32 os_memory(void);
/* whole files: the runtime's stdio reads the disk in small pieces, 4 MB took it 20 s on a console */
void *os_load(const char *name, u32 *n); int os_save(const char *name, const void *p, u32 n); void os_mkdir(const char *n); int os_exists(const char *n); int os_count(const char *pattern);
#ifdef __PSP__
extern u32 os_waited;                          /* us of this picture spent waiting for the screen: not work */
void os_start(const char *self); int os_data(void); u32 os_free(void); void video_skip(int on); int video_ready(void); int video_room(u32 n); extern u32 video_ge;
#else
void os_start(void);
#endif
#endif
