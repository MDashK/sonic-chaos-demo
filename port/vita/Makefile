comma := ,
CC = arm-vita-eabi-gcc
CFLAGS = -O2 -g1 -mcpu=cortex-a9 -mfpu=neon -fsigned-char -fno-strict-aliasing -fwrapv -ffp-contract=off -fno-math-errno -fno-tree-vectorize \
  -Wall -Wno-unused -Wno-parentheses -Wno-int-to-pointer-cast -Wno-pointer-to-int-cast -Wno-unused-but-set-variable -Isrc -Igen -D__vita__ $(X)
SRC = $(wildcard gen/*.c) src/rt.c src/native.c src/host.c src/harness.c src/batch.c src/padtest.c
OBJ = $(SRC:.c=.o)
LIBS = -lSDL2_image -lSDL2_mixer -lSDL2 -lwebpdemux -lwebp -ljpeg -lpng -lz -lopusfile -lopus -lvorbisfile -lvorbis -logg -lmodplug -lxmp-lite -lmpg123 -lFLAC -lmikmod \
  -lvitaGL -lvitashark -lSceShaccCgExt -ltaihen_stub -lmathneon -lSceShaccCg_stub -lSceKernelDmacMgr_stub -lSceIme_stub -lSceGxm_stub -lSceDisplay_stub -lSceCtrl_stub \
  -lSceAppMgr_stub -lSceAppUtil_stub -lSceAudio_stub -lSceAudioIn_stub -lSceSysmodule_stub -lSceIofilemgr_stub -lSceCommonDialog_stub -lSceTouch_stub -lSceHid_stub \
  -lSceMotion_stub -lScePower_stub -lSceProcessmgr_stub -lstdc++ -lpthread -lm
sonicchaos.elf: $(OBJ) sdl_gxm.o
	$(CC) -Wl,-q $(if $(findstring PADTEST,$(X)),-Wl$(comma)--wrap=sceCtrlPeekBufferPositive -Wl$(comma)--wrap=sceCtrlPeekBufferPositiveExt2 -Wl$(comma)--wrap=sceGxmBeginScene) -o $@ $^ -Wl,--start-group $(LIBS) -Wl,--end-group
%.o: %.c src/rt.h src/host.h src/sdlmin.h gen/funcs.h gen/host_protos.h
	$(CC) $(CFLAGS) -c $< -o $@
# This SDK is softfp, the system wants the floats of sceGxmSetViewport in FP registers and SDL's renderer calls it directly
# (black screen): its object is linked with the call sent to vitaGL's adapter.
sdl_gxm.o:
	arm-vita-eabi-ar p $(VITASDK)/arm-vita-eabi/lib/libSDL2.a SDL_render_vita_gxm.c.obj > sdl_gxm.tmp
	arm-vita-eabi-objcopy --redefine-sym sceGxmSetViewport=sceGxmSetViewport_sfp sdl_gxm.tmp $@
