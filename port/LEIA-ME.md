# Sonic Chaos – Turquoise Hill Demo 1.3 para PSVita, Xbox 360 e PSP

Port não oficial, para uso pessoal. O código do `Sonic Chaos.exe` original é traduzido para C (`tools/lift.py`) e compilado
para cada consola, por isso a física e as regras são as do original. Nada fora da pasta `port` foi alterado.

Acréscimos ao jogo, ambos feitos com o que a demo já trazia sem usar:

- **Sonic + Tails**: o Tails segue o Sonic. Escolhe-se no menu de gravações (ver "Comandos"). Se ficar para trás, regressa a voar.
- O **peel out** do Sonic (`src/native.c`). Sai a 12 de velocidade, sem rebolar, por isso não protege dos inimigos. Largar Cima antes
  de meio segundo cancela.

Versão 1.06: quando o Tails morria, o nível ficava parado (o Sonic imóvel, sem pausa; só o relógio e a música continuavam). Agora o Tails morre sozinho e volta a voar.

## Instalar na PSVita

1. Copiar `vita/sonicchaos.vpk` para a consola e instalar com o VitaShell (consola com HENkaku/Ensō).
2. Abrir "Sonic Chaos" no LiveArea. Os dados do jogo já vão dentro do VPK.

## Instalar na Xbox 360

Precisa de uma consola com RGH ou JTAG: o `default.xex` não está assinado pela Microsoft. Até agora só correu no
emulador Xenia: o tempo por imagem numa consola verdadeira está por medir (o `user\log.txt` regista-o).

1. Copiar a pasta `x360/deploy/Sonic Chaos` inteira para o disco da consola ou para uma pen USB (por exemplo `Hdd1:\Games\Sonic Chaos`).
2. Abrir o `default.xex` no Aurora, no FSD ou no XeXMenu.

O jogo cria ao lado dele a pasta `user`, com as gravações (`user\cd\save.scs`) e o `log.txt`: a pasta tem de permitir escrita.

## Instalar na PSP

Precisa de uma PSP com custom firmware (6.60/6.61 PRO, ME ou ARK). Até agora só correu no emulador PPSSPP, nos modelos de 64 MB (2000, 3000, Go)
e de 32 MB (1000). O tempo por imagem numa consola verdadeira está por medir: um simulador do processador com as caches (`psp/sim.c`)
estima 3,5 ms no ato 1, 4,9 ms no ato 2 e 8,2 ms no pior momento, sem contar som e GE; o limite para 60 por segundo é 16,7 ms.

1. Copiar a pasta `PSP` que está em `psp/deploy` para a raiz do cartão de memória (fica `ms0:/PSP/GAME/SonicChaos`, com `EBOOT.PBP` e `data.bin`).
2. Abrir "Sonic Chaos" em Jogo > Memory Stick.

O jogo cria ao lado a pasta `user`, com as gravações (`user/cd/save.scs`) e o `log.txt`.

## Comandos

| Vita | Jogo |
|---|---|
| Direcional ou analógico esquerdo | Mover, olhar para cima, baixar, menus |
| Cruz ou Círculo | Saltar. Baixo + saltar: spin dash |
| Cima + saltar (só o Sonic) | Peel out: manter Cima meio segundo e largar |
| Cruz ou Start | Confirmar no menu de gravações |
| Quadrado (menu de gravações) | **Apaga** a gravação escolhida |
| Start | Pausa |

No menu de gravações, cima e baixo escolhem a personagem numa ranhura "NEW" ou em "NO SAVE": Sonic, Tails ou **Sonic + Tails**
(a partir do Sonic, um toque para baixo). A gravação guarda a escolha.

Na Xbox 360 é igual: A ou B para saltar, X para apagar uma gravação, Start para a pausa e para confirmar. Um segundo comando ligado
passa a controlar o Tails quando ele segue o Sonic; se o largarem, ele volta a seguir sozinho.

