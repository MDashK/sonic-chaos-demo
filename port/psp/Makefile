# used by psp/build.sh, in the folder of the objects
CC = psp-gcc
SDK = $(PSPDEV)/psp/sdk
CFLAGS = -O2 -G0 -g1 -fsigned-char -fno-strict-aliasing -fwrapv -ffp-contract=off -fno-math-errno -fno-tree-vectorize \
  -Wall -Wno-unused -Wno-parentheses -Wno-int-to-pointer-cast -Wno-pointer-to-int-cast -Wno-unused-but-set-variable -Wno-misleading-indentation -I$(SDK)/include -Isrc -Igen -D__PSP__ -D_PSP_FW_VERSION=600 $(X)
SRC = $(wildcard gen/*.c) src/rt.c src/native.c src/host.c src/harness.c psp/src/os.c psp/src/video.c psp/src/audio.c
OBJ = $(SRC:.c=.o)
LIBS = -lpspgu -lpspge -lpspdisplay -lpspctrl -lpspaudio -lpspatrac3 -lpsppower      # nothing that psp-gcc adds by itself (psputility): a library in two places leaves its imports out of order
sonicchaos.elf: $(OBJ)
	$(CC) -L$(SDK)/lib -Wl,-zmax-page-size=128 -o $@ $^ $(LIBS)
	psp-fixup-imports $@
%.o: %.c src/rt.h src/host.h src/os.h src/sdlmin.h src/harness.h src/batch.h psp/src/psp.h gen/funcs.h gen/host_protos.h flags
	$(CC) $(CFLAGS) -c $< -o $@
