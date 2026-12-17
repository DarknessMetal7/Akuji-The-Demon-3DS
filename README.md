# Akuji The Demon 3DS

Versao **redesenhada fiel e embutida no .cia**, em portugues
brasileiro. **Sem arquivos de dados no SD: instalou, jogou.**

Arte, mapas, musicas e textos sao proprios (nenhum asset do jogo
original), recriando a estrutura do classico *Akuji the Demon*
(Buster, 2001/2002): o demonio rosa Akuji, preso no labirinto
depois que o heroi roubou seus poderes, precisa achar as
**6 caveiras de cristal** (cada uma aumenta a vida maxima),
recuperar os poderes e enfrentar o heroi.

## O jogo
- 16 salas tela-a-tela (320x240) em 5 zonas: Prisao, Caverna,
  Biblioteca, Torre da Lua e Altar.
- Poderes na ordem do original: **Fogo** (queima vinhas),
  **Dash** (toque 2x na direcao), **Wallkick** (pulo na parede),
  **Nuvem** (avanco no ar), **Morcego** (planar segurando o pulo)
  e **Fogo Maior** (segure B para carregar).
- Inimigos: gosmas, morcegos, esqueletos e aranhas.
- Chefes: Golem de Pedra, Mago da Caverna e o Heroi final.
  A porta do altar so abre com as 6 caveiras.
- Placas e dialogos em pt-BR, estatuas que curam e salvam,
  tela de baixo com status e comandos em pt-BR.
- Musica (3 temas) e sons sintetizados no aparelho; sem
  dspfirm o jogo abre silencioso, sem crash.

## Controles
- D-Pad/Circle Pad: andar - Cima: ler placa / usar estatua
- A: pular (segure caindo para planar, com o poder Morcego)
- B/X: fogo (segure para carregar o Fogo Maior)
- Y/R: avanco aereo Nuvem - Toque 2x: Dash
- START: pausa - SELECT: salvar
- Titulo: A novo jogo, Y continuar (se houver save)

O save e um arquivinho opcional (`sdmc:/akuji3ds-save.bin`);
sem ele o jogo funciona igual, so nao continua depois.

## Build
GitHub Actions (devkitARM) gera `.3dsx`, `.smdh` e `.cia`
(UniqueId 0xFF407, 64MB: Old/New 3DS, 2DS e New 2DS XL, sem 3D).
Instale o `.cia` pelo FBI (**desinstale a versao antiga antes**)
ou rode o `.3dsx` pelo Homebrew Launcher. Banner com
**By DarknessMetal7**.

O CI tambem compila e roda o teste do motor no PC
(`tools/teste_host.c`): titulo, intro, andar, trocar de sala.

## Estado honesto
E um redesenho fiel feito do zero, nao o codigo/assets do
original: o mapa e uma recriacao compacta (16 salas) com a
mesma progressao de poderes, caveiras e chefes, nao sala por
sala do original. Build verde e teste no 3DS real confirmam
abertura, banner/icone no HOME e a travessia completa.

By DarknessMetal7
