/* SDL2.dll put under the ORIGINAL exe: forwards to SDL2_real.dll, runs the test bench. */
#include <windows.h>
#include "../src/sdlmin.h"
#include "../src/harness.h"
__declspec(dllexport) int __cdecl px_SDL_Init(uint32_t f) { hz_init(); return SDL_Init(f); }
__declspec(dllexport) void *__cdecl px_SDL_CreateRenderer(void *w, int i, uint32_t f) { return SDL_CreateRenderer(w, i, hz_on ? 1 | 8 : f); }
__declspec(dllexport) void __cdecl px_SDL_RenderPresent(void *r) { if (hz_on) hz_present(r, (uint8_t *)GetModuleHandleA(0) + 0xa8000); else SDL_RenderPresent(r); }
__declspec(dllexport) int __cdecl px_SDL_PollEvent(void *e) { if (hz_on) { while (SDL_PollEvent(e)) {} return 0; } return SDL_PollEvent(e); }
__declspec(dllexport) const uint8_t *__cdecl px_SDL_GetKeyboardState(int *n) { return hz_on ? hz_keys() : SDL_GetKeyboardState(n); }
__declspec(dllexport) int __cdecl px_SDL_NumJoysticks(void) { return hz_on ? 0 : SDL_NumJoysticks(); }
__declspec(dllexport) uint64_t __cdecl px_SDL_GetPerformanceFrequency(void) { return hz_on ? 1000000u : SDL_GetPerformanceFrequency(); }
__declspec(dllexport) uint64_t __cdecl px_SDL_GetPerformanceCounter(void) { return hz_on ? hz_counter() : SDL_GetPerformanceCounter(); }
void hz_exit(void) { exit(0); }
