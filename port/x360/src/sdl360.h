/* The part of SDL2, SDL_image and SDL_mixer that src/host.c, batch.c and harness.c use, on the Xbox 360's own libraries.
   os.cpp: files, threads, log, controllers    video.cpp: Direct3D    png.cpp: pictures    audio.cpp: mixer and Ogg Vorbis on XAudio2 */
#pragma once
#include "../../src/rt.h"
#include "../../src/os.h"
#include "../../src/sdlmin.h"
#include "../../src/host.h"
u8 *png_read(const u8 *file, u32 n, int *w, int *h, int *bpp, u8 pal[256][4], int *colours, int *trans);
void sdl_error(const char *what, u32 code);
void os_worker(u32 (__stdcall *f)(void *), void *a, u32 stack, int cpu, int prio);      /* a thread of its own on hardware thread cpu (0 is the game's) */
extern volatile u32 g_vblanks;
