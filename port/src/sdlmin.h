/* The part of SDL2 / SDL2_image / SDL2_mixer the game uses (no SDL headers needed). */
#pragma once
#include <stdint.h>
#ifdef _WIN32
#define SC __cdecl
#else
#define SC
#endif
typedef struct { int x, y, w, h; } SDL_Rect;
typedef struct { int x, y; } SDL_Point;
#define V void *
int SC SDL_Init(uint32_t); void SC SDL_Quit(void);
int SC SDL_SetHint(const char *, const char *);
const char *SC SDL_GetError(void);
V SC SDL_CreateWindow(const char *, int, int, int, int, uint32_t); void SC SDL_DestroyWindow(V);
uint32_t SC SDL_GetWindowID(V); int SC SDL_GetWindowDisplayIndex(V); int SC SDL_GetNumVideoDisplays(void);
int SC SDL_GetCurrentDisplayMode(int, V); int SC SDL_SetWindowFullscreen(V, uint32_t);
void SC SDL_RestoreWindow(V); void SC SDL_SetWindowSize(V, int, int);
V SC SDL_CreateRenderer(V, int, uint32_t); void SC SDL_DestroyRenderer(V);
int SC SDL_RenderSetLogicalSize(V, int, int); int SC SDL_SetRenderTarget(V, V);
int SC SDL_SetRenderDrawBlendMode(V, int); int SC SDL_SetRenderDrawColor(V, uint8_t, uint8_t, uint8_t, uint8_t);
int SC SDL_RenderClear(V); void SC SDL_RenderPresent(V);
int SC SDL_RenderCopy(V, V, const SDL_Rect *, const SDL_Rect *);
int SC SDL_RenderCopyEx(V, V, const SDL_Rect *, const SDL_Rect *, const double, const SDL_Point *, const int);
int SC SDL_RenderReadPixels(V, const SDL_Rect *, uint32_t, V, int);
V SC SDL_CreateTexture(V, uint32_t, int, int, int); V SC SDL_CreateTextureFromSurface(V, V); void SC SDL_DestroyTexture(V);
int SC SDL_SetTextureBlendMode(V, int); int SC SDL_SetTextureAlphaMod(V, uint8_t);
int SC SDL_QueryTexture(V, uint32_t *, int *, int *, int *);
int SC SDL_SetColorKey(V, int, uint32_t); uint32_t SC SDL_MapRGB(const V, uint8_t, uint8_t, uint8_t); void SC SDL_FreeSurface(V);
V SC SDL_RWFromFile(const char *, const char *); V SC SDL_RWFromConstMem(const void *, int);
int SC SDL_PollEvent(V); const uint8_t *SC SDL_GetKeyboardState(int *);
int SC SDL_NumJoysticks(void); V SC SDL_GameControllerOpen(int); void SC SDL_GameControllerClose(V);
uint8_t SC SDL_GameControllerGetButton(V, int); int16_t SC SDL_GameControllerGetAxis(V, int);
uint64_t SC SDL_GetPerformanceCounter(void); uint64_t SC SDL_GetPerformanceFrequency(void); void SC SDL_Delay(uint32_t);
int SC IMG_Init(int); void SC IMG_Quit(void); V SC IMG_Load(const char *);
int SC Mix_OpenAudio(int, uint16_t, int, int); void SC Mix_Quit(void); int SC Mix_AllocateChannels(int); int SC Mix_ReserveChannels(int);
V SC Mix_LoadWAV_RW(V, int); V SC Mix_LoadMUS(const char *); V SC Mix_LoadMUS_RW(V, int); void SC Mix_FreeChunk(V); void SC Mix_FreeMusic(V);
int SC Mix_PlayChannelTimed(int, V, int, int); int SC Mix_PlayMusic(V, int); int SC Mix_HaltChannel(int); int SC Mix_HaltMusic(void);
void SC Mix_HookMusicFinished(void (SC *)(void)); int SC Mix_VolumeMusic(int); void SC Mix_Pause(int); void SC Mix_Resume(int);
void SC Mix_PauseMusic(void); void SC Mix_ResumeMusic(void); int SC Mix_SetMusicPosition(double);
int SC SDL_GetTextureAlphaMod(void *, uint8_t *); int SC SDL_GetTextureBlendMode(void *, int *);
#undef V
int SDL_SetTextureScaleMode(void *, int);          /* 2.0.12: Vita only */
void SDL_RenderGetViewport(void *, SDL_Rect *);
int SDL_RenderGeometry(void *, void *, const void *, int, const int *, int);       /* 2.0.18: Vita only */
