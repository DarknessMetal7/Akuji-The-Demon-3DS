# Akuji The Demon 3DS

O jogo **original** *Akuji the Demon* (Buster / E. Hashimoto,
2001/2002) rodando no Nintendo 3DS, em portugues brasileiro —
lendo os **arquivos originais do jogo que voce coloca no SD**.
Nao e remake nem versao inspirada: sprites, mapas, eventos, musica
e sons sao os do jogo original, decodificados em runtime.

**Nenhum asset do original vai neste repositorio nem no .cia.**
O .cia e so o motor leitor + traducao pt-BR por cima. Sem os
arquivos no SD, o jogo mostra uma tela em pt-BR explicando o que
falta e onde por.

Compativel com Old/New 3DS, 2DS e New 2DS XL (64MB, sem 3D).
Tela de cima: o jogo em 320x240 igual ao original. Tela de baixo:
status e comandos em pt-BR.

## O que por no SD (exatamente assim)

Pegue a pasta do jogo original (a que tem `bmp.qda`, `data/`,
`map/`, `midi/`, `wav/`) e copie o conteudo para `sdmc:/akuji/`:

```
sdmc:/akuji/bmp.qda            <- arquivo de sprites/imagens
sdmc:/akuji/data/stage.dat     <- tabela de estagios
sdmc:/akuji/data/surf000.dat   <- conjuntos de superficies
sdmc:/akuji/data/spr000.dat    <- conjuntos de sprites
sdmc:/akuji/data/ev000.dat     <- eventos de cada estagio
sdmc:/akuji/data/save.dat      <- save original (opcional)
sdmc:/akuji/map/000.map        <- mapas (todos os .map)
sdmc:/akuji/midi/              <- musicas .mid originais
sdmc:/akuji/wav/               <- sons .wav originais
sdmc:/akuji/lang/en.po         <- texto base (opcional)
sdmc:/akuji/lang/pt.po         <- traducao pt-BR (a nossa, em lang/)
sdmc:/akuji/system.ini         <- opcional
```

Tambem aceita `sdmc:/akuji/assets/` com a mesma estrutura dentro
(formato do source port em Pascal). Copie **todas** as pastas
`data/`, `map/`, `midi/` e `wav/` inteiras, nao so os exemplos.

A traducao: copie `lang/pt.po` deste repositorio para
`sdmc:/akuji/lang/pt.po`. Ela fica por cima do texto original:
dialogos traduzidos aparecem em pt-BR; o que ainda nao foi
traduzido aparece no idioma original (nunca trava o jogo).

## Controles
- D-Pad/Circle Pad: andar · Cima: interagir (placa/porta)
- A: pular/confirmar · B/X: fogo · R/Y: avanco aereo
- Toque 2x na direcao: correr (dash, apos o poder)
- Pulo encostado na parede: wallkick · Segure A caindo: planar
- START: pausa · SELECT: salvar e sair (na pausa)

Poderes na ordem do original: fogo, fogo+, carga, pulo+ e as
habilidades Dash, Jump++ (wallkick), Cloud (avanco aereo) e Bat
(planar). Estatuas salvam no `data/save.dat` original.

## Build
GitHub Actions (devkitARM) gera `.3dsx`, `.smdh` e `.cia`
(UniqueId 0xFF407). Instale o `.cia` pelo FBI ou rode o `.3dsx`
pelo Homebrew Launcher. **Desinstale a versao antiga antes** de
instalar a nova.

O CI tambem roda o teste do motor no PC com dados **sinteticos**
(`tools/dados_sinteticos.py` + `tools/teste_host.c`): nenhum
arquivo do original e usado no teste nem no build.

## Estado honesto
Formatos decodificados: QDA0/BMP, mapas, stage/surf/spr/ev,
programas de evento (dialogo, flags, trocar estagio, salvar,
som, musica), save original de 4580 bytes, MIDI e WAV.
O comportamento de cada um dos 81 tipos de entidade e generico
(patrulha/persegue/pickup) e nao a traducao linha a linha dos
handlers originais; animacoes de sprite por tipo sao aproximadas.
Ou seja: roda os dados originais e e jogavel de ponta a ponta,
mas ainda nao e 100% identico em cada inimigo/chefe. Isso so da
pra fechar testando com os arquivos originais no 3DS real.

By DarknessMetal7
