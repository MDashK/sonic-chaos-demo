# Sonic Chaos – Turquoise Hill Demo 1.3: port for PSVita, Xbox 360 e PSP

Port não oficial da demo de PC "Sonic Chaos – Turquoise Hill Demo 1.3" (fangame de 2018, sem desenvolvimento desde então).
O código do `Sonic Chaos.exe / Crimson Engine` é traduzido para C por `port/tools/lift.py` e compilado para cada consola; o resto (vídeo, som,
ficheiros, comandos) é feito de raiz para cada uma. A explicação completa, comandos, compilação e testes estão em
[port/LEIA-ME.md](port/LEIA-ME.md).

## Conteúdo

- `Sonic Chaos.exe`, as DLL e `cd/`: a demo original, tal como foi distribuída. Não foi alterada.
- `port/`: o port. `port/gen/` é o código do jogo já traduzido (gerado: `python tools/lift.py "../Sonic Chaos.exe" gen`, a partir de `port`).

## Compilar

A partir de `port`, como diz o LEIA-ME: `vita/build.sh` e `vita/package.sh` (VitaSDK), `python x360/build.py` (RXDK-360),
`bash psp/build.sh` (pspdev) depois de `python psp/convert.py`, ou `win/build.cmd` para PC.

Os caminhos das ferramentas (Visual Studio, RXDK-360, ffmpeg, atracdenc) são os da máquina onde foi feito; mudam-se com as variáveis
de ambiente que cada script indica (`VSDIR`, `MSBUILD`, `RXDK360`, `FFMPEG`, `ATRACDENC`).

`port/x360/vorbis` é a libvorbis/libogg da Xiph.Org, com a licença em `port/x360/vorbis/COPYING`.