Na PSP é igual à Vita: direcional ou analógico, Cruz ou Círculo para saltar, Quadrado para apagar uma gravação, Start para a pausa e para confirmar.

## Ficheiros na PSVita

`ux0:data/sonicchaos/`

- `cd/save.scs`: as gravações. Apagar o ficheiro repõe as da demo.
- `cd/...`: um ficheiro aqui, com o mesmo caminho do original, é usado em vez do que está no VPK.
- `log.txt`: erros e, a cada 30 segundos, o tempo por imagem (o limite para 60 por segundo é 16,7 ms), quantas vezes o ecrã
  repetiu uma imagem e as seis imagens mais lentas fora dos carregamentos, com a parte gasta em desenho, sons e ficheiros e o sítio do jogador.
  De 5 em 5 segundos, uma linha diz onde o jogador está. Os registos das três vezes anteriores ficam em `log1.txt` (o mais recente) a `log3.txt`.

Se o jogo se fechar com um erro, a Vita deixa `ux0:data/psp2core-….psp2dmp`. Com esse ficheiro e o `vita/elf/` da mesma versão
sabe-se em que função parou.

## Compilar

Em WSL, com o VitaSDK softfp em `~/vitasdk-softfp`:

    python tools/lift.py "../Sonic Chaos.exe" gen      (Windows; só se o tradutor mudar)
    bash vita/build.sh && bash vita/package.sh         (WSL; cria vita/sonicchaos.vpk)

`src/host.c` faz as vezes do SDL2 e do CRT do Windows, `src/batch.c` agrupa os sprites, `src/native.c` tem as funções mais
usadas escritas à mão. `gen/` é gerado: não editar.

Duas coisas de que a fluidez depende, ambas em `src/host.c`:

- `SDL_RENDER_BATCHING`: o SDL desliga-o quando se escolhe o driver pelo nome, e então abre uma cena da GPU por cada chamada de
  desenho (umas 25 por imagem). Ligado, são 4 (a compilação de teste conta-as no `log.txt`).
- `pace()`: o ritmo é o do ecrã (59,94 Hz) e não o relógio de 1/60 s do original, para haver sempre imagens prontas de reserva.

### Xbox 360

    python x360/build.py            (Windows, com o Visual Studio 2022 e o RXDK-360 em E:\RXDK-360; x360/out/default.xex)
    python x360/package.py 1.06     (o mesmo sem a bancada de testes, mais a pasta x360/deploy e o elf com os nomes das funções)

O código do jogo é o mesmo. O que muda:

- `src/os.h` lista o que cada consola tem de dar (tempo, ficheiros, threads, registo); `x360/src/os.cpp` é a parte da Xbox.
- A Xbox lê os números ao contrário da Vita e do PC. O jogo continua a trabalhar em memória "little-endian" através dos tipos de
  `x360/src/le.h`, e por isso as gravações servem em todas as versões.
- Não há SDL: `x360/src/video.cpp` (Direct3D), `audio.cpp` (XAudio2 e libvorbis) e `png.cpp` fazem só o que o jogo pede. A imagem de
  424 x 240 aparece ampliada 3 vezes, com pontos quadrados, em 1280 x 720.
- Os shaders já vêm compilados (`x360/shaders/*.h`); `build_shaders.cmd` refá-los.

### PSP

    python psp/convert.py           (Windows; junta os dados do jogo em psp/out/data.bin; só se eles mudarem)
    python psp/package.py 1.06      (compila em WSL com o pspdev de `~/pspdev` e cria psp/deploy e o elf com os nomes das funções)

- `convert.py` deixa tudo pronto a usar num só ficheiro, porque a PSP demora a abrir cada um: imagens de 16 ou 256 cores já na ordem do GE, sons em PCM e
  música em ATRAC3, que o processador de média descodifica.
