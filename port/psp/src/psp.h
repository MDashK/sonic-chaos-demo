/* The part of SDL2, SDL_image and SDL_mixer that src/host.c and harness.c use, on the PSP's own libraries.
   os.c: files, threads, log, buttons    video.c: the GE    audio.c: mixer, and ATRAC3 on the Media Engine */
#pragma once
#include "../../src/rt.h"
#include "../../src/os.h"
#include "../../src/sdlmin.h"
#include "../../src/host.h"
#include <pspkernel.h>
/* data.bin (psp/convert.py): one file, which stays open. The Memory Stick takes some 10 ms to open one, and allows ten at a time */
enum { P_RAW, P_IMG, P_SND, P_MUS };
typedef struct { u32 hash, at, size, kind, v[8]; } Entry;
const Entry *pack_find(const char *name);
const char *os_full(const char *name, char *b);      /* b: 512 bytes */
int pack_read(u32 at, void *p, u32 n);         /* bytes read, or less than 0 */
void sdl_error(const char *what, u32 code);
void pads_read(void); void audio_events(void);
int os_worker(const char *name, void (*f)(void), int prio, u32 stack);      /* a lower number goes first: the game has 32 */
extern volatile int g_wakes;                   /* times back from sleep mode, which closes files and turns the Media Engine off */
