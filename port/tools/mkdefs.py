""".def files from the game's own SDL DLLs (import libraries + the test proxy's forwarders)."""
import pefile, sys, os
src, out = sys.argv[1], sys.argv[2]; os.makedirs(out, exist_ok=True)
def exports(n):
    pe = pefile.PE(os.path.join(src, n), fast_load=True); pe.parse_data_directories(directories=[0])
    return [e.name.decode() for e in pe.DIRECTORY_ENTRY_EXPORT.symbols if e.name]
for n, l in (('SDL2.dll','SDL2'),('SDL2_image.dll','SDL2_image'),('SDL2_mixer.dll','SDL2_mixer')):
    open(os.path.join(out, l + '.def'), 'w').write('LIBRARY %s\nEXPORTS\n' % n + '\n'.join(exports(n)) + '\n')
hook = 'SDL_Init SDL_CreateRenderer SDL_RenderPresent SDL_PollEvent SDL_GetKeyboardState SDL_NumJoysticks SDL_GetPerformanceFrequency SDL_GetPerformanceCounter'.split()
E = exports('SDL2.dll')
open(os.path.join(out, 'SDL2_real.def'), 'w').write('LIBRARY SDL2_real.dll\nEXPORTS\n' + '\n'.join(E) + '\n')
open(os.path.join(out, 'proxy.def'), 'w').write('LIBRARY SDL2.dll\nEXPORTS\n' + '\n'.join('%s=%s' % (e, 'px_' + e if e in hook else 'SDL2_real.' + e) for e in E) + '\n')