- `psp/src/video.c` desenha com o GE e lê diretamente a fila de mosaicos do jogo (`video_queue`). A imagem de 424 x 240 é ampliada para 480 x 272.
- A PSP faz os `double` por programa, devagar. Em `src/native.c`, `follow` faz em inteiros a conta do paralaxe, e os índices (`INDEXED`) evitam percorrer
  todos os objetos do nível em cada imagem. `win/check.cmd` compara ambos com a conta completa ("INDEX", "FOLLOW" no registo).
- Numa PSP-1000, a passagem ao ato 2 não cabe na memória: as imagens não usadas há mais tempo saem e são relidas se voltarem a ser precisas (`video_room`).

## Testar

- `win/build.cmd` compila a mesma coisa para PC. `tools/bench.sh nome:imagens:0` corre o original e o port com os mesmos
  botões, `python tools/cmp.py nome` compara cada imagem e o estado do jogo. Os cenários estão em `tools/mkscripts.py`.
- `tools/all.sh nome:imagens:0 ...` faz as duas coisas para vários cenários, um a seguir ao outro (resultado em
  `win/out/test/<nome>/res.txt`). A lista de sprites não é comparada: o port não a limpa entre imagens, só a conta.
- Os cenários `duo...` são do Sonic + Tails, também só com `PORTONLY=1`. `both` difere do original de propósito: a escolha que lá não fazia nada
  traz agora o Tails. `python tools/look.py cenário de até passo` junta as imagens de um ensaio numa folha.
- Os cenários `peel1` a `peel6` são do peel out; o original não o tem, por isso só correm com `PORTONLY=1`.
- `shield` é o do prémio que ficava suspenso: aí o port difere do original de propósito.
- `win/check.cmd` e `tools/check.sh nome:imagens` verificam cada acesso à memória e nunca voltam a dar memória libertada. O
  registo diz também quando a correção das paredes atua ("KEPT OUT", "FREED").
- Em `tails`, 19 imagens diferem do original de propósito: a cauda do Tails a empurrar.
- `tools/time.sh nome` mede o tempo do código do jogo por imagem, `tools/prof.sh nome` diz que funções o gastam (só PC).
- `python tools/fuzz.py win/out/check.exe 0 8 3000 55 tools/pts.json` joga ao acaso com a verificação de memória (sementes 0 a 7);
  `python tools/walls.py 0 8 3000` conta as vezes que a correção das paredes atua. `win/out/ref/out.c` é o original decompilado, só para ler.
- `tools/v3shot.ps1` corre um cenário no Vita3K e tira imagens. Com `-Real 0 -Hold 100 -From 1400` segura uma imagem em cada 100, para comparar duas
  versões ao píxel (`-Batch 0`: sem agrupamento). O ecrã que `tools/v3k.sh` guarda sai preto no emulador: só serve o estado do jogo. `tools/v3pad.ps1` faz o mesmo com os botões da Vita
  (compilação de teste, `X=-DPADTEST`).
- Xbox 360: `python x360/build.py BENCH`, `python x360/run.py cenário imagens cada de` corre-o numa cópia do Xenia (`win/out/xenia`) e
  `python x360/cmp.py cenário` compara o estado do jogo e a imagem com os do PC. `x360/sym.py` dá nomes aos endereços de um "CRASH" do `log.txt`.
- PSP: `X=-DBENCH bash psp/build.sh` (WSL) e `HW=1 bash psp/cmp.sh nome:imagens:cada:de ...` (até 3) corre os cenários numa cópia do PPSSPP (`win/out/ppsspp`) e
  compara com o PC o estado do jogo e a imagem antes de ampliada; `SHOTS=1 python psp/run.py cenário imagens 0 0 2` e `python psp/screen.py cenário` veem o próprio ecrã;
  `RAW=1` e `python psp/sound.py cenário` reconhecem a música que saiu (`loop1` e `loop2`: a repetição no fim da música); `MODEL=0` é uma PSP-1000; `EAT=KB` tira memória.
  `bash psp/sim.sh nome:imagens:de` (WSL) estima o tempo por função e acusa os acessos desalinhados, que o PPSSPP deixa passar e a consola não.

O SDL 2.0.8 do PC, no modo por software que o teste usa, estraga o sprite do Beeton quando está virado (`win/fliptest.c`
mostra-o sem o jogo). São essas as imagens que `cmp.py` dá como diferentes em `act2`, `boss2`, `end2` e `rnd`; na Xbox 360 e na PSP há ainda uns píxeis no contorno
dos sprites rodados ou redimensionados. O número
varia: o original nem sempre dá o mesmo que ele próprio. Em `die`, o original pode fechar-se sozinho perto da imagem 3005.

## O que está escondido na demo

Nada no jogo leva a estas cenas. Os cenários `hid_*` de `tools/scripts` abrem-nas copiando a entrada da cena por cima da do
Act 1 (`C 5 597640 <entrada> 52`).

| Entrada | Cena | Estado |
|---|---|---|
| `5976a0` | Escolha de nível, com música própria | Funciona |
| `597900` | Green Hill Zone 1 | Anda e salta, mas o original não desenha o Sonic e o chão fica 768 pontos abaixo da colisão. O mapa é uma faixa plana; o ficheiro traz 83 blocos de cenário |
| `5978c0` | Teste de animação com três Metal Sonic | Só para ver |
| `5975c0` `597580` | Gigapolis 1 e 2 | Só título e marcador, sem nível |
| `597540` `597500` | Sleeping Egg 1 e 2 | idem |
| `5974c0` `597480` | Mecha Green Hill 1 e 2 | idem |
| `597440` `597400` | Aqua Planet 1 e 2 | idem |
| `5973c0` `597380` | Electric Egg 1 e 2 | idem |
| `597340` `597300` | Magma Heat 1 e 2 | idem |

Na Green Hill e nas vazias, as teclas A e S do original passam à zona anterior e à seguinte.

## Defeitos do original corrigidos no port

- Escritas fora das listas ao perder anéis e com a "motospring", que podiam fechar o jogo ao acaso.
- Leitura antes do início da lista de gravações ao escolher "NO SAVE".
- Pedido de 2 GB de memória ao carregar os mapas.
- O prémio de um monitor (escudo, anéis, sapatos, vida) ficava suspenso se o jogador se afastasse antes de o ícone acabar de
  subir, e só chegava quando ele voltasse atrás. Agora chega sempre (`f_440980` em `src/native.c`).
- Texturas libertadas duas vezes, ou desenhadas depois de libertadas, em cada mudança de cena. O port guarda a lista das que
  existem e ignora os pedidos sobre as outras (`dead` em `src/host.c`; o `log.txt` diz "already freed").
- Sonic + Tails: o menu da demo saltava essa escolha (`PATCH` em `tools/lift.py` repõe-na) e o Tails copiava o comando inteiro do Sonic,
  o que o fazia saltar no início do nível e, ao fim de um tempo, deixar de o seguir. Agora só copia os botões (`f_469700` em `src/native.c`).
- Sonic + Tails: a morte do Tails parava o nível inteiro, como a do Sonic, e o nível podia não voltar a andar (`f_466aa0` em `src/native.c`;
  `KILL=imagem` com `tools/check.sh` mata-o de propósito).
- Ao empurrar, o Tails não tinha cauda: a folha dele não a traz nessa animação e o jogo não a desenhava à parte. Agora usa a da
  travagem (`push_tail` em `src/native.c`).
- O Sonic podia atravessar uma parede ou um teto a alta velocidade, ou ser empurrado para dentro de uma parede ao aterrar ao
  lado dela, e ficar preso. Agora uma imagem que, no ar, o levaria para dentro da parede é desfeita, e se mesmo assim ficar 10
  imagens lá dentro volta ao último sítio livre (`f_469700` em `src/native.c`).
