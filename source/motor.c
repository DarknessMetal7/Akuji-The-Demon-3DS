/* Akuji The Demon - recriacao fiel ao classico de PC (era XP),
   EMBUTIDA. Arte, mapas, musicas e textos 100% proprios: nenhum
   sprite/mapa/musica/texto do original. O que volta igual e o
   JOGO: visual claro e colorido estilo SNES, demonio rosa fofo,
   9 esferas de poder (fogo/correr/dash/wallkick/pulo alto/nuvem/
   morcego/fantasma/fogo maior), pedras de mana prata (+1) e ouro
   (+10) que sobem a vida maxima, pimenta vermelha (+1 de vida),
   pimenta jalapeno (vida cheia), 7 livrinhos escondidos, placas,
   estatuas, chefes e o heroi que roubou os poderes.
   Sem arquivos de dados no SD: instalou, jogou. Save opcional em
   sdmc:/akuji3ds-save.bin (se nao der pra gravar, joga igual).
   Framebuffer 400x240 nativo (tela de cima cheia, sem barras):
   salas 320x240 como o original, centradas, com o cenario
   estendido nas laterais e pixel arte limpa e detalhada (sem
   pontinhos: luz e sombra lisas, formas e clusters de cor). */
#include "motor.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

#define TILE 16
#define MUNDO_W 320 /* largura da sala; tela cheia tem 400 */
#define OX ((FB_W - MUNDO_W) / 2) /* 40: mundo centrado */
static int desloc = 0; /* OX ao desenhar o mundo, 0 no fundo/HUD */
static int clip_y0 = 0, clip_y1 = FB_H; /* recorte p/ degrade de texto */
#define COLS 20
#define ROWS 15
#define MAXE 12
#define MAXP 16
#define MAXT 24

static uint32_t fb[FB_W * FB_H];
static int frame_n = 0;
static int som_fila[16], som_i = 0, som_n = 0;
static int musica_atual = -1, musica_pedido = -1;

static uint32_t C(int r, int g, int b) {
  return ((uint32_t)r << 24) | ((uint32_t)g << 16) | ((uint32_t)b << 8) | 255;
}
static void px(int x, int y, uint32_t c) {
  x += desloc;
  if (x >= 0 && x < FB_W && y >= clip_y0 && y < clip_y1 && y >= 0 && y < FB_H)
    fb[y * FB_W + x] = c;
}
static void rect(int x, int y, int w, int h, uint32_t c) {
  for (int j = y; j < y + h; j++) for (int i = x; i < x + w; i++) px(i, j, c);
}
static void som(int id) { if (som_n < 16) { som_fila[(som_i + som_n) % 16] = id; som_n++; } }
static void musica(int faixa) { if (faixa != musica_atual) { musica_atual = faixa; musica_pedido = faixa; } }

/* fonte 3x5 propria */
static const char *GLIFOS = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789.,!?:;'-+/() ";
static const unsigned char FONTE[][5] = {
 {2,5,7,5,5},{6,5,6,5,6},{3,4,4,4,3},{6,5,5,5,6},{7,4,6,4,7},
 {7,4,6,4,4},{3,4,5,5,3},{5,5,7,5,5},{7,2,2,2,7},{1,1,1,5,2},
 {5,6,4,6,5},{4,4,4,4,7},{5,7,7,5,5},{5,7,7,7,5},{2,5,5,5,2},
 {6,5,6,4,4},{2,5,5,6,3},{6,5,6,6,5},{3,4,2,1,6},{7,2,2,2,2},
 {5,5,5,5,7},{5,5,5,5,2},{5,5,7,7,5},{5,5,2,5,5},{5,5,2,2,2},
 {7,1,2,4,7},{7,5,5,5,7},{2,6,2,2,7},{6,1,2,4,7},{6,1,2,1,6},
 {5,5,7,1,1},{7,4,6,1,6},{3,4,6,5,2},{7,1,2,2,2},{2,5,2,5,2},
 {2,5,3,1,6},{0,0,0,0,2},{0,0,0,2,4},{2,2,2,0,2},{6,1,2,0,2},
 {0,2,0,2,0},{0,2,0,2,4},{2,2,0,0,0},{0,0,7,0,0},{0,2,7,2,0},
 {1,1,2,4,4},{1,2,2,2,1},{4,2,2,2,4},{0,0,0,0,0}};
/* acentos pt-BR em UTF-8 (C3 xx): letra base + sinal desenhado */
static int acento_de(unsigned char b, char *base) {
  /* 1 agudo 2 grave 3 circunflexo 4 til 5 cedilha */
  switch (b) {
    case 0xA1: case 0x81: *base = 'A'; return 1;
    case 0xA0: case 0x80: *base = 'A'; return 2;
    case 0xA2: case 0x82: *base = 'A'; return 3;
    case 0xA3: case 0x83: *base = 'A'; return 4;
    case 0xA9: case 0x89: *base = 'E'; return 1;
    case 0xAA: case 0x8A: *base = 'E'; return 3;
    case 0xAD: case 0x8D: *base = 'I'; return 1;
    case 0xB3: case 0x93: *base = 'O'; return 1;
    case 0xB4: case 0x94: *base = 'O'; return 3;
    case 0xB5: case 0x95: *base = 'O'; return 4;
    case 0xBA: case 0x9A: *base = 'U'; return 1;
    case 0xA7: case 0x87: *base = 'C'; return 5;
    default: return 0;
  }
}
static void texto(int x, int y, int esc, uint32_t c, const char *t) {
  int pos = 0;
  for (int i = 0; t[i]; i++, pos++) {
    char ch = t[i];
    int acento = 0;
    if ((unsigned char)ch == 0xC3 && t[i + 1]) {
      acento = acento_de((unsigned char)t[i + 1], &ch);
      if (acento) i++;
    }
    if (ch >= 'a' && ch <= 'z') ch -= 32;
    const char *p = strchr(GLIFOS, ch);
    if (!p) continue;
    const unsigned char *g = FONTE[p - GLIFOS];
    for (int r = 0; r < 5; r++) for (int col = 0; col < 3; col++)
      if (g[r] & (4 >> col)) {
        int gx = x + pos * 4 * esc + col * esc, gy = y + r * esc;
        if (esc >= 3) {
          rect(gx + 1, gy, esc - 2, 1, c);
          rect(gx, gy + 1, esc, esc - 2, c);
          rect(gx + 1, gy + esc - 1, esc - 2, 1, c);
        } else rect(gx, gy, esc, esc, c);
      }
    if (acento) { /* sinal acima da letra (cedilha abaixo) */
      int gx = x + pos * 4 * esc, gy = y - 2 * esc;
      if (acento == 1) { rect(gx + esc, gy, esc, esc, c); rect(gx + 2 * esc, gy - esc, esc, esc, c); }
      else if (acento == 2) { rect(gx + esc, gy - esc, esc, esc, c); rect(gx + 2 * esc, gy, esc, esc, c); }
      else if (acento == 3) { rect(gx, gy, esc, esc, c); rect(gx + esc, gy - esc, esc, esc, c);
                              rect(gx + 2 * esc, gy, esc, esc, c); }
      else if (acento == 4) { rect(gx, gy, esc, esc, c); rect(gx + esc, gy - esc, esc, esc, c);
                              rect(gx + 2 * esc, gy, esc, esc, c); }
      else { rect(gx + esc, y + 5 * esc, esc, esc, c); rect(gx, y + 6 * esc, esc, esc, c); }
    }
  }
}
static int texto_larg(int esc, const char *t) {
  int n = 0;
  for (int i = 0; t[i]; i++) if (((unsigned char)t[i] & 0xC0) != 0x80) n++;
  return n * 4 * esc;
}

/* ---------- mundo: salas ---------- */
enum { Z_PRISAO, Z_CAVERNA, Z_BIBLIO, Z_TORRE, Z_ALTAR };
typedef struct { int x, y, w, h; } Ret;
typedef struct {
  const char *nome; int zona;
  int saidas; /* bits: 1 esq 2 dir 4 cima 8 baixo */
  Ret plats[8]; int nplats;
  Ret espinhos[3]; int nesp;
  int vinha_x; /* coluna de vinhas -1 nao */
  int placa_x; const char *placa;
  int estatua_x;
} Sala;
#define P(x,y,w) {x,y,w,1}
static const Sala SALAS[] = {
 /*0*/ {"PRISÃO DO LABIRINTO", Z_PRISAO, 2, {P(3,11,4),P(9,9,4),P(14,11,3)},3, {{0,0,0,0}},0, -1, 4, "O HERÓI ROUBOU MEUS PODERES. VOU SAIR DAQUI!", 2},
 /*1*/ {"CORREDOR DE PEDRA", Z_PRISAO, 1|2|4, {P(2,11,3),P(8,9,4),P(14,11,3),P(9,5,4)},4, {{6,13,3,1}},1, -1, 16, "PEDRAS DE MANA AUMENTAM SUA VIDA MAXIMA.", -1},
 /*2*/ {"SALA DO FOGO", Z_CAVERNA, 1|2, {P(3,11,4),P(8,8,4),P(13,11,4)},3, {{0,0,0,0}},0, 18, 3, "PEGUE O PODER DO FOGO NO ALTAR.", -1},
 /*3*/ {"JARDIM DE VINHAS", Z_CAVERNA, 1|2, {P(2,11,3),P(7,8,3),P(12,11,3),P(15,8,3)},4, {{5,13,4,1}},1, -1, -1, NULL, -1},
 /*4*/ {"ARENA DO GOLEM", Z_CAVERNA, 1|4, {P(2,11,3),P(15,11,3),P(8,8,4),P(9,5,4)},4, {{0,0,0,0}},0, -1, -1, NULL, 2},
 /*5*/ {"SUBIDA DO VENTO", Z_BIBLIO, 8|1, {P(14,11,4),P(9,9,3),P(4,11,3),P(8,5,4)},4, {{6,13,2,1}},1, -1, 16, "TOQUE 2X NA DIREÇÃO PARA CORRER (DASH).", -1},
 /*6*/ {"BIBLIOTECA ANTIGA", Z_BIBLIO, 1|2|4, {P(2,11,4),P(8,8,4),P(14,11,4),P(9,4,4)},4, {{0,0,0,0}},0, -1, 3, "7 LIVRINHOS ESTÃO ESCONDIDOS NO LABIRINTO.", 16},
 /*7*/ {"POÇO PROFUNDO", Z_BIBLIO, 2|4, {P(14,11,4),P(9,9,3),P(4,11,3),P(3,7,3),P(13,7,3),P(8,4,4)},6, {{7,13,5,1}},1, -1, 16, "PULO NA PAREDE: WALLKICK.", -1},
 /*8*/ {"TORRE DA LUA", Z_TORRE, 8|2, {P(2,11,4),P(8,8,4),P(14,11,4)},3, {{0,0,0,0}},0, -1, 3, "A NUVEM DÁ UM AVANÇO NO AR (Y OU R).", 16},
 /*9*/ {"PONTE DO CÉU", Z_TORRE, 1|2, {P(2,11,4),P(14,11,4)},2, {{4,13,12,1}},1, -1, -1, NULL, -1},
 /*10*/{"CAVERNA DO MORCEGO", Z_TORRE, 1|4, {P(2,11,3),P(8,8,4),P(15,11,3),P(9,5,4)},4, {{6,13,7,1}},1, -1, 3, "SEGURE O PULO CAINDO PARA PLANAR.", -1},
 /*11*/{"ALTAR SELADO", Z_ALTAR, 8|1, {P(14,11,4),P(8,8,4),P(2,11,4)},3, {{0,0,0,0}},0, -1, 15, "A PORTA PEDE 6 CAVEIRAS DE CRISTAL.", 16},
 /*12*/{"TRONO DO HERÓI", Z_ALTAR, 2, {P(2,11,3),P(15,11,3),P(8,8,4)},3, {{0,0,0,0}},0, -1, -1, NULL, -1},
 /*13*/{"CELA ESQUECIDA", Z_PRISAO, 8, {P(2,11,4),P(8,8,4),P(14,11,4)},3, {{0,0,0,0}},0, -1, -1, NULL, -1},
 /*14*/{"SÓTÃO EMPOEIRADO", Z_BIBLIO, 8|2, {P(2,11,3),P(7,8,4),P(12,11,3)},3, {{5,13,4,1}},1, -1, -1, NULL, -1},
 /*15*/{"SALA DO FOGO MAIOR", Z_TORRE, 1, {P(14,11,4),P(8,8,4),P(2,11,4)},3, {{6,13,7,1}},1, -1, 15, "FOGO MAIOR: SEGURE B PARA CARREGAR.", -1},
};
#define NSALAS 16
/* vizinhos: [sala][esq,dir,cima,baixo] */
static const int VIZ[NSALAS][4] = {
 {-1,1,-1,-1},{0,2,13,-1},{1,3,-1,-1},{2,4,-1,-1},{3,-1,5,-1},
 {6,-1,-1,4},{7,5,14,-1},{-1,6,8,-1},{-1,9,-1,7},{8,10,-1,-1},
 {9,-1,11,-1},{12,-1,-1,10},{-1,11,-1,-1},{-1,-1,-1,1},
 {-1,15,-1,6},{14,-1,-1,-1}};
/* 9 esferas: 0 fogo 1 dash 2 wallkick 3 nuvem 4 morcego
   5 fogo maior 6 correr 7 pulo alto 8 fantasma */
static const char *PODER_NOME[] = {"ESFERA DO FOGO!","DASH! 2 TOQUES NA DIREÇÃO","WALLKICK! PULE NA PAREDE",
  "NUVEM! AVANÇO NO AR COM Y","MORCEGO! SEGURE PULO E PLANE","FOGO MAIOR! SEGURE B E CARREGUE",
  "CORRER! SEGURE A DIREÇÃO","PULO ALTO! PULE BEM MAIS ALTO","FANTASMA! Y NO CHÃO ATRAVESSA VINHAS"};
typedef struct { int sala, x, y, tipo, id; } Item;
/* tipo: 0 caveira 1 pimenta vermelha 2 esfera 3 mana prata
   4 mana ouro 5 pimenta jalapeno 6 livrinho */
static const Item ITENS[] = {
 {2,10,7,2,0},{4,10,7,2,1},{7,5,10,2,2},{8,10,7,2,3},{10,10,7,2,4},{15,4,10,2,5},
 {1,10,8,2,6},{5,15,10,2,7},{14,15,10,2,8},
 {3,16,7,0,0},{5,10,4,0,1},{13,10,7,0,2},{14,8,7,0,3},{9,10,9,0,4},{6,10,3,0,5},
 {1,3,10,1,0},{6,4,10,1,1},{11,4,10,1,2},{8,4,10,1,3},{3,8,7,1,4},{10,16,10,1,5},
 {13,16,10,5,0},{15,16,10,5,1},
 {0,15,10,3,0},{1,15,10,3,1},{2,4,10,3,2},{3,3,10,3,3},{5,5,10,3,4},{6,15,10,3,5},
 {7,15,6,3,6},{8,15,10,3,7},{9,3,10,3,8},{10,3,10,3,9},{11,15,10,3,10},{13,3,10,3,11},
 {14,3,10,3,12},{15,10,10,3,13},{4,3,10,4,0},{7,4,6,4,1},{9,16,10,4,2},{12,10,7,4,3},
 {0,5,8,6,0},{3,13,10,6,1},{5,10,8,6,2},{6,10,7,6,3},{8,10,10,6,4},{11,8,7,6,5},{13,10,10,6,6}};
#define NITENS 48
/* inimigos: tipo 0 gosma 1 morcego 2 esqueleto 3 aranha */
typedef struct { int sala, x, y, tipo; } Spawn;
static const Spawn SPAWNS[] = {
 {1,12,12,0},{2,15,12,0},{3,9,12,1},{3,14,12,0},{5,5,12,1},{6,10,12,2},
 {6,15,7,1},{7,10,12,3},{8,12,12,1},{9,10,8,1},{10,6,12,1},{11,8,12,2},
 {13,8,12,3},{14,13,12,0},{15,9,12,2},{5,10,12,0},{7,15,6,1},{11,13,7,1}};
#define NSPAWN 18

typedef struct { float x, y, vx, vy; int tipo, hp, vivo, t, dir; float x0; } Ent;
typedef struct { float x, y, vx, vy; int vivo, dano, do_jogador, t; } Tiro;

enum { EST_TITULO, EST_INTRO, EST_JOGO, EST_PAUSA, EST_MORTE, EST_VITORIA, EST_PODER };
static int estado = EST_TITULO, sala = 0;
static float px_, py_, pvx, pvy;
static int pdir = 1, no_chao = 0, hp = 3, hpmax = 3, caveiras = 0;
static int mana = 0, livrinhos = 0, fantasma_t = 0;
static int poderes[9], itens_pegos[NITENS], chefes[3];
static int invuln = 0, dash_t = 0, dash_cd = 0, ar_dash = 1, carga = 0, fogo_cd = 0;
static int dash_nuvem = 0, salto = 0, coyote = 0, buffer_pulo = 0;
static int impulso_t = 0, impulso_dir = 1; static float impulso_vel = 0;
static int ultimo_toque_dir = 0, ultimo_toque_t = -99;
static Entrada ant;
static Ent ents[MAXE]; static int nents = 0;
static Tiro tiros[MAXT];
static int chefe_hp = 0, chefe_max = 0, chefe_id = -1, chefe_t = 0;
static float chefe_x, chefe_y, chefe_vx, chefe_vy;
static char aviso[96]; static int aviso_t = 0;
static int vinha_queimada[NSALAS];
static int tem_save = 0;
static float spawn_x = 48, spawn_y = 190; static int spawn_sala = 0;

static int solido_tile(int tx, int ty) {
  if (tx < 0 || tx >= COLS || ty < 0 || ty >= ROWS) {
    /* aberturas nas bordas conforme saidas */
    const Sala *s = &SALAS[sala];
    if (tx < 0 && (s->saidas & 1) && ty >= 11 && ty <= 13) return 0;
    if (tx >= COLS && (s->saidas & 2) && ty >= 11 && ty <= 13) return 0;
    if (ty < 0 && (s->saidas & 4) && tx >= 8 && tx <= 11) return 0;
    if (ty >= ROWS && (s->saidas & 8) && tx >= 8 && tx <= 11) return 0;
    return 1;
  }
  if (ty == 14) {                               /* chao (abertura p/ baixo) */
    const Sala *s = &SALAS[sala];
    if ((s->saidas & 8) && tx >= 8 && tx <= 11) return 0;
    if (sala == 9 && tx >= 4 && tx <= 15) return 0; /* abismo da ponte */
    return 1;
  }
  if (tx == 0 || tx == COLS - 1 || ty == 0) {   /* paredes/teto com aberturas */
    const Sala *s = &SALAS[sala];
    if (tx == 0 && (s->saidas & 1) && ty >= 11 && ty <= 13) return 0;
    if (tx == COLS - 1 && (s->saidas & 2) && ty >= 11 && ty <= 13) return 0;
    if (ty == 0 && (s->saidas & 4) && tx >= 8 && tx <= 11) return 0;
    return 1;
  }
  const Sala *s = &SALAS[sala];
  for (int i = 0; i < s->nplats; i++) {
    Ret r = s->plats[i];
    if (tx >= r.x && tx < r.x + r.w && ty == r.y) return 1;
  }
  if (s->vinha_x >= 0 && !vinha_queimada[sala] && fantasma_t <= 0 && tx == s->vinha_x && ty >= 8) return 1;
  if (sala == 11 && caveiras < 6 && tx == 1 && ty >= 8) return 1; /* porta selada */
  return 0;
}
static int colide(float x, float y, float w, float h) {
  int x0 = (int)floorf(x / TILE), x1 = (int)floorf((x + w - 1) / TILE);
  int y0 = (int)floorf(y / TILE), y1 = (int)floorf((y + h - 1) / TILE);
  for (int ty = y0; ty <= y1; ty++) for (int tx = x0; tx <= x1; tx++)
    if (solido_tile(tx, ty)) return 1;
  return 0;
}
/* se nasceu dentro de plataforma/parede (porta, spawn, save),
   sobe ate ficar livre; nunca empurra de lado nem atravessa */
static void desenterrar(void) {
  int n = 0;
  while (colide(px_, py_, 14, 19) && n < 120) { py_ -= 0.5f; n++; }
  if (colide(px_, py_, 14, 19)) { px_ = 152; py_ = 120; n = 0;
    while (colide(px_, py_, 14, 19) && n < 120) { py_ -= 0.5f; n++; } }
}
static void entrar_sala(int nova, int lado) {
  sala = nova;
  if (lado == 0) { px_ = 18; py_ = 190; }
  else if (lado == 1) { px_ = MUNDO_W - 34; py_ = 190; }
  else if (lado == 2) { px_ = 152; py_ = 18; pvy = 1; }
  else if (lado == 3) { px_ = 60; py_ = FB_H - 70; pvy = 0; }
  /* sobe pelo buraco e pousa na plataforma da esquerda: no meio
     bateria a cabeca na plataforma central e cairia de volta */
  memset(tiros, 0, sizeof tiros);
  dash_t = dash_nuvem = carga = impulso_t = salto = coyote = buffer_pulo = 0;
  nents = 0;
  for (int i = 0; i < NSPAWN && nents < MAXE; i++) if (SPAWNS[i].sala == sala) {
    Ent *e = &ents[nents++];
    e->x = SPAWNS[i].x * TILE; e->y = SPAWNS[i].y * TILE;
    e->x0 = e->x; e->vx = e->vy = 0; e->tipo = SPAWNS[i].tipo;
    e->hp = e->tipo == 2 ? 4 : 2; e->vivo = 1; e->t = rand() % 60; e->dir = -1;
  }
  chefe_id = -1;
  if (sala == 4 && !chefes[0]) chefe_id = 0;
  if (sala == 10 && !chefes[1]) chefe_id = 1;
  if (sala == 12 && !chefes[2]) chefe_id = 2;
  if (chefe_id >= 0) {
    chefe_max = chefe_hp = chefe_id == 0 ? 18 : chefe_id == 1 ? 24 : 36;
    chefe_x = 240; chefe_y = 160; chefe_vx = chefe_vy = 0; chefe_t = 0;
    snprintf(aviso, sizeof aviso, "%s", chefe_id == 0 ? "GOLEM DE PEDRA!" :
             chefe_id == 1 ? "MAGO DA CAVERNA!" : "O HERÓI! DEVOLVA MEUS PODERES!");
    aviso_t = 150; som(6);
  }
  desenterrar();
  musica(SALAS[sala].zona == Z_ALTAR ? 2 : SALAS[sala].zona >= Z_TORRE ? 1 : 0);
}
static void novo_jogo(void) {
  hp = hpmax = 3; caveiras = 0; mana = 0; livrinhos = 0; fantasma_t = 0;
  memset(poderes, 0, sizeof poderes); memset(itens_pegos, 0, sizeof itens_pegos);
  memset(chefes, 0, sizeof chefes); memset(vinha_queimada, 0, sizeof vinha_queimada);
  spawn_sala = 0; spawn_x = 48; spawn_y = 190;
  entrar_sala(0, 0); px_ = 48; py_ = 190; pvx = pvy = 0; desenterrar();
  estado = EST_INTRO;
}
static const char *SAVE_PATH = "sdmc:/akuji3ds-save.bin";
static int salvar(void) {
  FILE *f = fopen(SAVE_PATH, "wb");
  if (!f) f = fopen("/tmp/akuji3ds-save.bin", "wb");
  if (!f) return 0;
  int dados[8 + 9 + NITENS + 3 + NSALAS];
  dados[0] = 0x414B4A49; dados[1] = sala; dados[2] = hp; dados[3] = hpmax;
  dados[4] = caveiras; dados[5] = spawn_sala;
  dados[6] = (int)spawn_x; dados[7] = (int)spawn_y;
  memcpy(dados + 8, poderes, sizeof poderes);
  memcpy(dados + 17, itens_pegos, sizeof itens_pegos);
  memcpy(dados + 17 + NITENS, chefes, sizeof chefes);
  memcpy(dados + 20 + NITENS, vinha_queimada, sizeof vinha_queimada);
  int ok = fwrite(dados, sizeof dados, 1, f) == 1;
  if (fclose(f) != 0) ok = 0;
  if (ok) tem_save = 1;
  return ok;
}
static int save_valido(const int *dados) {
  if (dados[0] != 0x414B4A49) return 0;
  if (dados[1] < 0 || dados[1] >= NSALAS) return 0;
  if (dados[5] < 0 || dados[5] >= NSALAS) return 0;
  if (dados[6] < 0 || dados[6] > MUNDO_W || dados[7] < 0 || dados[7] > FB_H) return 0;
  return 1;
}
static int carregar(void) {
  FILE *f = fopen(SAVE_PATH, "rb");
  if (!f) f = fopen("/tmp/akuji3ds-save.bin", "rb");
  if (!f) return 0;
  int dados[8 + 9 + NITENS + 3 + NSALAS];
  int ok = fread(dados, sizeof dados, 1, f) == 1 && save_valido(dados);
  fclose(f);
  if (!ok) { tem_save = 0; return 0; }
  memcpy(poderes, dados + 8, sizeof poderes);
  memcpy(itens_pegos, dados + 17, sizeof itens_pegos);
  memcpy(chefes, dados + 17 + NITENS, sizeof chefes);
  memcpy(vinha_queimada, dados + 20 + NITENS, sizeof vinha_queimada);
  for (int i = 0; i < 9; i++) poderes[i] = !!poderes[i];
  for (int i = 0; i < NITENS; i++) /* poder pego = poder na mao */
    if (ITENS[i].tipo == 2 && itens_pegos[i]) poderes[ITENS[i].id] = 1;
  if (poderes[1]) chefes[0] = 1; /* dash so sai depois do golem */
  if (poderes[4]) chefes[1] = 1; /* morcego so sai depois do mago */
  for (int i = 0; i < NITENS; i++) itens_pegos[i] = !!itens_pegos[i];
  for (int i = 0; i < 3; i++) chefes[i] = !!chefes[i];
  for (int i = 0; i < NSALAS; i++) vinha_queimada[i] = !!vinha_queimada[i];
  /* caveiras/vida derivadas dos itens: save editado nao quebra */
  caveiras = 0; mana = 0; livrinhos = 0;
  for (int i = 0; i < NITENS; i++) if (itens_pegos[i]) {
    if (ITENS[i].tipo == 0) caveiras++;
    else if (ITENS[i].tipo == 3) mana += 1;
    else if (ITENS[i].tipo == 4) mana += 10;
    else if (ITENS[i].tipo == 6) livrinhos++;
  }
  hpmax = 3 + mana / 20; if (hpmax > 12) hpmax = 12;
  hp = dados[2] < 1 ? hpmax : dados[2] > hpmax ? hpmax : dados[2];
  spawn_sala = dados[5];
  spawn_x = dados[6] < 16 ? 16 : dados[6] > MUNDO_W - 30 ? MUNDO_W - 30 : dados[6];
  spawn_y = dados[7] < 16 ? 16 : dados[7] > FB_H - 35 ? FB_H - 35 : dados[7];
  entrar_sala(spawn_sala, 0); px_ = spawn_x; py_ = spawn_y; pvx = pvy = 0;
  desenterrar(); invuln = 70;
  estado = EST_JOGO;
  return 1;
}
int motor_iniciar(const char *dir) {
  (void)dir; /* embutido: nao precisa de arquivos */
  srand(12345);
  hp = hpmax = 3; caveiras = 0; mana = 0; livrinhos = 0; fantasma_t = 0;
  memset(poderes, 0, sizeof poderes); memset(itens_pegos, 0, sizeof itens_pegos);
  memset(chefes, 0, sizeof chefes); memset(vinha_queimada, 0, sizeof vinha_queimada);
  spawn_sala = 0; spawn_x = 48; spawn_y = 190;
  invuln = dash_t = dash_cd = carga = fogo_cd = aviso_t = 0; ar_dash = 1;
  dash_nuvem = salto = coyote = buffer_pulo = impulso_t = 0;
  som_i = som_n = 0; musica_atual = musica_pedido = -1;
  memset(&ant, 0, sizeof ant);
  FILE *f = fopen(SAVE_PATH, "rb");
  if (!f) f = fopen("/tmp/akuji3ds-save.bin", "rb");
  tem_save = 0;
  if (f) {
    int dados[8 + 9 + NITENS + 3 + NSALAS];
    tem_save = fread(dados, sizeof dados, 1, f) == 1 && save_valido(dados);
    fclose(f);
  }
  estado = EST_TITULO; sala = 0; px_ = 48; py_ = 190;
  entrar_sala(0, 0); px_ = 48; py_ = 190; desenterrar();
  musica(0);
  return 0;
}
uint32_t *motor_fb(void) { return fb; }
const char *motor_erro(void) { return ""; }
const char *motor_dir_dados(void) { return "embutido"; }
int motor_tem_dados(void) { return 1; }
int motor_musica_pedido(void) { int m = musica_pedido; musica_pedido = -1; return m; }
int motor_som_pedido(void) {
  if (!som_n) return -1;
  int v = som_fila[som_i]; som_i = (som_i + 1) % 16; som_n--; return v;
}
const char *motor_status(void) {
  static char buf[512];
  snprintf(buf, sizeof buf,
    "AKUJI THE DEMON\n%s\nVida %d/%d  Caveiras %d/6  Mana %d\nLivrinhos %d/7\nPoderes: %s%s%s\n%s%s%s%s%s%s\n"
    "D-Pad andar  A pular\nB/X fogo  Y/R nuvem\nSTART pausa  SELECT salvar",
    SALAS[sala].nome, hp, hpmax, caveiras, mana, livrinhos,
    poderes[0] ? "FOGO " : "", poderes[1] ? "DASH " : "",
    poderes[2] ? "WALLKICK " : "", poderes[3] ? "NUVEM " : "",
    poderes[4] ? "MORCEGO " : "", poderes[5] ? "FOGO+ " : "",
    poderes[6] ? "CORRER " : "", poderes[7] ? "PULO-ALTO " : "", poderes[8] ? "FANTASMA" : "");
  return buf;
}
void motor_debug(char *buf, int cap) {
  snprintf(buf, cap, "estado=%d sala=%d x=%.0f y=%.0f hp=%d caveiras=%d mana=%d livrinhos=%d poderes=%d%d%d%d%d%d%d%d%d chefes=%d%d%d",
    estado, sala, px_, py_, hp, caveiras, mana, livrinhos, poderes[0], poderes[1], poderes[2],
    poderes[3], poderes[4], poderes[5], poderes[6], poderes[7], poderes[8], chefes[0], chefes[1], chefes[2]);
}

/* ---------- desenho: pixel arte detalhada ---------- */
/* Arte propria desenhada pixel a pixel (sprites em mapas de texto,
   tiles texturizados e fundos por zona), embutida no executavel.
   Nenhum asset do jogo original. */
static uint32_t mistura(uint32_t a, uint32_t b, int t) { /* t 0..255 */
  int r = (int)(a >> 24) + ((int)(b >> 24) - (int)(a >> 24)) * t / 255;
  int g = (int)((a >> 16) & 255) + ((int)((b >> 16) & 255) - (int)((a >> 16) & 255)) * t / 255;
  int bl = (int)((a >> 8) & 255) + ((int)((b >> 8) & 255) - (int)((a >> 8) & 255)) * t / 255;
  return C(r, g, bl);
}
static void pxa(int x, int y, uint32_t c, int alfa) { /* alfa 0..255 */
  x += desloc;
  if (x < 0 || x >= FB_W || y < clip_y0 || y >= clip_y1 || y < 0 || y >= FB_H
      || alfa <= 0) return;
  if (alfa >= 248) { fb[y * FB_W + x] = c; return; }
  /* transparencia lisa e limpa: luz, neblina e sombra suaves,
     sem pontinhos de dithering (pedido do Guigo) */
  fb[y * FB_W + x] = mistura(fb[y * FB_W + x], c, alfa);
}
/* mistura lisa pontual */
static void pxm(int x, int y, uint32_t c, int alfa) {
  x += desloc;
  if (x < 0 || x >= FB_W || y < clip_y0 || y >= clip_y1 || y < 0 || y >= FB_H)
    return;
  fb[y * FB_W + x] = mistura(fb[y * FB_W + x], c, alfa);
}
static void rect_a(int x, int y, int w, int h, uint32_t c, int alfa) {
  for (int j = y; j < y + h; j++) for (int i = x; i < x + w; i++) pxa(i, j, c, alfa);
}
static unsigned hash2(int x, int y) {
  unsigned h = (unsigned)x * 374761393u + (unsigned)y * 668265263u;
  h = (h ^ (h >> 13)) * 1274126177u;
  return h ^ (h >> 16);
}
/* superficie limpa: a variacao vem das formas desenhadas (bisel,
   estrato, sombra, faceta), nunca de grao/pontinhos aleatorios */
static uint32_t tex(int x, int y, uint32_t c, int forca) {
  (void)x; (void)y; (void)forca;
  return c;
}
/* degrade vertical limpo em faixas lisas de cor (sem pontinhos) */
static void grad_limpo(int x, int y, int w, int h, uint32_t ct, uint32_t cb) {
  for (int j = 0; j < h; j++)
    rect(x, y + j, w, 1, mistura(ct, cb, h > 1 ? j * 255 / (h - 1) : 0));
}
/* acabamento claro e colorido como o classico de PC: levanta
   as sombras, satura as cores, SEM vinheta escura por cima */
static void acabamento(void) {
  for (int y = 0; y < FB_H; y++) for (int x = 0; x < FB_W; x++) {
    uint32_t c = fb[y * FB_W + x];
    int r = (int)(c >> 24), g = (int)((c >> 16) & 255), b = (int)((c >> 8) & 255);
    int lum = (r * 3 + g * 5 + b * 2) / 10;
    r = lum + (r - lum) * 5 / 4; g = lum + (g - lum) * 5 / 4; b = lum + (b - lum) * 5 / 4;
    r = r * 13 / 10 + 26; g = g * 13 / 10 + 24; b = b * 13 / 10 + 22;
    r = r < 0 ? 0 : r > 255 ? 255 : r;
    g = g < 0 ? 0 : g > 255 ? 255 : g;
    b = b < 0 ? 0 : b > 255 ? 255 : b;
    fb[y * FB_W + x] = C(r, g, b);
  }
}
static void brilho(int cx, int cy, int raio, uint32_t c, int alfa) {
  for (int y = cy - raio; y <= cy + raio; y++)
    for (int x = cx - raio; x <= cx + raio; x++) {
      int dx = x - cx, dy = y - cy, d2 = dx * dx + dy * dy;
      if (d2 < raio * raio) { /* queda suave, sem borda de disco */
        int t = (raio * raio - d2) * 255 / (raio * raio);
        pxa(x, y, c, alfa * (t * t * (765 - 2 * t) / 65025) / 255);
      }
    }
}
static void sombra_chao(int cx, int y, int w) {
  for (int i = -w; i <= w; i++) {
    int a = 122 - abs(i) * 122 / (w + 1);
    pxa(cx + i, y, C(8, 4, 16), a);
    pxa(cx + i, y + 1, C(8, 4, 16), a / 2);
  }
}
/* formas suaves estilo SNES/Mega Drive: nada de bloco quadrado */
static void elipse(int cx, int cy, int rx, int ry, uint32_t c) {
  for (int j = -ry; j <= ry; j++) {
    int larg = (int)(rx * sqrtf(1.0f - (float)(j * j) / (ry * ry + 1)));
    rect(cx - larg, cy + j, larg * 2 + 1, 1, c);
  }
}
static void elipse_a(int cx, int cy, int rx, int ry, uint32_t c, int alfa) {
  /* elipse translucida com borda suave (luz, neblina, sombra):
     alfa cai ate zero na borda, sem disco chapado nem pontinhos */
  for (int j = -ry; j <= ry; j++) for (int i = -rx; i <= rx; i++) {
    float d2 = (float)(i * i) / (rx * rx + 1) + (float)(j * j) / (ry * ry + 1);
    if (d2 >= 1.0f) continue;
    float t = 1.0f - d2;
    pxa(cx + i, cy + j, c, (int)(alfa * t * t * (3.0f - 2.0f * t)));
  }
}
static void rect_redondo(int x, int y, int w, int h, int r, uint32_t c) {
  if (r > h / 2) r = h / 2;
  if (r > w / 2) r = w / 2;
  for (int j = 0; j < h; j++) {
    int corte = 0;
    if (j < r) corte = r - (int)sqrtf((float)(r * r - (r - j) * (r - j)));
    if (j >= h - r) { int d = j - (h - r - 1); corte = r - (int)sqrtf((float)(r * r - d * d)); }
    rect(x + corte, y + j, w - corte * 2, 1, c);
  }
}
static void rect_redondo_a(int x, int y, int w, int h, int r, uint32_t c, int alfa) {
  if (r > h / 2) r = h / 2;
  if (r > w / 2) r = w / 2;
  for (int j = 0; j < h; j++) {
    int corte = 0;
    if (j < r) corte = r - (int)sqrtf((float)(r * r - (r - j) * (r - j)));
    if (j >= h - r) { int d = j - (h - r - 1); corte = r - (int)sqrtf((float)(r * r - d * d)); }
    rect_a(x + corte, y + j, w - corte * 2, 1, c, alfa);
  }
}

/* ---- formas organicas 16 bits: curva, pedra, folha, arco ---- */
static void linha_curva(int x0, int y0, int x1, int y1, int curva, int gros, uint32_t c) {
  for (int i = 0; i <= 24; i++) {
    float t = i / 24.0f;
    int x = (int)(x0 + (x1 - x0) * t);
    int y = (int)(y0 + (y1 - y0) * t + sinf(t * 3.14159f) * curva);
    elipse(x, y, gros, gros, c);
  }
}
static void pedra(int x, int y, int w, int h, uint32_t c, unsigned sem) {
  for (int j = 0; j < h; j++) {
    float t = (float)j / h;
    int rec = (int)(sinf(t * 3.14159f) * -2) + (j < 3 ? 3 - j : 0) + (j > h - 4 ? j - (h - 4) : 0);
    int onda = (int)(sinf((x + j * 7 + (int)(sem % 13)) * 0.35f) * 1.5f);
    int tom = j < h / 3 ? 26 - j * 4 : (j - h / 3) * 7;
    { uint32_t linha = mistura(c, j < h / 3 ? C(255,255,255) : C(0,0,0),
                                tom < 0 ? 0 : tom > 120 ? 120 : tom);
      for (int i = 0; i < w - rec * 2; i++) {
        uint32_t c2 = tex(x + rec + onda + i, y + j, linha, 15);
        if (j == 1) c2 = mistura(c2, C(255, 255, 255), 70);      /* bisel de luz */
        if (j == h - 2) c2 = mistura(c2, C(0, 0, 0), 80);       /* sombra de baixo */
        px(x + rec + onda + i, y + j, c2);
      } }
    /* contorno forte da pedra: laterais e topo/fundo bem marcados */
    px(x + rec + onda, y + j, mistura(c, C(0,0,0), 155));
    px(x + rec + onda + (w - rec * 2) - 1, y + j, mistura(c, C(0,0,0), 155));
    if (j == 0 || j == h - 1)
      rect(x + rec + onda, y + j, w - rec * 2, 1, mistura(c, C(0,0,0), 135));
  }
  rect_a(x + 4, y + 2, w - 10, 2, mistura(c, C(255,255,255), 90), 130);
  rect_a(x + 3, y + 3, 2, h - 7, mistura(c, C(255,255,255), 70), 110);
  rect_a(x + 4, y + h - 4, w - 9, 2, mistura(c, C(0,0,0), 110), 140);
  rect_a(x + w - 5, y + 4, 2, h - 8, mistura(c, C(0,0,0), 90), 120);
  /* musgo na base em manchas limpas (clusters), sem salpicos */
  if (w > 26 && h > 14) {
    int mx = x + 8 + (hash2(x, y) % (w - 20));
    elipse(mx, y + h - 4, 6, 2, mistura(c, C(62, 138, 76), 105));
    elipse(mx - 3, y + h - 5, 4, 2, mistura(c, C(86, 168, 92), 90));
    elipse(mx + 5, y + h - 5, 3, 1, mistura(c, C(48, 116, 64), 95));
  }
  /* marcas de cinzel: risquinhos curtos e limpos */
  for (int i = 0; i < 3; i++) {
    int cx2 = x + 6 + (hash2(x + i * 3, y) % (w > 18 ? w - 16 : 2));
    int cy2 = y + 5 + (hash2(x, y + i * 3) % (h > 12 ? h - 11 : 2));
    rect(cx2, cy2, 4, 1, mistura(c, C(0,0,0), 72));
    rect(cx2, cy2 + 1, 4, 1, mistura(c, C(255,255,255), 42));
  }
  if (hash2(x, y) % 3 == 0 && w > 20 && h > 14) {
    int rx = x + 6 + (hash2(x * 2, y) % (w - 14));
    for (int j = 2; j < h - 3; j++) {
      rx += (hash2(rx, y + j) % 3) - 1;
      px(rx, y + j, mistura(c, C(10, 8, 22), 130));
      px(rx + 1, y + j, mistura(c, C(255, 255, 255), 34));
    }
  }
}
static void folha(int x, int y, int dir, uint32_t c) {
  elipse(x + dir * 2, y + 1, 5, 3, mistura(c, C(0,0,0), 155));
  elipse(x + dir * 2, y + 1, 4, 2, mistura(c, C(0,0,0), 95));
  elipse(x + dir * 2, y, 4, 2, c);
  elipse(x + dir * 4, y - 1, 2, 1, mistura(c, C(255,255,255), 85));
  linha_curva(x - dir, y + 1, x + dir * 5, y - 1, dir, 0,
              mistura(c, C(255,255,255), 65));
  px(x, y + 1, mistura(c, C(0,0,0), 80));
}
static void arco(int cx, int cy, int rx, int ry, int gros, uint32_t c) {
  for (int i = 0; i <= 90; i++) {
    float a = 3.14159f * i / 90.0f;
    elipse(cx + (int)(cosf(a) * rx), cy - (int)(sinf(a) * ry), gros, gros, c);
  }
}
/* ---- detalhe 16 bits bonito e limpo: recorte, xadrez e brilho ----
   Linguagem visual dos classicos de plataforma (colina recortada,
   chao xadrez, nuvem fofa com contorno, cor viva com luz em cima
   e sombra embaixo), sem pontinhos, arte 100% propria. */
static void florzinha(int x, int y, uint32_t petala) {
  elipse(x - 2, y, 1, 1, petala); elipse(x + 2, y, 1, 1, petala);
  elipse(x, y - 2, 1, 1, petala); elipse(x, y + 2, 1, 1, petala);
  elipse(x - 1, y - 1, 1, 1, mistura(petala, C(255,255,255), 70));
  elipse(x + 1, y + 1, 1, 1, mistura(petala, C(0,0,0), 50));
  px(x, y, C(255, 232, 140));
}
static void arbusto(int x, int y, int w, uint32_t c) {
  /* massa de folhas limpa: montinhos em camadas de cor (sombra
     embaixo, luz em cima) com folhinhas desenhadas, sem salpicos */
  uint32_t esc = mistura(c, C(4, 18, 10), 150);
  uint32_t meio = mistura(c, C(0, 0, 0), 36);
  uint32_t claro = mistura(c, C(255, 255, 220), 62);
  for (int b = -4; b <= w + 4; b += 10) {
    int r = 8 + (hash2(x + b, y) % 4);
    elipse(x + b, y + 2, r, r - 2, esc);
  }
  for (int b = -2; b <= w + 2; b += 10) {
    int r = 7 + (hash2(x + b + 5, y) % 4);
    elipse(x + b, y - 2, r, r - 2, meio);
    elipse(x + b - 2, y - 5, r - 3, r - 5, c);
    elipse(x + b - 3, y - 7, r - 5 > 1 ? r - 5 : 2, 2, claro);
  }
  rect(x - 8, y + 3, w + 17, 4, esc);
  for (int b = 0; b <= w; b += 13)
    folha(x + b + (hash2(x + b, y + 3) % 5), y - 8 - (hash2(x + b, y + 7) % 4),
          (b / 13) % 2 ? 1 : -1, claro);
}
static void nuvem_fofa(int x, int y, int esc, uint32_t c) {
  /* nuvem de pixel arte limpa: fileiras em degraus, base reta,
     topo claro e barriga em faixas lisas de sombra */
  static const int perfil[12] = {3, 6, 9, 11, 13, 14, 15, 15, 14, 13, 11, 8};
  uint32_t escuro = mistura(c, C(24, 28, 78), 150);
  for (int r = 0; r < 12; r++) {
    int meia = perfil[r] * esc;
    for (int i = -meia; i <= meia; i++) {
      int qx = x + i, qy = y + (r - 7) * esc;
      uint32_t c2;
      if (i == -meia || i == meia || r == 11) c2 = escuro;          /* contorno */
      else if (r < 3) c2 = mistura(c, C(255, 255, 255), 96 - r * 26);
      else if (r > 9) c2 = mistura(c, C(24, 28, 78), 96);
      else if (r > 8) c2 = mistura(c, C(24, 28, 78), 52);
      else c2 = tex(qx, qy, c, 7);
      for (int k = 0; k < esc; k++) px(qx, qy + k, c2);
    }
  }
}
static void xadrez_faixa(int y, int h, uint32_t c1, uint32_t c2) {
  for (int j = 0; j < h; j++) for (int x = -OX; x < FB_W - OX; x++) {
    int q = ((x + OX) / 8 + j / 8) % 2;
    uint32_t c = mistura(q ? c1 : c2, j < 3 ? C(255,255,255) : C(0,0,0),
                         j < 3 ? 60 - j * 18 : 26 + j * 7);
    c = tex(x, y + j, c, 13);
    if ((x + OX) % 8 == 0 || j % 8 == 0) c = mistura(c, C(10, 8, 24), 105);
    px(x, y + j, c);
  }
  rect_a(-OX, y, FB_W, 2, C(255, 255, 255), 90);
}
static void estrela_brilho(int x, int y, uint32_t c) {
  px(x, y, C(255,255,255));
  pxa(x - 1, y, c, 200); pxa(x + 1, y, c, 200);
  pxa(x, y - 1, c, 200); pxa(x, y + 1, c, 200);
  pxa(x - 2, y, c, 90); pxa(x + 2, y, c, 90);
  pxa(x, y - 2, c, 90); pxa(x, y + 2, c, 90);
}
static void gema(int x, int y, uint32_t c) {
  for (int j = -6; j <= 6; j++) { /* contorno escuro do losango */
    int lg0 = 6 - abs(j);
    rect(x - lg0, y + j, lg0 * 2 + 1, 1, C(24, 12, 34));
  }
  for (int j = -5; j <= 5; j++) {
    int lg = 5 - abs(j);
    rect(x - lg, y + j, lg, 1, mistura(c, C(255,255,255), 100));
    rect(x, y + j, lg + 1, 1, mistura(c, C(0,0,0), 55));
  }
  px(x - 1, y - 3, C(255,255,255));
}
static void painel(int x, int y, int w, int h) {
  /* pergaminho de castelo: bordas onduladas, enrolamentos nas pontas */
  rect_redondo_a(x + 4, y + 7, w, h, 14, C(0, 0, 0), 105);
  for (int j = 0; j < h; j++) {
    float t = (float)j / h;
    int barriga = (int)(sinf(t * 3.14159f) * 5);
    int corte = j < 9 ? (9 - j) * (9 - j) / 5 : j > h - 10 ? (j - (h - 10)) * (j - (h - 10)) / 5 : 0;
    uint32_t c = mistura(C(64, 42, 96), C(30, 19, 54), j * 255 / h);
    rect(x - barriga + corte, y + j, w + barriga * 2 - corte * 2, 1, c);
  }
  rect_a(x + 12, y + 12, w - 24, 2, C(255, 236, 200), 26); /* luz limpa */
  rect_a(x + 12, y + h - 14, w - 24, 2, C(8, 5, 20), 34);  /* sombra limpa */
  rect(x + 9, y + 7, w - 18, 1, C(196, 154, 80));   /* moldura fina */
  rect(x + 9, y + h - 8, w - 18, 1, C(140, 106, 54));
  rect(x + 9, y + 7, 1, h - 15, C(170, 130, 68));
  rect(x + w - 10, y + 7, 1, h - 15, C(140, 106, 54));
  for (int i = 0; i <= 48; i++) {
    float t = i / 48.0f;
    int xx = x + (int)(t * w);
    int onda = (int)(sinf(t * 12.56f) * 2);
    elipse(xx, y + 2 + onda, 4, 3, C(20, 10, 32));
    elipse(xx, y + h - 3 - onda, 4, 3, C(20, 10, 32));
    elipse(xx, y + 2 + onda, 3, 2, C(224, 182, 96));
    elipse(xx, y + h - 3 - onda, 3, 2, C(190, 148, 72));
  }
  for (int j = 4; j < h - 4; j += 3) {
    int barriga = (int)(sinf((float)j / h * 3.14159f) * 5);
    elipse(x - barriga + 2, y + j, 3, 3, C(20, 10, 32));
    elipse(x + w + barriga - 3, y + j, 3, 3, C(20, 10, 32));
    elipse(x - barriga + 2, y + j, 2, 2, C(214, 172, 92));
    elipse(x + w + barriga - 3, y + j, 2, 2, C(214, 172, 92));
  }
  const int cx[4] = {x + 2, x + w - 3, x + 2, x + w - 3};
  const int cy[4] = {y + 3, y + 3, y + h - 4, y + h - 4};
  for (int i = 0; i < 4; i++) {
    elipse(cx[i], cy[i], 6, 5, C(150, 112, 56));
    elipse(cx[i], cy[i], 4, 3, C(226, 190, 108));
    elipse(cx[i], cy[i], 2, 2, C(120, 86, 40));
    px(cx[i], cy[i], C(255, 240, 180));
  }
  for (int i = 10; h > 44 && i < w - 8; i += 11) { /* recorte dourado */
    elipse(x + i, y + 5, 4, 3, C(238, 198, 110));
    elipse(x + i, y + h - 6, 4, 3, C(196, 154, 76));
    px(x + i - 1, y + 4, C(255, 248, 210));
  }
  rect_a(x + 12, y + 10, w - 24, 1, C(255, 220, 170), 52);
  rect_a(x + 12, y + h - 11, w - 24, 1, C(20, 10, 40), 70);
  rect_a(x + 14, y + 7, w - 28, 2, C(205, 180, 250), 55);
}
static void texto_s(int x, int y, int esc, uint32_t c, const char *t) {
  if (esc >= 2) /* titulo grande: contorno escuro em volta toda */
    for (int oy = -1; oy <= 1; oy++) for (int ox = -1; ox <= 1; ox++)
      if (ox || oy) texto(x + ox * 2, y + oy * 2, esc, C(18, 8, 28), t);
  texto(x + esc, y + esc, esc, C(18, 8, 28), t);
  texto(x, y, esc, c, t);
}
static void texto_cs(int y, int esc, uint32_t c, const char *t) {
  texto_s((MUNDO_W - texto_larg(esc, t)) / 2, y, esc, c, t);
}

/* sprites em mapa de texto: '.' = transparente */
typedef struct { char ch; uint32_t c; } Pal;
static void blit(int x, int y, const char *const *rows, int h, int w, int flip,
                 const Pal *pal, int npal, int esc) {
  /* traco forte: silhueta escura 1px atras do sprite inteiro,
     estilo sprite classico bem contornado (personagem, inimigo,
     chefe, item e icone do HUD) */
  for (int r = 0; r < h; r++) {
    const char *linha0 = rows[r];
    for (int col = 0; linha0[col] && col < w; col++) {
      if (linha0[col] == '.' || linha0[col] == ' ') continue;
      int dx0 = flip ? (w - 1 - col) : col;
      rect(x + dx0 * esc - 1, y + r * esc - 1, esc + 2, esc + 2, C(22, 9, 30));
    }
  }
  for (int r = 0; r < h; r++) {
    const char *linha = rows[r];
    for (int col = 0; linha[col] && col < w; col++) {
      char ch = linha[col];
      if (ch == '.' || ch == ' ') continue;
      uint32_t c = 0; int achou = 0;
      for (int i = 0; i < npal; i++) if (pal[i].ch == ch) { c = pal[i].c; achou = 1; break; }
      if (!achou) continue;
      int dx = flip ? (w - 1 - col) : col;
      char esq_c = col > 0 ? linha[col - 1] : '.';
      char dir_c = col + 1 < w && linha[col + 1] ? linha[col + 1] : '.';
      char cima_c = r > 0 && col < (int)strlen(rows[r - 1]) ? rows[r - 1][col] : '.';
      char baixo_c = r + 1 < h && col < (int)strlen(rows[r + 1]) ? rows[r + 1][col] : '.';
      int v_esq = esq_c == '.' || esq_c == ' ', v_dir = dir_c == '.' || dir_c == ' ';
      int v_cima = cima_c == '.' || cima_c == ' ', v_baixo = baixo_c == '.' || baixo_c == ' ';
      for (int sy = 0; sy < esc; sy++) for (int sx = 0; sx < esc; sx++) {
        int luz = (h - r) * 42 / h + (w - col) * 16 / w
                + (esc - sy) * 9 / esc + (esc - sx) * 4 / esc;
        uint32_t c2 = luz > 34 ? mistura(c, C(255, 255, 255), luz - 34)
                               : mistura(c, C(10, 4, 20), (34 - luz) * 3 / 2);
        if (r > h * 3 / 5)  /* sombra limpa na parte de baixo */
          c2 = mistura(c2, C(10, 5, 24), 16);
        if (v_cima && sy == 0) c2 = mistura(c2, C(255,255,255), 66); /* luz de borda */
        if (v_esq && sx == 0) c2 = mistura(c2, C(255,240,230), 40);
        if (esc >= 2 && sy == esc - 1 && v_baixo) c2 = mistura(c2, C(8,4,20), 72);
        if (esc >= 2 && sx == 0 && v_esq) c2 = mistura(c2, C(255,255,255), 30);
        int canto = esc >= 2 && ((sx == 0 && sy == 0 && v_esq && v_cima) ||
                    (sx == esc - 1 && sy == 0 && v_dir && v_cima) ||
                    (sx == 0 && sy == esc - 1 && v_esq && v_baixo) ||
                    (sx == esc - 1 && sy == esc - 1 && v_dir && v_baixo));
        if (canto) pxa(x + dx * esc + sx, y + r * esc + sy, c2, 70);
        else px(x + dx * esc + sx, y + r * esc + sy, c2);
      }
    }
  }
}
#define PALETA(...) (const Pal[]){__VA_ARGS__}, (int)(sizeof((const Pal[]){__VA_ARGS__}) / sizeof(Pal))

/* Akuji: demonio rosa, chifres creme, cabelo magenta, vestido roxo,
   asinha de morcego e rabo com ponta de espada. 26x22 + pernas. */
static const char *const AKUJI_CORPO[] = {
"  YY                  YY",
" YYYK                KYYY",
"  YK    KKKKKKKKKK    KY",
"       KMMMMMMMMMMK",
"  KK  KMMmmmmmmmmMMK  KK",
" KPPK KMPPPPPPPPPPMK KPPK",
" KPPpKMPppppppppppPMKpPPK",
"  KK  PppppppppppppP  KK",
"     PpKEEKppppKEEKpP",
"     PpKEWKppppKWEKpP",
"     PppBBppppppBBppP",
"      PpppppKKpppppP",
"       PppppWWppppP",
"        PPPPPPPPPP",
"   A   KVVVVVVVVVVK  pp",
"  AAA KVvVVGGGGVVvVK pp",
" AaaA KVvVVVGGVVVvVKpP",
"  AA  KVVVVVVVVVVVVK",
"      KvVVVVVVVVVVvK",
"     KVVVVVVVVVVVVVVK",
"    KVvVVvVVvVVvVVvVK",
"    KKKKKKKKKKKKKKKKK",
};
static const char *const AKUJI_PERNAS[4][6] = {
{"      PP        PP","      Pp        pP","      Pp        pP",
 "     KPPK      KPPK","    KPPPPK    KPPPPK","    KKKKK      KKKKK"},
{"     PP          PP","    Pp            pP","   Pp              pP",
 "  KPPK            KPPK"," KPPPPK          KPPPPK"," KKKKK            KKKKK"},
{"        PP    PP","         Pp  pP","          PppP",
 "         KPPPPK","        KPPPPPPK","        KKKKKKKK"},
{"      PP        PP","     Pp          pP","    Pp            pP",
 "   KPPK          KPPK","  KPPPPK        KPPPPK","  KKKKK          KKKKK"},
};
static void desenhar_akuji(int x, int y, int dir, int andando) {
  /* x,y = canto do sprite 26x28 (pes em y+28) */
  int passo = andando ? (frame_n / 6) % 3 : 0;
  int no_ar = !no_chao && estado == EST_JOGO;
  int bob = andando ? ((frame_n / 6) % 2) : (frame_n / 24) % 2;
  if (no_ar) bob = 0;
  /* rabo curvo com ponta de espada, atras */
  uint32_t rabo = C(217, 95, 146), rabo_d = C(150, 50, 100);
  int rx = dir > 0 ? x + 2 : x + 23;
  for (int i = 0; i < 9; i++) {
    int tx = rx - dir * i, ty = y + 20 - i / 2 + ((frame_n / 8 + i) % 2);
    elipse(tx, ty, 3, 3, C(84, 26, 54)); /* contorno do rabo */
    elipse(tx, ty, 2, 2, i % 2 ? rabo : rabo_d);
  }
  int pxp = rx - dir * 10, pyp = y + 14;
  elipse(pxp + 1, pyp + 1, 2, 2, rabo_d);
  for (int k = 0; k < 4; k++) px(pxp + (dir > 0 ? -k : 3 + k), pyp + 1, rabo);
  /* asinha batendo quando no ar */
  if (no_ar && (frame_n / 4) % 2) y -= 1;
  static const Pal pal[] = {
    {'K',0},{'Y',0},{'M',0},{'m',0},{'P',0},{'p',0},{'E',0},{'W',0},
    {'B',0},{'V',0},{'v',0},{'G',0},{'A',0},{'a',0}};
  Pal p[14]; memcpy(p, pal, sizeof p);
  p[0].c = C(32, 12, 40);   p[1].c = C(255, 240, 200); p[2].c = C(196, 74, 158);
  p[3].c = C(140, 44, 116); p[4].c = C(255, 179, 209); p[5].c = C(255, 143, 184);
  p[6].c = C(40, 16, 48);   p[7].c = C(255, 255, 255); p[8].c = C(255, 110, 160);
  p[9].c = C(116, 58, 168); p[10].c = C(78, 36, 120);  p[11].c = C(255, 210, 90);
  p[12].c = C(84, 44, 120); p[13].c = C(140, 92, 180);
  blit(x, y + bob, AKUJI_CORPO, 22, 26, dir < 0, p, 14, 1);
  blit(x, y + 22, AKUJI_PERNAS[no_ar ? 3 : passo], 6, 26, dir < 0, p, 14, 1);
  /* detalhe fino: brilho do cabelo, fivela, vestido e asinha */
  int yy = y + bob;
  px(x + 9, yy + 3, C(255, 190, 230)); px(x + 10, yy + 3, C(255, 190, 230));
  px(x + 15, yy + 3, C(255, 190, 230)); px(x + 8, yy + 4, C(240, 130, 200));
  px(x + 17, yy + 4, C(240, 130, 200));
  px(x + 12, yy + 15, C(255, 248, 200)); /* fivela brilhando */
  if ((frame_n / 16) % 2) { px(x + 8, yy + 18, C(220, 180, 255)); px(x + 17, yy + 20, C(220, 180, 255)); }
  px(x + (dir > 0 ? 25 : 0), yy + 8, C(255, 210, 235)); /* luz de borda */
  px(x + (dir > 0 ? 24 : 1), yy + 12, C(255, 190, 225));
  /* traco fino: mechas, chifre listrado, dobra do vestido, asa */
  linha_curva(x + 8, yy + 3, x + 6, yy + 9, -1, 0, C(255, 170, 220));
  linha_curva(x + 13, yy + 2, x + 12, yy + 8, 1, 0, C(255, 170, 220));
  linha_curva(x + 18, yy + 3, x + 20, yy + 9, 1, 0, C(150, 52, 124));
  px(x + 2, yy + 1, C(214, 188, 150)); px(x + 23, yy + 1, C(214, 188, 150));
  linha_curva(x + 9, yy + 16, x + 7, yy + 21, -1, 0, C(70, 34, 112));
  linha_curva(x + 13, yy + 17, x + 13, yy + 21, 1, 0, C(168, 110, 220));
  linha_curva(x + 17, yy + 16, x + 19, yy + 21, 1, 0, C(70, 34, 112));
  for (int i = 0; i < 5; i++) px(x + 6 + i * 4, yy + 21, C(255, 220, 150));
  int ax = dir > 0 ? x + 3 : x + 22;
  linha_curva(ax, yy + 14, ax - dir * 3, yy + 17, dir, 0, C(176, 128, 220));
  if ((frame_n / 12) % 3 == 0) estrela_brilho(x + 21, yy + 5, C(255, 190, 230));
}

/* ---------- fundos por zona ---------- */
static void tocha(int tx, int ty, int semente) {
  int f = (frame_n / 5 + semente) % 3;
  elipse_a(tx + 2, ty - 4, 36, 30, C(255, 140, 55), 34); /* luz na parede */
  brilho(tx + 2, ty - 6, 26, C(255, 150, 60), 42);
  linha_curva(tx + 2, ty, tx + 2, ty + 12, 1, 2, C(96, 62, 34));
  elipse(tx + 2, ty + 11, 4, 2, C(70, 44, 24));
  elipse(tx + 2, ty - 2, 6, 3, C(60, 40, 26));
  elipse(tx + 2, ty - 3, 5, 2, C(96, 68, 40));
  /* chama em gota animada, balancando */
  int bal = (f == 1) ? 1 : 0;
  elipse(tx + 2 + bal, ty - 8 - f, 6, 7 + f, C(138, 42, 16)); /* contorno da chama */
  elipse(tx + 2 + bal, ty - 8 - f, 5, 6 + f, C(255, 120, 28));
  elipse(tx + 2 + bal, ty - 9 - f, 4, 5 + f, C(255, 160, 40));
  elipse(tx + 2 + bal, ty - 10 - f, 2, 4 + f, C(255, 196, 80));
  elipse(tx + 2, ty - 7, 2, 3, C(255, 230, 140));
  px(tx + 2, ty - 6, C(255, 252, 220));
  if ((frame_n + semente * 17) % 23 == 0) px(tx + 2, ty - 18 - f, C(255, 200, 110));
}
/* camada extra: neblina, raios, reflexos e miudezas por zona */
static void fundo_detalhe(int z) {
  /* neblina baixa em faixas onduladas */
  for (int f = 0; f < 3; f++) {
    int base_y = 192 + f * 14;
    for (int x = -20; x < FB_W + 20; x += 34) {
      int yy = base_y + (int)(sinf((x + frame_n / 3 + f * 60) * 0.045f) * 3);
      elipse_a(x + (frame_n / 6 + f * 17) % 34, yy, 24, 4, C(210, 220, 255), 40 + f * 22);
    }
  }
  /* pendurados no topo: vinhas/correntes nas bordas e no meio */
  for (int i = 0; i < 7; i++) {
    int hx = 18 + i * 62 + (hash2(i, z) % 20);
    int comp = 16 + (hash2(i, z + 9) % 30);
    for (int j = 0; j < comp; j += 3) {
      int sway = (int)(sinf((frame_n + j * 4 + i * 50) * 0.05f) * 2);
      px(hx + sway, 16 + j, z == 1 ? C(70, 170, 96) : C(110, 110, 132));
      if (j % 9 == 0) px(hx + sway + 1, 16 + j, z == 1 ? C(130, 230, 150) : C(170, 170, 196));
    }
  }
  if (z == 0) { /* raios de luar entrando pela janela gradeada */
    for (int j = 0; j < 78; j++)
      rect_a(178 + OX - j / 2, 108 + j, 52, 1, C(170, 190, 255), 20);
  } else if (z == 1) { /* pocinhas refletindo os cristais */
    for (int i = 0; i < 6; i++) {
      int cx = 36 + i * 66 + (hash2(i, 61) % 20);
      brilho(cx, 222, 20, i % 2 ? C(120, 240, 255) : C(200, 150, 255), 34);
      elipse_a(cx, 221, 17, 3, C(190, 245, 255), 70);
      elipse_a(cx, 223, 10, 1, C(255, 255, 255), 60);
    }
  } else if (z == 2) { /* lamparinas penduradas */
    for (int i = 0; i < 3; i++) {
      int cx = 66 + i * 134, f = (frame_n / 5 + i) % 3;
      linha_curva(cx, 14, cx, 44, 2, 1, C(60, 44, 28));
      brilho(cx, 52, 34, C(255, 190, 100), 42);
      elipse(cx, 44, 7, 3, C(70, 50, 30));
      elipse(cx, 51, 6, 7, C(255, 196, 96));
      elipse(cx, 50 - f, 3, 5, C(255, 240, 190));
      elipse(cx, 58, 5, 2, C(70, 50, 30));
    }
  } else if (z == 3) { /* colina da frente, pinheiros e estrela cadente */
    for (int x = 0; x < FB_W; x++) {
      int alt = 20 + (int)(sinf(x * 0.017f + 2.0f) * 9);
      rect(x, 214 - alt, 1, alt, C(18, 24, 56));
    }
    for (int i = 0; i < 9; i++) {
      int tx = 14 + i * 48 + (hash2(i, 71) % 18), ty = 196 + (hash2(i, 73) % 8);
      elipse(tx, ty - 14, 5, 7, C(14, 38, 44));
      elipse(tx, ty - 7, 7, 7, C(16, 44, 48));
      elipse(tx, ty - 1, 9, 6, C(18, 50, 52));
      linha_curva(tx, ty, tx, ty + 6, 1, 2, C(30, 20, 26));
    }
    int ciclo = frame_n % 360;
    if (ciclo < 42) { /* estrela cadente */
      int sx = 320 - ciclo * 5, sy = 30 + ciclo * 2;
      for (int k = 0; k < 14; k++) pxa(sx + k * 2, sy - k, C(255, 255, 255), 220 - k * 14);
    }
  } else { /* altar: fileiras de velas e raios do vitral */
    for (int j = 0; j < 84; j++)
      rect_a(150 + OX + j / 3, 112 + j, 64, 1, C(255, 170, 180), 16);
    for (int i = 0; i < 10; i++) {
      int cx = 24 + i * 40 + (hash2(i, 81) % 10), f = (frame_n / 5 + i) % 3;
      brilho(cx, 210, 15, C(255, 190, 100), 36);
      elipse(cx, 220, 4, 2, C(210, 196, 170));
      rect_redondo(cx - 2, 210, 5, 10, 2, C(244, 236, 214));
      elipse(cx, 205 - f, 3, 5, C(255, 180, 70));
      px(cx, 205 - f, C(255, 250, 220));
    }
  }
}
static void fundo(void) {
  int z = SALAS[sala].zona;
  uint32_t topo = z == 0 ? C(96, 120, 196) : z == 1 ? C(64, 150, 130) : z == 2 ? C(150, 104, 58) :
                  z == 3 ? C(84, 150, 240) : C(190, 96, 140);
  uint32_t baixo = z == 0 ? C(170, 180, 230) : z == 1 ? C(140, 210, 160) : z == 2 ? C(214, 170, 110) :
                   z == 3 ? C(190, 226, 255) : C(244, 180, 200);
  grad_limpo(0, 0, FB_W, FB_H, topo, baixo);
  if (z == 0) { /* prisao: pedras grandes irregulares, nichos em arco */
    rect_a(0, 0, FB_W, FB_H, C(18, 15, 34), 48);
    int yy = 8;
    for (int linha = 0; yy < FB_H; linha++) {
      int alt = 24 + (hash2(linha, 3) % 12);
      int xx = -20 - (hash2(linha, 5) % 30);
      while (xx < FB_W) {
        int larg = 46 + (hash2(xx, linha) % 34);
        uint32_t c = mistura(C(78, 68, 116), C(112, 100, 150), (hash2(xx, yy) % 5) * 36);
        pedra(xx + 2, yy + 2, larg - 4, alt - 4, c, hash2(xx, yy));
        if (hash2(xx, yy * 3) % 8 == 0) /* rachadura torta */
          linha_curva(xx + 10, yy + 5, xx + 16, yy + alt - 6, 4, 1, C(30, 26, 50));
        if (yy > 170 && hash2(xx, yy) % 3 == 0) /* musgo escorrendo */
          for (int k = 0; k < 5; k++) folha(xx + 8 + k * 6, yy + alt - 5, k % 2 ? 1 : -1, C(54, 104, 66));
        xx += larg;
      }
      yy += alt;
    }
    /* nichos em arco nas laterais com sombra de estatua */
    for (int i = 0; i < 2; i++) {
      int nx = i ? FB_W - 58 : 18;
      elipse(nx + 20, 92, 22, 34, C(26, 22, 48));
      rect(nx - 2, 92, 44, 92, C(26, 22, 48));
      arco(nx + 20, 92, 23, 35, 3, C(96, 86, 128));
      rect(nx - 4, 92, 5, 92, C(84, 76, 114)); rect(nx + 39, 92, 5, 92, C(64, 58, 92));
      brilho(nx + 20, 150, 26, C(255, 180, 90), 36);
      pedra(nx + 6, 168, 28, 10, C(84, 76, 114), 4);
      rect_redondo(nx + 17, 150, 7, 18, 3, C(244, 236, 214));
      elipse(nx + 20, 144, 4, 7, C(255, 170, 60));
      elipse(nx + 20, 146, 2, 4, C(255, 232, 150));
    }
    int wx = 140 + OX, wy = 40; /* janela alta em arco com lua */
    brilho(wx + 20, wy + 36, 64, C(150, 170, 255), 26);
    elipse(wx + 20, wy + 18, 27, 30, C(84, 76, 112));
    rect(wx - 7, wy + 18, 54, 62, C(84, 76, 112));
    elipse(wx + 20, wy + 19, 21, 24, C(18, 25, 66));
    for (int j = 0; j < 58; j++) {
      int rec = j < 4 ? 8 - j * 2 : 0;
      rect(wx + rec, wy + 20 + j, 40 - rec * 2, 1,
           mistura(C(15, 21, 60), C(56, 68, 126), j * 255 / 58));
    }
    elipse(wx + 12, wy + 30, 10, 11, C(96, 104, 150));
    elipse(wx + 12, wy + 30, 9, 10, C(248, 242, 210));
    elipse(wx + 9, wy + 27, 3, 3, C(228, 220, 188));
    elipse(wx + 16, wy + 35, 2, 2, C(228, 220, 188));
    for (int i = 0; i < 14; i++) px(wx + (hash2(i, 3) % 38), wy + 8 + (hash2(i, 9) % 42), C(255, 255, 230));
    arco(wx + 20, wy + 19, 24, 27, 3, C(112, 102, 146));
    for (int i = 0; i < 4; i++) /* grades levemente arqueadas */
      linha_curva(wx + 4 + i * 11, wy - 2, wx + 4 + i * 11, wy + 78, i < 2 ? -2 : 2, 2, C(30, 26, 46));
    linha_curva(wx - 2, wy + 40, wx + 42, wy + 40, 3, 2, C(30, 26, 46));
    elipse(wx + 20, wy + 82, 30, 5, C(92, 82, 122)); /* peitoril curvo */
    elipse(wx + 20, wy + 80, 26, 3, C(126, 116, 160));
    for (int i = 0; i < 2; i++) {
      int cx = 76 + OX + i * 168;
      for (int j = 0; j < 9; j++) {
        elipse(cx + (j % 2), 18 + j * 6, 3, 4, C(110, 110, 128));
        elipse(cx + (j % 2), 18 + j * 6, 1, 2, C(38, 38, 52));
      }
      elipse(cx, 74, 6, 5, C(84, 84, 100));
    }
    tocha(62 + OX, 84, 1); tocha(252 + OX, 84, 2);
  } else if (z == 1) { /* caverna: camadas onduladas de rocha */
    for (int camada = 0; camada < 7; camada++) {
      int base = 22 + camada * 32;
      uint32_t c = mistura(C(34, 70, 64), C(78, 118, 98), camada * 30);
      for (int x = 0; x < FB_W; x++) {
        int onda = (int)(sinf(x * 0.025f + camada * 1.7f) * 7 + sinf(x * 0.008f + camada) * 5);
        int tom = (int)(sinf(x * 0.03f + camada * 2.0f) * 14) + 14;
        for (int j = 0; j < 34; j++)
          px(x, base + onda + j, tex(x, base + onda + j, mistura(c, C(0,0,0), tom + j * 2), 12));
        px(x, base + onda, mistura(c, C(190, 255, 220), 90));
        if (hash2(x, camada * 7) % 29 == 0) /* fenda escura descendo */
          for (int j = 1; j < 9; j++) pxm(x, base + onda + j, C(6, 16, 14), 150);
      }
    }
    for (int i = 0; i < 15; i++) { /* estalactites curvas */
      int sx = 10 + i * 28 + (hash2(i, 1) % 12), comp = 24 + (hash2(i, 2) % 38);
      for (int j = 0; j < comp; j++) {
        float t = (float)j / comp;
        int larg = (int)(11 * (1 - t) * (1 - t)) + 1;
        int curva = (int)(sinf(t * 2.2f + i) * 3);
        { uint32_t cc = mistura(C(66, 96, 84), C(32, 52, 48), j * 255 / comp);
          for (int i = 0; i < larg; i++) {
            uint32_t c2 = tex(sx + curva - larg / 2 + i, 12 + j, cc, 14);
            if (i > larg * 2 / 3) c2 = mistura(c2, C(0, 0, 0), 74);  /* faceta sombra */
            if (j % 7 == 6) c2 = mistura(c2, C(0, 0, 0), 52);        /* anel da pedra */
            px(sx + curva - larg / 2 + i, 12 + j, c2);
          } }
        px(sx + curva - larg / 2, 12 + j, C(168, 214, 192));
      }
      if ((frame_n / 20 + i) % 5 == 0) px(sx, 14 + comp, C(200, 245, 235));
    }
    for (int i = 0; i < 9; i++) { /* estalagmites no fundo */
      int sx = 22 + i * 48 + (hash2(i, 4) % 16), alt = 18 + (hash2(i, 6) % 22);
      for (int j = 0; j < alt; j++) {
        int larg = 2 + j * 10 / alt;
        rect(sx - larg / 2, 224 - alt + j, larg, 1, mistura(C(58, 88, 76), C(30, 50, 46), j * 6));
      }
    }
    for (int i = 0; i < 8; i++) { /* cristais em losango facetado */
      int cx = 30 + i * 54 + (hash2(i, 4) % 18), cy = 198 + (hash2(i, 6) % 14);
      uint32_t cc = i % 2 ? C(120, 240, 255) : C(200, 150, 255);
      brilho(cx, cy, 22, cc, 44);
      for (int j = -16; j <= 8; j++) {
        int lg = j < -4 ? (j + 16) / 2 : 6 - (j + 4) / 3;
        if (lg < 0) lg = 0;
        rect(cx - lg, cy + j, lg, 1, mistura(cc, C(255,255,255), 90));
        rect(cx, cy + j, lg + 1, 1, mistura(cc, C(0,0,0), 55));
      }
      elipse(cx - 9, cy - 1, 3, 7, mistura(cc, C(0, 0, 0), 60));
      elipse(cx + 9, cy - 3, 3, 8, mistura(cc, C(255, 255, 255), 50));
      for (int j = -14; j <= 6; j++) px(cx, cy + j, C(255, 255, 255));
      linha_curva(cx - 5, cy + 2, cx, cy - 9, 1, 0, mistura(cc, C(255,255,255), 130));
      linha_curva(cx + 5, cy + 3, cx + 1, cy - 6, -1, 0, mistura(cc, C(0,0,0), 90));
      elipse(cx, cy + 9, 11, 3, C(52, 76, 68)); /* base de rocha limpa */
      elipse(cx - 4, cy + 8, 6, 2, C(72, 100, 88));
      px(cx, cy - 12, C(255, 255, 255));
    }
    for (int i = 0; i < 10; i++) {
      int mx = 22 + i * 40 + (hash2(i, 8) % 14), my = 216;
      elipse(mx + 3, my + 3, 3, 5, C(232, 220, 196));
      elipse(mx + 3, my - 2, 8, 5, C(206, 76, 96));
      elipse(mx + 1, my - 4, 4, 2, C(236, 118, 136));
      px(mx + 1, my - 3, C(255, 240, 230)); px(mx + 6, my - 2, C(255, 240, 230));
      px(mx - 3, my - 4, C(255, 240, 230)); px(mx + 9, my - 4, C(255, 240, 230));
      for (int i = -6; i <= 6; i += 2) px(mx + 3 + i, my + 2, C(196, 172, 150));
      rect(mx + 5, my + 3, 1, 5, C(196, 180, 154));
    }
    for (int i = 0; i < 7; i++) /* vagalumes da caverna, globinhos limpos */
      if (((frame_n / 12) + i) % 3 == 0)
        elipse_a(hash2(i, 41) % FB_W, 56 + (hash2(i, 43) % 128), 3, 3,
                 C(170, 255, 210), 64);
    tocha(70 + OX, 92, 3); tocha(244 + OX, 92, 4);
  } else if (z == 2) { /* biblioteca: estantes em arco, livros inclinados */
    for (int x = 0; x < FB_W; x += 26) { /* parede de madeira com veios */
      rect(x, 0, 26, FB_H, mistura(C(52, 36, 22), C(0,0,0), (hash2(x, 1) % 4) * 16));
      linha_curva(x + 8, 0, x + 6, FB_H, 3, 1, C(66, 46, 28));
      linha_curva(x + 18, 0, x + 20, FB_H, -3, 1, C(42, 28, 17));
      rect(x, 0, 1, FB_H, C(30, 19, 11));
      elipse(x + 13, 40 + (hash2(x, 2) % 150), 3, 4, C(40, 26, 15));
      elipse(x + 13, 40 + (hash2(x, 2) % 150), 1, 2, C(24, 15, 9));
    }
    for (int s = 0; s < 6; s++) {
      int sx = OX - 62 + s * 78;
      elipse(sx + 30, 52, 36, 24, C(64, 42, 24)); /* topo em arco */
      rect(sx - 6, 52, 72, 168, C(64, 42, 24));
      elipse(sx + 30, 54, 30, 19, C(38, 25, 15));
      rect(sx, 54, 60, 162, C(38, 25, 15));
      arco(sx + 30, 54, 33, 21, 3, C(104, 72, 40));
      for (int pr = 0; pr < 4; pr++) {
        int py = 62 + pr * 40;
        int bx = sx + 3;
        while (bx < sx + 52) {
          int larg = 5 + (hash2(bx, pr + s * 9) % 5);
          int alt = 24 + (hash2(bx * 2, pr) % 9);
          uint32_t c = (uint32_t[]){C(150, 52, 58), C(52, 96, 140), C(62, 140, 84),
            C(170, 128, 52), C(116, 66, 150), C(176, 96, 52)}[hash2(bx, pr * 3 + s) % 6];
          int inclina = (hash2(bx, pr * 7) % 9 == 0) ? 3 : 0;
          for (int j = 0; j < alt; j++) {
            int off = inclina * j / alt;
            rect(bx + off, py + 32 - alt + j, larg, 1,
                 mistura(c, j < 4 ? C(255,255,255) : C(0,0,0), j < 4 ? 46 : 30 + j));
          }
          elipse(bx + larg / 2 + inclina, py + 32 - alt + 1, larg / 2, 2,
                 mistura(c, C(255,255,255), 80)); /* lombada redonda */
          rect(bx + 1, py + 36 - alt, larg - 2, 2, C(232, 210, 150));
          for (int j = 0; j < alt; j++) { /* luz/sombra e faixas da lombada */
            px(bx + inclina * j / alt, py + 32 - alt + j, mistura(c, C(255,255,255), 74));
            px(bx + larg - 1 + inclina * j / alt, py + 32 - alt + j, mistura(c, C(0,0,0), 96));
            if (j == 5 || j == alt - 6)
              rect(bx + inclina * j / alt, py + 32 - alt + j, larg, 1, C(232, 198, 120));
          }
          if (hash2(bx, pr) % 4 == 0) px(bx + larg / 2, py + 44 - alt, C(255, 240, 200));
          bx += larg + 1 + inclina;
        }
        /* prateleira com leve barriga */
        for (int i = 0; i < 66; i++) {
          int sag = (int)(sinf(i * 3.14159f / 66) * 2);
          rect(sx - 3 + i, py + 32 + sag, 1, 5, tex(sx + i, py + sag, C(92, 62, 36), 16));
          px(sx - 3 + i, py + 32 + sag, C(158, 112, 64));
          pxm(sx - 3 + i, py + 38 + sag, C(10, 6, 4), 120); /* sombra sob a prateleira */
        }
      }
      elipse(sx + 30, 220, 34, 6, C(84, 56, 32));
    }
    rect_a(0, 0, FB_W, FB_H, C(20, 12, 8), 40);
    for (int i = 0; i < 3; i++) {
      int cx = 56 + OX + i * 104, f = (frame_n / 5 + i) % 3;
      brilho(cx, 70, 30, C(255, 180, 90), 40);
      elipse(cx, 78, 5, 3, C(150, 112, 56));
      rect_redondo(cx - 3, 70, 6, 10, 3, C(244, 236, 214));
      elipse(cx, 65 - f, 3, 5, C(255, 170, 60));
      elipse(cx, 66 - f, 1, 3, C(255, 226, 140));
    }
  } else if (z == 3) { /* torre: ceu, lua, montanhas curvas, castelo */
    for (int i = 0; i < 80; i++) {
      int sx = hash2(i, 11) % FB_W, sy = 14 + (hash2(i, 13) % 150);
      int tw = ((frame_n / 18) + i) % 4;
      px(sx, sy, tw ? C(230, 236, 255) : C(140, 150, 210));
      if (i % 13 == 0) { px(sx - 1, sy, C(160, 170, 230)); px(sx + 1, sy, C(160, 170, 230));
                         px(sx, sy - 1, C(160, 170, 230)); }
    }
    brilho(262 + OX, 58, 54, C(220, 228, 255), 42);
    elipse(262 + OX, 58, 22, 22, C(80, 90, 150));
    elipse(262 + OX, 58, 21, 21, C(248, 242, 210));
    elipse(253 + OX, 52, 4, 4, C(226, 218, 188));
    elipse(269 + OX, 66, 5, 5, C(226, 218, 188));
    elipse(256 + OX, 68, 3, 3, C(234, 226, 198));
    elipse(255 + OX, 50, 8, 6, C(255, 252, 235));
    elipse_a(274 + OX, 62, 13, 17, C(96, 104, 160), 105); /* sombra da lua */
    for (int i = 0; i < 4; i++) {
      int cx = ((hash2(i, 21) % 440) + frame_n / (6 + i * 2)) % 460 - 40;
      int cy = 42 + i * 27;
      nuvem_fofa(cx + 30, cy, 1, C(112, 122, 186));
    }
    nuvem_fofa(52, 66, 1, C(150, 168, 238));
    nuvem_fofa(150, 40, 1, C(170, 188, 250));
    nuvem_fofa(348, 96, 1, C(140, 160, 232));
    nuvem_fofa(238, 118, 1, C(128, 148, 224));
    for (int col = 0; col < 3; col++) { /* colina recortada limpa */
      int cx = 44 + col * 158, cy = 190 - (col % 2) * 16, r = 62 - col * 7;
      elipse(cx, cy, r, r / 2, C(44, 88, 92));
      elipse(cx, cy - 4, r - 4, r / 2 - 3, C(66, 132, 110));
      elipse(cx - r / 3, cy - r / 3, r / 3, 5, C(116, 196, 150));
      for (int i = 0; i < 5; i++) /* folhinhas em cluster na colina */
        folha(cx - r / 2 + i * (r / 4), cy - r / 4 + (i % 2) * 5,
              i % 2 ? 1 : -1, C(96, 178, 138));
    }
    for (int camada = 0; camada < 2; camada++) { /* montanhas em camadas */
      uint32_t c = camada ? C(40, 52, 108) : C(58, 72, 134);
      for (int x = 0; x < FB_W; x++) {
        int alt = (camada ? 52 : 34) + (int)(sinf(x * 0.021f + camada * 2) * 15 +
                                              sinf(x * 0.007f + camada) * 11);
        for (int j = 0; j < alt; j++)
          px(x, 202 - alt + j, tex(x, 202 - alt + j,
             mistura(c, C(0,0,0), j * 90 / (alt + 1)), 11));
        px(x, 202 - alt, mistura(c, C(220, 232, 255), 110));
        if (alt > 58 && hash2(x, camada) % 3) /* neve no pico */
          px(x, 203 - alt, C(240, 246, 255));
      }
    }
    /* castelo longe com telhados conicos */
    int kx = 30 + OX;
    for (int j = 0; j < 62; j++) { int rec = j / 12;
      rect(kx + rec, 126 + j, 20 - rec * 2, 1, C(24, 28, 66)); }
    for (int j = 0; j < 20; j++) { int lg = 2 + j;
      rect(kx + 10 - lg / 2, 106 + j, lg, 1, C(112, 52, 84)); }
    px(kx + 10, 100, C(255, 90, 110));
    for (int j = 0; j < 8; j++) rect(kx + 11, 100 + j, 8 - j, 1, C(255, 90, 110));
    elipse(kx + 10, 142, 3, 5, C(255, 220, 150));
    elipse(kx + 10, 162, 3, 5, C(255, 220, 150));
    for (int j = 0; j < 40; j++) rect(kx + 26 + j / 16, 148 + j, 12 - j / 8, 1, C(20, 24, 58));
    for (int j = 0; j < 14; j++) { int lg = 2 + j;
      rect(kx + 32 - lg / 2, 134 + j, lg, 1, C(96, 46, 76)); }
    elipse(kx + 32, 164, 2, 4, C(255, 220, 150));
  } else { /* altar: pedras irregulares, rosacea, pilares, estandartes */
    int yy = 6;
    for (int linha = 0; yy < FB_H; linha++) {
      int alt = 26 + (hash2(linha, 7) % 10);
      int xx = -24 - (hash2(linha, 9) % 28);
      while (xx < FB_W) {
        int larg = 52 + (hash2(xx, linha) % 32);
        uint32_t c = mistura(C(104, 58, 88), C(140, 82, 116), (hash2(xx, yy) % 5) * 34);
        pedra(xx + 2, yy + 2, larg - 4, alt - 4, c, hash2(xx, yy));
        xx += larg;
      }
      yy += alt;
    }
    int vx = 160 + OX, vy = 86; /* rosacea: vitral circular */
    brilho(vx, vy, 62, C(255, 150, 170), 32);
    elipse(vx, vy, 42, 42, C(104, 76, 66));
    for (int j = -38; j <= 38; j++) for (int i = -38; i <= 38; i++) {
      int d2 = i * i + j * j;
      if (d2 > 38 * 38) continue;
      float ang = atan2f((float)j, (float)i);
      int setor = (int)((ang + 3.14159f) / 0.785f);
      int anel = d2 > 26 * 26 ? 2 : d2 > 13 * 13 ? 1 : 0;
      uint32_t c = (setor + anel) % 3 == 0 ? C(196, 64, 96) :
                   (setor + anel) % 3 == 1 ? C(94, 84, 196) : C(242, 184, 84);
      px(vx + i, vy + j, mistura(c, C(30, 16, 40), (hash2(i / 5, j / 5) % 4) * 26));
    }
    for (int j = -34; j <= 34; j++) for (int i = -34; i <= 34; i++) {
      if (i * i + j * j > 36 * 36) continue;
      if (i + j > -16 && i + j < -4) pxm(vx + i, vy + j, C(255, 246, 230), 46);
      if (j > 22) pxm(vx + i, vy + j, C(20, 10, 30), 52);
    }
    for (int k = 0; k < 8; k++) { /* raios de chumbo da rosacea */
      float a = k * 0.785f;
      linha_curva(vx, vy, vx + (int)(cosf(a) * 38), vy + (int)(sinf(a) * 38), 0, 1, C(42, 28, 38));
    }
    for (int k = 0; k <= 140; k++) { /* aneis de chumbo do vitral */
      float a = k * 6.28318f / 140;
      px(vx + (int)(cosf(a) * 26), vy + (int)(sinf(a) * 26), C(42, 28, 38));
      px(vx + (int)(cosf(a) * 13), vy + (int)(sinf(a) * 13), C(42, 28, 38));
    }
    elipse(vx, vy, 13, 13, C(255, 226, 160)); /* lua no centro */
    elipse(vx + 5, vy - 3, 10, 10, C(196, 64, 96));
    arco(vx, vy, 42, 42, 3, C(34, 20, 30));
    arco(vx, vy, 41, 41, 3, C(140, 104, 88));
    for (int i = 0; i < 2; i++) { /* pilares afunilados com capitel */
      int pxp = 34 + OX + i * 236;
      for (int j = 0; j < 176; j++) {
        int rec = j < 20 ? (20 - j) / 4 : j > 156 ? (j - 156) / 4 : 0;
        rect(pxp + rec, 34 + j, 18 - rec * 2, 1,
             mistura(C(104, 80, 92), C(70, 52, 66), j * 120 / 176));
        rect(pxp + 3 + rec, 34 + j, 3, 1, C(172, 144, 158));
        px(pxp + 8 + rec, 34 + j, C(84, 64, 76));   /* caneluras */
        px(pxp + 12 + rec, 34 + j, C(150, 122, 134));
        if (j % 22 == 0) rect_a(pxp + rec, 34 + j, 18 - rec * 2, 2, C(50, 38, 48), 90);
      }
      elipse(pxp + 9, 30, 15, 7, C(148, 118, 128));
      elipse(pxp + 9, 214, 15, 7, C(128, 100, 110));
      int bx = i ? pxp - 30 : pxp + 24; /* estandarte ondulado */
      for (int j = 0; j < 62; j++) {
        int onda = (int)(sinf(j * 0.16f + frame_n * 0.05f + i * 2) * 3);
        int larg = j > 48 ? 22 - (j - 48) * 22 / 14 : 22;
        rect(bx + onda + (22 - larg) / 2, 42 + j, larg, 1,
             mistura(C(158, 38, 62), C(104, 24, 44), j * 3));
      }
      rect(bx - 2, 38, 26, 4, C(214, 172, 92));
      elipse(bx + 11, 62, 6, 6, C(255, 226, 160)); /* lua do estandarte */
      elipse(bx + 14, 60, 5, 5, C(158, 38, 62));
    }
    tocha(88 + OX, 104, 5); tocha(224 + OX, 104, 6);
  }
  { /* chao xadrez colorido atras das plataformas */
    uint32_t x1 = z == 1 ? C(52, 128, 104) : z == 2 ? C(150, 104, 60) :
                  z == 3 ? C(96, 120, 210) : z == 4 ? C(168, 84, 118) : C(116, 100, 170);
    uint32_t x2 = z == 1 ? C(34, 92, 76) : z == 2 ? C(110, 74, 42) :
                  z == 3 ? C(64, 84, 164) : z == 4 ? C(126, 58, 90) : C(82, 70, 132);
    xadrez_faixa(224, 16, x1, x2);
  }
  fundo_detalhe(z);
}

static void primeiro_plano(void) {
  int z = SALAS[sala].zona;
  uint32_t verde = z == 1 ? C(52, 168, 104) : z == 2 ? C(128, 104, 58) :
                   z == 3 ? C(88, 150, 150) : z == 4 ? C(168, 84, 118) : C(84, 164, 104);
  arbusto(-OX - 8, 236, 34, verde);
  arbusto(FB_W - OX - 26, 236, 34, verde);
  florzinha(-OX + 8, 231, C(255, 150, 200));
  florzinha(-OX + 24, 234, C(255, 220, 130));
  florzinha(FB_W - OX - 10, 231, C(170, 230, 255));
  florzinha(FB_W - OX - 26, 234, C(255, 150, 200));
  for (int i = 0; i < 12; i++) { /* tufinhos na frente do chao */
    int gx = -OX + 12 + i * 34 + (hash2(i, z) % 14);
    if (gx > FB_W - OX - 30 && gx < FB_W - OX) continue;
    linha_curva(gx, 240, gx - 3, 231, -1, 1, mistura(verde, C(255,255,255), 40));
    linha_curva(gx + 3, 240, gx + 6, 232, 1, 1, verde);
  }
  if ((frame_n / 16) % 4 == 0) estrela_brilho(30, 218, C(255, 240, 190));
  if ((frame_n / 16 + 2) % 4 == 0) estrela_brilho(292, 214, C(190, 240, 255));
}

/* ---------- tiles texturizados ---------- */
static void desenhar_tiles(void) {
  int z = SALAS[sala].zona;
  uint32_t pedra_c = z == 1 ? C(70, 98, 84) : z == 2 ? C(110, 82, 52) : z == 3 ? C(76, 88, 140) :
                     z == 4 ? C(118, 64, 88) : C(94, 84, 124);
  uint32_t topo_c = z == 1 ? C(104, 190, 116) : z == 2 ? C(186, 142, 88) : z == 3 ? C(160, 178, 232) :
                    z == 4 ? C(224, 130, 158) : C(168, 158, 208);
  uint32_t escuro = mistura(pedra_c, C(0, 0, 0), 115);
  /* sombra suave projetada */
  for (int ty = 0; ty < ROWS; ty++) for (int tx = 0; tx < COLS; tx++)
    if (solido_tile(tx, ty) && !solido_tile(tx, ty + 1))
      elipse_a(tx * TILE + 8, (ty + 1) * TILE + 4, 10, 3, C(6, 4, 14), 60);
  for (int ty = 0; ty < ROWS; ty++) for (int tx = 0; tx < COLS; tx++) {
    if (!solido_tile(tx, ty)) continue;
    int x = tx * TILE, y = ty * TILE;
    int exp_topo = !solido_tile(tx, ty - 1);
    int exp_esq = !solido_tile(tx - 1, ty);
    int exp_dir = !solido_tile(tx + 1, ty);
    int exp_baixo = !solido_tile(tx, ty + 1);
    uint32_t base = mistura(pedra_c, C(255, 255, 255), (hash2(tx, ty) % 4) * 13);
    base = mistura(base, C(0, 0, 0), (hash2(tx * 5, ty) % 3) * 15);
    /* corpo organico: barriga no meio, afunila nas bordas expostas,
       ponta de rocha embaixo de plataforma flutuante */
    for (int j = 0; j < TILE + (exp_baixo && ty < ROWS - 1 ? 6 : 0); j++) {
      float t = (float)j / TILE;
      int rec_esq = 0, rec_dir = 0;
      int rec_topo = exp_topo && j < 4 ? 4 - j : 0;
      int rec_fundo = exp_baixo && j > 11 ? j - 9 : 0;
      if (exp_esq) rec_esq = rec_topo > rec_fundo ? rec_topo : rec_fundo;
      if (exp_dir) rec_dir = rec_topo > rec_fundo ? rec_topo : rec_fundo;
      if (j >= TILE) { /* ponta pendurada */
        int k = j - TILE;
        rec_esq += k * 2; rec_dir += k * 2;
        if (TILE - rec_esq - rec_dir <= 2) break;
      }
      int onda = (int)(sinf((y + j) * 0.5f + tx * 1.3f) * 1.2f);
      uint32_t c = mistura(base, j < 6 ? C(255,255,255) : C(0,0,0),
                           j < 6 ? 30 - j * 5 : (int)(t * 78));
      for (int i = rec_esq; i < TILE - rec_dir; i++) {
        uint32_t c2 = c;
        if (j == 6 || j == 12) /* estrato limpo da rocha */
          c2 = mistura(c2, C(8, 6, 18), 46);
        px(x + i + onda, y + j, c2);
      }
      if (exp_esq) { px(x + rec_esq + onda - 1, y + j, mistura(base, C(0,0,0), 165));
                     px(x + rec_esq + onda, y + j, mistura(base, C(255,255,255), 120));
                     px(x + rec_esq + 1 + onda, y + j, mistura(base, C(255,255,255), 55)); }
      if (exp_dir) { px(x + TILE - rec_dir + onda, y + j, mistura(base, C(0,0,0), 165));
                     px(x + TILE - rec_dir - 1 + onda, y + j, escuro);
                     px(x + TILE - rec_dir - 2 + onda, y + j, mistura(base, C(0,0,0), 70)); }
    }
    /* facetas diagonais de rocha, sem junta de tijolo */
    linha_curva(x + 2, y + 12, x + 9, y + 4, 2, 1, mistura(base, C(0,0,0), 66));
    if (hash2(tx, ty) % 2)
      linha_curva(x + 8, y + 14, x + 14, y + 7, -2, 1, mistura(base, C(255,255,255), 44));
    if (hash2(tx * 13, ty * 7) % 3 == 0) /* mancha limpa de luz na rocha */
      elipse(x + 5 + (hash2(tx, ty) % 7), y + 9, 4, 2,
             mistura(base, C(255, 255, 255), 34));
    if (hash2(tx * 17, ty * 3) % 6 == 0) /* musgo com folhinhas */
      for (int k = 0; k < 3; k++)
        folha(x + 4 + k * 4, y + 8 + (k % 2) * 3, k % 2 ? 1 : -1, C(58, 132, 74));
    if (exp_topo) { /* tampo: laminas de grama, terra e pedrinhas */
      for (int i = -1; i < TILE + 1; i++) {
        int alt = 3 + (hash2(x + i * 3, ty * 7) % 4);
        int rec = (i < 0 || i >= TILE) ? 2 : 0;
        for (int k = 0; k < alt - rec; k++) {
          uint32_t gc = mistura(topo_c, k == alt - rec - 1 ? C(255,255,255) : C(0,0,0),
                                k == alt - rec - 1 ? 105 : 24 + k * 16);
          gc = tex(x + i, y - k, gc, 18);
          px(x + i, y + 2 - k + rec, gc);            /* lamina de grama */
        }
        if (hash2(x + i, ty) % 5 == 0)               /* lamina mais alta torta */
          px(x + i + (hash2(i, ty) % 2 ? 1 : -1), y - alt + rec,
             mistura(topo_c, C(255,255,255), 90));
      }
      for (int i = 0; i < TILE; i++) {               /* terra sob a grama */
        px(x + i, y + 3, tex(x + i, y + 3, mistura(topo_c, C(74, 50, 34), 150), 20));
        px(x + i, y + 4, tex(x + i, y + 4, mistura(topo_c, C(52, 36, 26), 165), 20));
      }
      rect(x, y + 5, TILE, 1, mistura(topo_c, C(0,0,0), 140)); /* sombra sob o tampo */
      elipse_a(x + 8, y + 7, 9, 2, C(10, 6, 20), 95);
      if (z == 1 || z == 0 || z == 3) {
        if (hash2(tx, ty * 3) % 7 == 0)
          florzinha(x + 8, y - 4, hash2(tx, ty) % 2 ? C(255, 150, 200) : C(255, 220, 130));
      }
      if (z == 2) /* veio de madeira no tampo */
        linha_curva(x, y + 3, x + 15, y + 2, 1, 1, C(140, 98, 56));
    }
  }
  /* vinhas penduradas com folhas balancando */
  for (int ty = 0; ty < ROWS; ty++) for (int tx = 0; tx < COLS; tx++)
    if (solido_tile(tx, ty) && !solido_tile(tx, ty + 1) && ty < ROWS - 2 &&
        hash2(tx * 11, ty * 3) % 3 == 0) {
      int vx2 = tx * TILE + 4 + (hash2(tx, ty) % 9);
      int comp = 10 + (hash2(tx * 5, ty) % 16);
      for (int k = 0; k < comp; k++) {
        int ox2 = (int)(sinf(k * 0.45f + frame_n * 0.04f + tx) * 2.5f);
        px(vx2 + ox2, (ty + 1) * TILE + 4 + k, C(52, 128, 70));
        if (k % 5 == 2) folha(vx2 + ox2, (ty + 1) * TILE + 4 + k, k % 10 < 5 ? 1 : -1,
                              C(92, 190, 108));
      }
    }
  const Sala *s = &SALAS[sala];
  for (int i = 0; i < s->nesp; i++) { /* espinhos de osso curvados */
    Ret r = s->espinhos[i];
    elipse(r.x * TILE + r.w * TILE / 2, (r.y + 1) * TILE - 2, r.w * TILE / 2, 3, C(52, 48, 66));
    for (int x = r.x * TILE; x < (r.x + r.w) * TILE; x += 8) {
      for (int k = 0; k < 12; k++) {
        float t = k / 12.0f;
        int larg = (int)(4 * (1 - t)) + 1;
        int curva = (int)(t * t * 3);
        rect(x + 4 + curva - larg / 2, (r.y + 1) * TILE - 3 - k, larg, 1,
             k < 6 ? C(206, 212, 228) : C(238, 242, 250));
        px(x + 3 + curva - larg / 2, (r.y + 1) * TILE - 3 - k, C(38, 40, 58));
        px(x + 4 + curva - larg / 2 + larg, (r.y + 1) * TILE - 3 - k, C(38, 40, 58));
      }
      px(x + 7, r.y * TILE + 1, C(255, 255, 255));
    }
  }
  if (s->vinha_x >= 0 && !vinha_queimada[sala]) { /* parede de vinhas frondosa */
    int vx = s->vinha_x * TILE;
    for (int y = 8 * TILE; y < 14 * TILE; y += 5) {
      linha_curva(vx + 8, y, vx + 8 + (int)(sinf(y * 0.2f) * 3), y + 6, 2, 2, C(34, 104, 48));
      folha(vx + 3, y + 2, -1, C(62, 170, 80));
      folha(vx + 13, y + 4, 1, C(76, 190, 92));
      folha(vx + 7, y + 5, (y / 5) % 2 ? 1 : -1, C(96, 206, 112));
      if ((y / 5) % 5 == 0) elipse(vx + 8, y, 3, 3, C(255, 150, 190));
    }
  }
  if (sala == 11 && caveiras < 6) { /* porta selada em arco */
    int dx = TILE;
    elipse(dx + 8, 8 * TILE + 4, 13, 12, C(76, 56, 70));
    rect(dx - 5, 8 * TILE + 4, 26, 6 * TILE - 4, C(76, 56, 70));
    arco(dx + 8, 8 * TILE + 4, 14, 13, 3, C(30, 20, 30));
    arco(dx + 8, 8 * TILE + 4, 13, 12, 3, C(150, 118, 128));
    for (int pr = 0; pr < 4; pr++) { /* tabuas com veio curvo */
      int bx = dx - 3 + pr * 6;
      rect(bx, 8 * TILE + 2, 5, 6 * TILE - 2,
           mistura(C(118, 82, 48), C(0,0,0), pr * 22));
      linha_curva(bx + 2, 8 * TILE + 6, bx + 2, 14 * TILE - 4, pr % 2 ? 2 : -2, 1, C(84, 56, 32));
    }
    for (int f = 0; f < 3; f++) /* faixas de ferro arqueadas */
      linha_curva(dx - 4, 8 * TILE + 18 + f * 34, dx + 20, 8 * TILE + 18 + f * 34, 3, 2, C(74, 74, 90));
    for (int i = 0; i < 6; i++) {
      int cy = 8 * TILE + 12 + i * 15;
      if (i < caveiras) brilho(dx + 8, cy + 3, 11, C(120, 240, 255), 70);
      elipse(dx + 8, cy + 3, 4, 4, i < caveiras ? C(176, 246, 255) : C(56, 52, 66));
      px(dx + 6, cy + 2, C(20, 40, 60)); px(dx + 10, cy + 2, C(20, 40, 60));
      rect(dx + 6, cy + 6, 5, 2, i < caveiras ? C(140, 220, 242) : C(48, 44, 58));
    }
  }
  if (s->placa_x >= 0) { /* placa de madeira organica */
    int x = s->placa_x * TILE;
    sombra_chao(x + 8, 14 * TILE - 1, 9);
    linha_curva(x + 8, 12 * TILE + 12, x + 8, 14 * TILE, 1, 2, C(96, 64, 36));
    elipse(x + 8, 12 * TILE + 6, 12, 9, C(52, 32, 16));
    elipse(x + 8, 12 * TILE + 6, 11, 8, C(104, 70, 36));
    elipse(x + 8, 12 * TILE + 6, 9, 6, C(164, 116, 62));
    linha_curva(x, 12 * TILE + 4, x + 16, 12 * TILE + 5, 1, 1, C(120, 82, 42));
    linha_curva(x + 1, 12 * TILE + 9, x + 15, 12 * TILE + 8, -1, 1, C(120, 82, 42));
    folha(x - 1, 12 * TILE, -1, C(92, 190, 108));
    texto_s(x + 7, 12 * TILE + 3, 1, C(255, 240, 190), "!");
    if ((frame_n / 24) % 2) brilho(x + 8, 12 * TILE + 6, 12, C(255, 220, 140), 30);
  }
  if (s->estatua_x >= 0) { /* estatua que cura/salva */
    int ex = s->estatua_x * TILE;
    brilho(ex + 8, 11 * TILE, 32, C(255, 236, 170), 34);
    sombra_chao(ex + 8, 14 * TILE - 1, 13);
    pedra(ex - 4, 13 * TILE + 6, 24, 10, C(112, 112, 134), 7);
    for (int j = 0; j < 24; j++) { int lg = 5 + j / 3;
      int onda = (int)(sinf(j * 0.6f) * 1.5f);
      rect(ex + 8 - lg + onda, 11 * TILE + 6 + j, lg * 2, 1,
           mistura(C(182,182,206), C(122,122,150), j * 8)); }
    linha_curva(ex + 4, 11 * TILE + 8, ex + 2, 13 * TILE + 4, -2, 1, C(212, 212, 234));
    linha_curva(ex + 12, 11 * TILE + 8, ex + 14, 13 * TILE + 4, 2, 1, C(132, 132, 156));
    elipse(ex - 1, 10 * TILE + 16, 7, 11, C(52, 52, 76));
    elipse(ex + 17, 10 * TILE + 16, 7, 11, C(52, 52, 76));
    elipse(ex - 1, 10 * TILE + 16, 6, 10, C(162, 162, 188));
    elipse(ex + 17, 10 * TILE + 16, 6, 10, C(162, 162, 188));
    elipse(ex - 2, 10 * TILE + 12, 4, 6, C(196, 196, 220));
    elipse(ex + 18, 10 * TILE + 12, 4, 6, C(196, 196, 220));
    elipse(ex + 8, 10 * TILE + 2, 7, 8, C(52, 52, 76));
    elipse(ex + 8, 10 * TILE + 2, 6, 7, C(208, 208, 230));
    for (int k = 0; k < 4; k++) { /* penas das asas */
      linha_curva(ex - 5, 10 * TILE + 8 + k * 4, ex - 1, 10 * TILE + 13 + k * 4, -2, 0, C(120, 120, 148));
      linha_curva(ex + 21, 10 * TILE + 8 + k * 4, ex + 17, 10 * TILE + 13 + k * 4, 2, 0, C(120, 120, 148));
    }
    elipse_a(ex + 11, 10 * TILE + 4, 4, 6, C(96, 96, 124), 90); /* sombra do rosto */
    elipse_a(ex + 8, 10 * TILE - 7, 8, 2, C(255, 230, 150), 215);
    px(ex + 6, 10 * TILE + 2, C(90, 90, 116)); px(ex + 10, 10 * TILE + 2, C(90, 90, 116));
    elipse(ex + 6, 11 * TILE + 14, 3, 3, C(255, 150, 190));
    elipse(ex + 10, 11 * TILE + 14, 3, 3, C(255, 150, 190));
    elipse(ex + 8, 11 * TILE + 17, 3, 3, C(240, 110, 160));
    if ((frame_n / 20) % 2) texto_s(ex - 8, 9 * TILE + 2, 1, C(255, 240, 170), "SALVAR");
  }
  if (chefe_id >= 0) { /* arena selada: grade de energia nas saidas */
    const Sala *ss = &SALAS[sala];
    for (int lado = 0; lado < 2; lado++) {
      if (!(ss->saidas & (lado ? 2 : 1))) continue;
      int gx = lado ? MUNDO_W - 14 : 2;
      brilho(gx + 6, 200, 30, C(255, 120, 190), 46);
      rect_a(gx, 178, 12, 46, C(120, 40, 110), 90);
      for (int b = 0; b < 3; b++) { /* barras verticais com contorno */
        int bx = gx + 1 + b * 4;
        rect(bx, 177, 3, 48, C(38, 16, 48));
        rect(bx + 1, 178, 1, 46, C(255, 150, 210));
        elipse(bx + 1, 177, 2, 2, C(255, 210, 235));
        elipse(bx + 1, 224, 2, 2, C(255, 210, 235));
      }
      for (int f = 0; f < 3; f++) { /* travessas */
        int fy = 186 + f * 15;
        rect(gx, fy, 12, 3, C(38, 16, 48));
        rect(gx, fy + 1, 12, 1, C(224, 184, 100));
      }
      if ((frame_n / 9 + lado) % 3 == 0)
        estrela_brilho(gx + 6, 192 + (frame_n / 9 % 3) * 9, C(255, 220, 240));
    }
    if (ss->saidas & 4) { /* selo no buraco do teto, sob o HUD */
      brilho(160, 42, 34, C(255, 120, 190), 40);
      rect_a(130, 37, 60, 9, C(120, 40, 110), 90);
      for (int b = 0; b < 8; b++) {
        int bx = 133 + b * 8;
        rect(bx, 36, 3, 11, C(38, 16, 48));
        rect(bx + 1, 37, 1, 9, C(255, 150, 210));
      }
      rect(130, 40, 60, 3, C(38, 16, 48));
      rect(130, 41, 60, 1, C(224, 184, 100));
    }
  }
}

/* ---------- inimigos, chefes e itens (sprites) ---------- */
static const char *const SPR_GOSMA[] = {
"......KKKKKK......",
"...KKGGGGGGGGKK...",
"..KGGWWGGGGGGGGK..",
".KGWWGGGGGGGGggGK.",
".KGGGGGGGGGGGGggK.",
"KGGGEEGGGGGEEGGggK",
"KGGGEWGGGGGEWGGggK",
"KGGGGGGKKKKGGGGggK",
"KgGGGGGGGGGGGGgggK",
".KggggggggggggggK.",
"..KKKKKKKKKKKKKK..",
};
static const char *const SPR_MORCEGO[2][12] = {
{"KK....KKKKKK....KK",
 "KAAK.KBBBBBBK.KAAK",
 "KAAAABBBBBBBBKAAAK",
 ".KAAABEEBBEEBAAAK.",
 "..KABEWBBWWEBAK...",
 "...KBBBBBBBBBK....",
 "....KBKWWKBK......",
 ".....KBBBBK.......",
 "......K..K........"},
{"......KKKKKK......",
 ".....KBBBBBBK.....",
 "KK..KBBBBBBBBK..KK",
 "KAAABEEBBEEBAAAK..",
 "KAAABEWBBWEBAKAAK",
 ".KAAABBBBBBAAAK...",
 "..KAKBKWWKBKAK....",
 "...K.KBBBBK.K.....",
 "......K..K........"},
};
static const char *const SPR_ESQUELETO[] = {
"....KKKKKKK....",
"...KWWWWWWWK...",
"...KWEEWEEWK...",
"...KWWWKWWWK...",
"....KWWWWWK....",
".....KKKKK.....",
"..K.KWWWWWK.K..",
".KWK.WKWKW.KWK.",
".KWK.KWWWK.KWK.",
"..K..KKKKK..K..",
"....KWK.KWK....",
"....KWK.KWK....",
"....KWK.KWK....",
"...KWWK.KWWK...",
};
static const char *const SPR_ARANHA[] = {
"K..K......K..K",
".K.K.KKKK.K.K.",
"..KKAAAAAAKK..",
"K.KAEEAAEEAK.K",
".KAAAAAAAAAAK.",
"K.KAAKKKKAAK.K",
"..KAAAAAAAAK..",
".K.K.KKKK.K.K.",
"K..K......K..K",
};
static void desenhar_inimigo(Ent *e) {
  int x = (int)e->x, y = (int)e->y;
  if (e->tipo == 0) {
    int pula = abs((frame_n / 5 + e->t) % 6 - 3);
    sombra_chao(x + 9, y + 17, 9);
    blit(x - 1, y + 13 - pula, SPR_GOSMA, 11, 18, e->dir < 0,
         PALETA({'K', C(24, 74, 42)}, {'G', C(92, 226, 130)}, {'g', C(52, 170, 92)},
                {'W', C(220, 255, 230)}, {'E', C(18, 54, 30)}), 1);
    elipse(x + 4, y + 15 - pula, 3, 1, C(235, 255, 240)); /* brilho gelatinoso */
    px(x + 12, y + 18 - pula, C(160, 255, 190)); px(x + 14, y + 20 - pula, C(160, 255, 190));
    elipse(x + 5, y + 20 - pula, 2, 1, C(255, 170, 190)); /* bochecha */
    elipse(x + 13, y + 20 - pula, 2, 1, C(255, 170, 190));
  } else if (e->tipo == 1) {
    blit(x - 2, y, SPR_MORCEGO[(frame_n / 5 + e->t) % 2], 9, 18, px_ < e->x,
         PALETA({'K', C(40, 26, 66)}, {'B', C(138, 96, 198)}, {'A', C(96, 64, 148)},
                {'E', C(255, 70, 80)}, {'W', C(255, 255, 255)}), 1);
    linha_curva(x + 1, y + 2, x - 1, y + 5, -1, 0, C(196, 158, 238)); /* veio da asa */
    linha_curva(x + 13, y + 2, x + 15, y + 5, 1, 0, C(196, 158, 238));
    px(x + 6, y + 1, C(255, 220, 255)); px(x + 9, y + 1, C(255, 220, 255));
  } else if (e->tipo == 2) {
    int passo = (frame_n / 7 + e->t) % 2;
    sombra_chao(x + 8, y + 17, 8);
    blit(x, y + 8 + passo, SPR_ESQUELETO, 14, 15, e->dir < 0,
         PALETA({'K', C(74, 70, 62)}, {'W', C(240, 234, 214)}), 1);
    int sx = e->dir > 0 ? x + 15 : x - 1; /* espada curva enferrujada */
    linha_curva(sx, y + 22, sx + e->dir * 3, y + 9, e->dir * 3, 3, C(52, 56, 74));
    linha_curva(sx, y + 22, sx + e->dir * 3, y + 9, e->dir * 3, 2, C(202, 208, 222));
    linha_curva(sx - 3, y + 21, sx + 3, y + 21, 1, 1, C(160, 118, 64));
    elipse(sx, y + 24, 2, 2, C(196, 150, 80));
    px(x + 5, y + 13 + passo, C(255, 255, 255)); /* brilho do cranio */
    linha_curva(x + 4, y + 18 + passo, x + 11, y + 18 + passo, 1, 0, C(190, 182, 160));
  } else {
    int bal = (int)(sinf((frame_n + e->t) * 0.08f) * 2);
    linha_curva(x + 7, 16, x + 7, y + bal, 3, 2, C(40, 36, 60)); /* fio contornado */
    linha_curva(x + 7, 16, x + 7, y + bal, 3, 1, C(205, 205, 225));
    blit(x, y + bal, SPR_ARANHA, 9, 14, 0,
         PALETA({'K', C(38, 26, 56)}, {'A', C(112, 78, 154)}, {'E', C(255, 80, 90)}), 1);
    elipse(x + 7, y + bal + 4, 2, 2, C(255, 150, 200)); /* desenho nas costas */
    px(x + 7, y + bal + 4, C(255, 240, 200));
    px(x + 4, y + bal + 2, C(220, 200, 255)); px(x + 10, y + bal + 2, C(220, 200, 255));
  }
}
static const char *const SPR_GOLEM[] = {
".......KKKKKKKKKK.......",
".....KKSSSSSSSSSSKK.....",
"....KSSssssssssssSSK....",
"....KSsEEssssEEsSSK.....",
"....KSsEEssssEEsSSK.....",
".....KSSsKKKKsSSK.......",
"..KKKKSSSSSSSSSSKKKK....",
".KSSSSKSSCCCCSSKSSSSK...",
"KSSssSKSCWWWWCSKSssSSK..",
"KSSssSKSCWCCWCSKSssSSK..",
"KSSssSKSSCCCCSSKSssSSK..",
".KSSSKSSSSSSSSSSKSSSK...",
"..KK.KSssSSSSssSK.KK....",
"....KSssSSSSssSSK.......",
"....KSSSKKKKSSSK........",
"...KSSSK....KSSSK.......",
"...KSSSK....KSSSK.......",
"..KSSSSK....KSSSSK......",
"..KKKKKK....KKKKKK......",
};
static const char *const SPR_MAGO[] = {
".........KKKK.........",
"........KPPPPK........",
".......KPPPPPPK.......",
"......KPPPPPPPPK......",
".....KKKKKKKKKKKK.....",
"....KHHHHHHHHHHHHK....",
"......KFFFFFFFFK......",
"......KFEEFFEEFK......",
"......KFFFFBFFFK......",
".......KFFFFFFK.......",
"....KKKRRRRRRRRKKK....",
"..KRRRRRrRRRRrRRRRRK..",
".KRRrRRRrGGGGrRRRrRK..",
".KRRrRRRRrGGrRRRRrRK..",
"..KRRRRRRRRRRRRRRRK...",
"...KRRrRRRRRRrRRK.....",
"...KRRrRRRRRRrRRK.....",
"....KRRRRRRRRRRK......",
"....KRRrRRRRrRK.......",
".....KRRRRRRRK........",
".....KKKKKKKKK........",
};
static const char *const SPR_HEROI[] = {
"......KKKKKKKK......",
".....KYYYYYYYYK.....",
"....KYyYYYYYYyYK....",
"....KFFFFFFFFFFK....",
"....KFEEFFFFEEFK....",
"....KFFFFKKFFFFK....",
".....KFFFFFFFFK.....",
"..KKKKAAAAAAAAKKKK..",
".KCCCCKAAWWWWAAKSSSK",
"KCCcCCKAAWBBWAAKSSsSK",
"KCCcCCKAAAAAAAAKSSsSK",
".KCCCKAAKKKKAAAKSSSK",
"..KK.KAAAAAAAAK.KK..",
"....KAAaAAAAaAAK....",
"....KAAaAAAAaAAK....",
".....KKKKKKKKKK.....",
"....KDDDK..KDDDK....",
"....KDDDK..KDDDK....",
"...KDDDDK..KDDDDK...",
"...KKKKKK..KKKKKK...",
};
static void desenhar_chefe(void) {
  int x = (int)chefe_x, y = (int)chefe_y;
  sombra_chao(x + 20, 14 * TILE - 2, 20);
  if (chefe_id == 0) {
    blit(x - 16, y + 1, SPR_GOLEM, 19, 24, px_ < chefe_x,
         PALETA({'K', C(44, 46, 60)}, {'S', C(142, 146, 164)}, {'s', C(104, 108, 126)},
                {'E', C(255, 96, 48)}, {'C', C(255, 170, 70)}, {'W', C(255, 240, 190)}), 3);
  } else if (chefe_id == 1) {
    brilho(x + 16, y + 16, 34, C(160, 120, 255), 36);
    blit(x - 8, y - 24, SPR_MAGO, 21, 22, px_ < chefe_x,
         PALETA({'K', C(36, 24, 62)}, {'P', C(96, 58, 168)}, {'H', C(64, 38, 120)},
                {'F', C(244, 204, 172)}, {'E', C(36, 24, 62)}, {'B', C(190, 130, 96)},
                {'R', C(84, 48, 150)}, {'r', C(60, 34, 112)}, {'G', C(255, 210, 90)}), 3);
    int cx = px_ < chefe_x ? x - 4 : x + 46; /* cajado na mao, junto do corpo */
    linha_curva(cx, y + 38, cx, y - 14, px_ < chefe_x ? -4 : 4, 3, C(58, 38, 20));
    linha_curva(cx, y + 38, cx, y - 14, px_ < chefe_x ? -4 : 4, 2, C(146, 104, 56));
    brilho(cx, y - 20, 18, C(140, 240, 255), 84);
    for (int j = -9; j <= 7; j++) {
      int lg = j < -2 ? (j + 9) / 2 : 3 - (j + 2) / 4;
      if (lg < 0) lg = 0;
      rect(cx - lg, y - 20 + j, lg, 1, C(210, 250, 255));
      rect(cx, y - 20 + j, lg + 1, 1, C(120, 220, 250));
    }
    px(cx - 1, y - 24, C(255, 255, 255));
  } else {
    blit(x - 12, y + 2, SPR_HEROI, 20, 21, px_ < chefe_x,
         PALETA({'K', C(52, 44, 66)}, {'Y', C(246, 206, 84)}, {'y', C(214, 168, 54)},
                {'F', C(252, 214, 178)}, {'E', C(40, 52, 96)}, {'A', C(226, 232, 246)},
                {'a', C(176, 186, 212)}, {'W', C(96, 130, 220)}, {'B', C(255, 220, 110)},
                {'C', C(206, 62, 70)}, {'c', C(164, 42, 54)}, {'S', C(214, 220, 234)},
                {'s', C(160, 168, 190)}, {'D', C(84, 84, 116)}), 3);
  }
  if (chefe_id == 0) { /* musgo e folhas no golem */
    for (int i = 0; i < 4; i++)
      folha(x + 2 + i * 10, y + 1 + (i % 2) * 3, i % 2 ? 1 : -1, C(84, 176, 96));
    linha_curva(x + 2, y + 18, x + 14, y + 34, 4, 1, C(70, 74, 92));
    gema(x + 20, y + 30, C(255, 170, 70));
    estrela_brilho(x + 2, y + 8, C(200, 255, 210));
  } else if (chefe_id == 1) { /* aba do chapeu e barra ondulada do manto */
    elipse(x + 16, y - 23, 21, 6, C(30, 18, 54));
    elipse(x + 16, y - 23, 20, 5, C(72, 44, 132));
    elipse(x + 16, y - 25, 16, 3, C(104, 66, 176));
    for (int i = 0; i < 7; i++)
      elipse(x - 2 + i * 6, y + 38 + (i % 2) * 2, 4, 3, C(84, 48, 150));
    for (int i = 0; i < 9; i++) { /* estrelinhas no chapeu e no manto */
      int sx2 = x + 2 + (hash2(i, 5) % 30), sy2 = y - 18 + (hash2(i, 9) % 52);
      if ((frame_n / 14 + i) % 3) px(sx2, sy2, C(255, 232, 150));
      else estrela_brilho(sx2, sy2, C(255, 232, 150));
    }
    gema(x + 16, y + 14, C(140, 240, 255));
  } else if (chefe_id == 2) { /* capa fluindo, escudo redondo, franja */
    int lado = px_ < chefe_x ? 1 : -1;
    for (int j = 0; j < 34; j++) {
      int onda = (int)(sinf(j * 0.3f + frame_n * 0.08f) * 3);
      rect(x + 18 + lado * (22 + j / 3) + onda, y + 24 + j, 8, 1,
           mistura(C(196, 52, 66), C(130, 32, 48), j * 4));
      px(x + 17 + lado * (22 + j / 3) + onda, y + 24 + j, C(66, 14, 26));
      px(x + 26 + lado * (22 + j / 3) + onda, y + 24 + j, C(66, 14, 26));
    }
    elipse(x + 18 - lado * 26, y + 38, 12, 14, C(40, 46, 72));
    elipse(x + 18 - lado * 26, y + 38, 11, 13, C(176, 186, 212));
    elipse(x + 18 - lado * 26, y + 38, 8, 10, C(226, 232, 246));
    elipse(x + 18 - lado * 26, y + 38, 3, 4, C(255, 210, 90));
    elipse(x + 18, y + 5, 14, 4, C(250, 214, 96));
    linha_curva(x + 6, y + 24, x + 14, y + 44, -2, 1, C(255, 255, 255)); /* brilho armadura */
    linha_curva(x + 30, y + 24, x + 24, y + 44, 2, 1, C(150, 164, 196));
    gema(x + 18, y + 32, C(96, 170, 255));
    estrela_brilho(x + 34, y + 12, C(255, 240, 190));
    for (int k = 0; k < 4; k++)
      linha_curva(x + 8 + k * 7, y + 6, x + 6 + k * 7, y + 15, 2, 0, C(214, 168, 54));
    elipse(x + 9, y + 19, 3, 2, C(255, 178, 150));
    elipse(x + 27, y + 19, 3, 2, C(255, 178, 150));
    rect_a(x + 28, y + 26, 6, 20, C(90, 104, 150), 80);
  }
  for (int i = 0; i < 10; i++) { /* faiscas ao redor do chefe */
    int sx = x - 14 + (hash2(i, frame_n / 9) % 72);
    int sy = y - 18 + (hash2(i, frame_n / 9 + 40) % 66);
    if (((frame_n / 7) + i) % 3 == 0) pxa(sx, sy, C(255, 226, 170), 150);
  }
  /* barra do chefe ornamentada */
  const char *nome = chefe_id == 0 ? "GOLEM DE PEDRA" : chefe_id == 1 ? "MAGO DA CAVERNA" : "O HERÓI";
  painel(56, 40, 208, 27);
  texto_cs(46, 1, C(255, 230, 190), nome);
  rect_redondo(64, 56, 192, 7, 3, C(52, 24, 36));
  int larg = 188 * chefe_hp / chefe_max;
  if (larg > 0) {
    rect_redondo(66, 57, larg, 5, 2, C(238, 84, 88));
    for (int i = 0; i < larg; i++)
      rect(66 + i, 57, 1, 2, mistura(C(255, 150, 120), C(255, 205, 110), i * 255 / 188));
  }
  elipse(62, 59, 5, 5, C(150, 112, 56)); elipse(258, 59, 5, 5, C(150, 112, 56));
  elipse(62, 59, 2, 2, C(255, 110, 140)); elipse(258, 59, 2, 2, C(255, 110, 140));
}
static const char *const SPR_CAVEIRA[] = {
"...KKKKKK...",
"..KCCCCCCK..",
".KCWCCCCCCK.",
".KCCKKKCCCK.",
"KCCKEEKKEECK",
"KCCKEEKKEECK",
".KCCCCKKCCK.",
".KcCCCCCCCcK",
"..KcCKCKCcK.",
"...KKKKKK...",
};
static const char *const SPR_CORACAO[] = {
".KKK...KKK.",
"KRRRK.KRRRK",
"KRWRRKRRRRK",
"KRRRRRRRRrK",
".KRRRRRRrK.",
"..KRRRRrK..",
"...KRRrK...",
"....KrK....",
".....K.....",
};
/* orbe de poder guardado pelo chefe da sala: enquanto o chefe
   nao cai, o orbe nem aparece nem pode ser coletado */
static int item_bloqueado(const Item *it) {
  if (it->tipo != 2) return 0;
  if (it->id == 1 && !chefes[0]) return 1; /* dash: depois do golem */
  if (it->id == 4 && !chefes[1]) return 1; /* morcego: depois do mago */
  return 0;
}
static void desenhar_item(const Item *it) {
  int x = it->x * TILE, y = it->y * TILE + ((frame_n / 12) % 2 ? -2 : 0);
  if (it->tipo == 0) {
    brilho(x + 8, y + 6, 20, C(130, 235, 255), 58);
    blit(x + 1, y, SPR_CAVEIRA, 10, 12, 0,
         PALETA({'K', C(38, 96, 128)}, {'C', C(176, 246, 255)}, {'c', C(120, 214, 242)},
                {'W', C(255, 255, 255)}, {'E', C(24, 70, 104)}), 1);
    if ((frame_n / 9) % 3 == 0) estrela_brilho(x + 14, y - 2, C(190, 245, 255));
    if ((frame_n / 9 + 1) % 3 == 0) estrela_brilho(x + 1, y + 8, C(190, 245, 255));
  } else if (it->tipo == 1 || it->tipo == 5) { /* pimenta */
    int jal = it->tipo == 5;
    brilho(x + 8, y + 7, 16, jal ? C(120, 255, 140) : C(255, 110, 110), 52);
    elipse(x + 8, y + 8, 5, 7, jal ? C(40, 170, 70) : C(226, 40, 44));
    elipse(x + 6, y + 5, 2, 4, jal ? C(140, 240, 150) : C(255, 150, 140));
    linha_curva(x + 8, y + 2, x + 12, y - 3, 2, 1, C(46, 150, 62));
    elipse(x + 8, y + 2, 4, 2, C(64, 190, 84));
    px(x + 6, y + 4, C(255,255,255));
  } else if (it->tipo == 3 || it->tipo == 4) { /* pedra de mana */
    int ouro = it->tipo == 4;
    brilho(x + 8, y + 7, ouro ? 20 : 14, ouro ? C(255, 210, 90) : C(210, 230, 255), 56);
    elipse(x + 8, y + 8, ouro ? 6 : 4, ouro ? 7 : 5, ouro ? C(240, 180, 40) : C(190, 210, 235));
    elipse(x + 6, y + 5, 2, 3, C(255,255,255));
    px(x + 8, y + 3, C(255,255,255));
  } else if (it->tipo == 6) { /* livrinho de figuras */
    brilho(x + 8, y + 7, 16, C(255, 220, 150), 48);
    rect_redondo(x + 2, y + 1, 12, 14, 2, C(120, 70, 180));
    rect_redondo(x + 4, y + 3, 8, 10, 1, C(255, 246, 220));
    elipse(x + 8, y + 7, 3, 3, C(255, 150, 200));
    rect(x + 5, y + 11, 6, 1, C(150, 120, 90));
  } else { /* altar com esfera de poder brilhante */
    uint32_t c = it->id == 0 || it->id == 5 ? C(255, 150, 44) : it->id == 1 ? C(120, 240, 255) :
                 it->id == 2 ? C(150, 255, 160) : it->id == 3 ? C(240, 244, 255) : it->id == 6 ? C(255, 230, 110) :
                 it->id == 7 ? C(140, 255, 190) : it->id == 8 ? C(210, 220, 255) : C(206, 150, 255);
    brilho(x + 8, y + 3, 26, c, 68);
    sombra_chao(x + 8, y + 17, 11);
    pedra(x - 2, y + 12, 20, 6, C(158, 134, 100), 3);
    pedra(x + 1, y + 8, 14, 6, C(128, 106, 78), 5);
    int pulso = (frame_n / 8) % 2;
    elipse(x + 8, y + 2, 8 + pulso, 9 + pulso, mistura(c, C(0,0,0), 150));
    elipse(x + 8, y + 2, 7 + pulso, 8 + pulso, mistura(c, C(0,0,0), 70));
    elipse(x + 8, y + 1, 6 + pulso, 7 + pulso, c);
    elipse(x + 6, y - 2, 3, 4, mistura(c, C(255, 255, 255), 150));
    px(x + 5, y - 4, C(255, 255, 255));
    arco(x + 8, y + 6, 10, 8, 1, mistura(c, C(255,255,255), 80));
    if ((frame_n / 7) % 3 == 0) estrela_brilho(x + 17, y - 4, C(255, 246, 200));
    if ((frame_n / 7 + 1) % 3 == 0) estrela_brilho(x - 2, y + 5, C(255, 246, 200));
  }
}
static void hud(void) {
  for (int x = -OX; x < FB_W - OX; x++) { /* HUD com borda ondulada */
    int alt = 33 + (int)(sinf((x + OX) * 0.055f) * 2.5f);
    for (int j = 0; j < alt; j++)
      px(x, j, mistura(C(58, 110, 150), C(34, 74, 116), j * 255 / 36));
    px(x, alt, C(224, 184, 100));
    px(x, alt + 1, C(116, 88, 48));
    px(x, alt + 2, C(14, 8, 26));
  }
  rect_a(-OX, 0, FB_W, 1, C(255, 240, 210), 150);
  for (int x = -OX; x < FB_W - OX; x += 8) /* faixa xadrez dourada do HUD */
    if (((x + OX) / 8) % 2) rect_a(x, 30, 8, 3, C(255, 220, 150), 66);
  for (int i = 0; i < 9; i++) /* geminhas na borda do HUD */
    elipse(-OX + 24 + i * 46, 34 + (int)(sinf((24 + i * 46) * 0.055f) * 2.5f),
           2, 2, i % 2 ? C(255, 140, 190) : C(140, 230, 255));
  for (int i = 0; i < hpmax && i < 12; i++) {
    int x = 6 + i * 13;
    if (i < hp)
      blit(x, 5, SPR_CORACAO, 9, 11, 0,
           PALETA({'K', C(120, 30, 56)}, {'R', C(255, 88, 122)}, {'r', C(222, 52, 92)},
                  {'W', C(255, 220, 230)}), 1);
    else
      blit(x, 5, SPR_CORACAO, 9, 11, 0,
           PALETA({'K', C(52, 42, 66)}, {'R', C(74, 60, 88)}, {'r', C(60, 48, 74)},
                  {'W', C(96, 82, 116)}), 1);
  }
  blit(6, 19, SPR_CAVEIRA, 10, 12, 0,
       PALETA({'K', C(38, 96, 128)}, {'C', C(176, 246, 255)}, {'c', C(120, 214, 242)},
              {'W', C(255, 255, 255)}, {'E', C(24, 70, 104)}), 1);
  char b[16]; snprintf(b, sizeof b, "X%d/6", caveiras);
  texto_s(20, 21, 1, C(220, 248, 255), b);
  { int ne = 0; for (int i = 0; i < 9; i++) ne += poderes[i];
    char b2[48]; snprintf(b2, sizeof b2, "ESFERAS %d/9 MANA %d/%d LIVROS %d/7", ne, mana % 20, 20, livrinhos);
    texto_s(52, 21, 1, C(255, 246, 210), b2); }
  { int nw = texto_larg(1, SALAS[sala].nome) + 18;
    int nx = FB_W - OX - nw - 6;
    rect_redondo(nx - 1, 3, nw + 2, 15, 7, C(16, 9, 30));
    rect_redondo_a(nx, 4, nw, 13, 6, C(52, 34, 84), 246);
    arco(nx + nw / 2, 17, nw / 2 - 4, 4, 1, C(214, 172, 92));
    texto_s(nx + 9, 8, 1, C(226, 214, 250), SALAS[sala].nome); }
  /* aviso so durante o jogo: nas telas NOVO PODER e PAUSA o
     painel ja mostra o mesmo texto (sem duplicar painel + HUD) */
  if (aviso_t > 0 && estado == EST_JOGO) {
    int w = texto_larg(1, aviso) + 20;
    if (w > 308) w = 308;
    painel((MUNDO_W - w) / 2, 196, w, 22);
    texto_cs(203, 1, C(255, 240, 190), aviso);
  }
}
static void desenhar_jogo(void) {
  fundo(); desloc = OX; desenhar_tiles(); primeiro_plano();
  for (int i = 0; i < NITENS; i++)
    if (ITENS[i].sala == sala && !itens_pegos[i] && !item_bloqueado(&ITENS[i]))
      desenhar_item(&ITENS[i]);
  for (int i = 0; i < nents; i++) if (ents[i].vivo) desenhar_inimigo(&ents[i]);
  if (chefe_id >= 0) desenhar_chefe();
  for (int i = 0; i < MAXT; i++) if (tiros[i].vivo) {
    int tx = (int)tiros[i].x, ty = (int)tiros[i].y;
    if (tiros[i].do_jogador) { /* bola de fogo com rastro */
      brilho(tx + 4, ty + 3, tiros[i].dano > 1 ? 18 : 13, C(255, 140, 50), 80);
      elipse(tx + 4, ty + 3, 7, 6, C(138, 42, 14));
      elipse(tx + 4, ty + 3, 6, 5, C(255, 120, 32));
      elipse(tx + 5, ty + 3, 4, 4, C(255, 172, 62));
      elipse(tx + 6, ty + 3, 2, 2, C(255, 242, 185));
      int dir = tiros[i].vx > 0 ? -1 : 1;
      elipse(tx + (dir > 0 ? 11 : -3), ty + 3, 4, 2, C(255, 96, 34));
      elipse(tx + (dir > 0 ? 15 : -7), ty + 3, 2, 1, C(255, 140, 60));
    } else {
      brilho(tx + 4, ty + 3, 13, C(180, 120, 255), 70);
      elipse(tx + 4, ty + 3, 6, 5, C(52, 24, 92));
      elipse(tx + 4, ty + 3, 5, 4, C(156, 96, 236));
      elipse(tx + 5, ty + 2, 2, 2, C(235, 205, 255));
    }
  }
  if (fantasma_t > 0) elipse_a((int)px_ + 7, (int)py_ + 10, 16, 18, C(210, 230, 255), 90);
  sombra_chao((int)px_ + 7, (int)py_ + 20, 11);
  if (!(invuln > 0 && (frame_n / 3) % 2))
    desenhar_akuji((int)px_ - 6, (int)py_ - 9, pdir, no_chao && fabsf(pvx) > 0.3f);
  if (carga > 10) {
    int cx = (int)px_ + (pdir > 0 ? 18 : -4), cy = (int)py_ + 8;
    brilho(cx, cy, 10 + carga / 6, C(255, 160, 60), 90);
    elipse(cx, cy, 6, 6, C(138, 42, 14));
    elipse(cx, cy, 5, 5, C(255, 180, 70));
    elipse(cx, cy, 3, 3, C(255, 248, 210));
  }
  if (dash_t > 0) { /* rastro do dash em nuvenzinha rosa */
    elipse_a((int)px_ - pdir * 8, (int)py_ + 9, 11, 7, C(255, 170, 210), 60);
    elipse_a((int)px_ - pdir * 17, (int)py_ + 11, 7, 5, C(255, 190, 225), 45);
  }
  hud(); desloc = 0; acabamento();
}


/* ---------- logica ---------- */
static void dano_jogador(int d, float fonte_x) {
  if (invuln > 0 || estado != EST_JOGO) return;
  hp -= d; invuln = 70; som(3);
  impulso_dir = px_ + 7 < fonte_x ? -1 : 1;
  impulso_vel = 2.4f; impulso_t = 8; salto = 0;
  pvx = impulso_dir * impulso_vel; pvy = -3.2f;
  if (hp <= 0) { estado = EST_MORTE; som(7); musica(2); }
}
static void atirar(float x, float y, float vx, float vy, int dano, int do_jogador) {
  for (int i = 0; i < MAXT; i++) if (!tiros[i].vivo) {
    tiros[i] = (Tiro){x, y, vx, vy, 1, dano, do_jogador, 0}; return;
  }
}
static void pegar_itens(void) {
  if (estado != EST_JOGO) return;
  for (int i = 0; i < NITENS; i++) {
    if (ITENS[i].sala != sala || itens_pegos[i]) continue;
    float ix = ITENS[i].x * TILE, iy = ITENS[i].y * TILE;
    if (item_bloqueado(&ITENS[i])) continue;
    if (fabsf(px_ + 7 - (ix + 8)) < 16 && fabsf(py_ + 10 - (iy + 8)) < 20) {
      itens_pegos[i] = 1;
      if (ITENS[i].tipo == 0) {
        caveiras++; hp = hpmax;
        snprintf(aviso, sizeof aviso, "CAVEIRA DE CRISTAL %d/6!", caveiras);
        aviso_t = 170; som(5);
      } else if (ITENS[i].tipo == 1) {
        hp = hp + 1 > hpmax ? hpmax : hp + 1;
        snprintf(aviso, sizeof aviso, "PIMENTA VERMELHA! +1 DE VIDA"); aviso_t = 90; som(4);
      } else if (ITENS[i].tipo == 5) {
        hp = hpmax;
        snprintf(aviso, sizeof aviso, "PIMENTA JALAPENO! VIDA CHEIA!"); aviso_t = 120; som(4);
      } else if (ITENS[i].tipo == 3 || ITENS[i].tipo == 4) {
        int antes = hpmax; mana += ITENS[i].tipo == 4 ? 10 : 1;
        hpmax = 3 + mana / 20; if (hpmax > 12) hpmax = 12;
        if (hpmax > antes) { hp = hpmax; snprintf(aviso, sizeof aviso, "MANA CHEIA! VIDA MÁXIMA AUMENTOU!"); aviso_t = 170; som(5); }
        else { snprintf(aviso, sizeof aviso, "PEDRA DE MANA %s +%d (%d/20)", ITENS[i].tipo == 4 ? "OURO" : "PRATA", ITENS[i].tipo == 4 ? 10 : 1, mana % 20); aviso_t = 90; som(4); }
      } else if (ITENS[i].tipo == 6) {
        livrinhos++;
        snprintf(aviso, sizeof aviso, "LIVRINHO DE FIGURAS %d/7!", livrinhos); aviso_t = 150; som(5);
      } else {
        poderes[ITENS[i].id] = 1;
        snprintf(aviso, sizeof aviso, "%s", PODER_NOME[ITENS[i].id]);
        aviso_t = 220; som(5); estado = EST_PODER;
      }
    }
  }
}
static void logica_chefe(void) {
  if (chefe_id < 0) return;
  chefe_t++;
  float alvo = px_ > chefe_x ? 1 : -1;
  if (chefe_id == 0) { /* golem: anda e pula esmagando */
    chefe_vy += 0.35f;
    if (chefe_t % 170 == 0) { chefe_vy = -7; chefe_vx = alvo * 1.6f; }
    else if (chefe_y >= 166) chefe_vx = alvo * 0.45f;
    chefe_x += chefe_vx; chefe_y += chefe_vy;
    if (chefe_y > 166) { chefe_y = 166; chefe_vy = 0; chefe_vx = 0; som(8); }
  } else if (chefe_id == 1) { /* mago: flutua e atira */
    chefe_x += alvo * 0.35f;
    chefe_y = 134 + sinf(frame_n * 0.04f) * 24;
    if (chefe_t % 75 == 0)
      atirar(chefe_x + 14, chefe_y + 16, alvo * 2.4f, (py_ - chefe_y) * 0.012f, 1, 0);
    if (chefe_t % 260 == 0) chefe_x = px_ > 160 ? 50 : 240;
  } else { /* heroi: avanca, pula, espada e tiros */
    chefe_vy += 0.35f;
    if (chefe_t % 130 == 0) { chefe_vy = -7.5f; chefe_vx = alvo * 2.0f; }
    else if (chefe_y >= 164) chefe_vx = alvo * (chefe_hp < 14 ? 1.5f : 1.0f);
    chefe_x += chefe_vx; chefe_y += chefe_vy;
    if (chefe_y > 164) { chefe_y = 164; chefe_vy = 0; }
    if (chefe_t % 95 == 0)
      atirar(chefe_x + 16, chefe_y + 18, alvo * 3.0f, 0, 1, 0);
  }
  if (chefe_x < 20) chefe_x = 20;
  if (chefe_x > 268) chefe_x = 268;
  if (fabsf(px_ + 7 - (chefe_x + 18)) < 26 && fabsf(py_ + 10 - (chefe_y + 22)) < 34)
    dano_jogador(1, chefe_x + 18);
}
static void logica_jogo(Entrada in) {
  int apertou_pulo = in.pulo && !ant.pulo;
  int apertou_fogo = in.fogo && !ant.fogo;
  int apertou_esp = in.especial && !ant.especial;
  if (in.pausa && !ant.pausa) { estado = EST_PAUSA; return; }
  if (in.cancela && !ant.cancela) { /* SELECT: salvar */
    spawn_sala = sala; spawn_x = px_; spawn_y = py_;
    snprintf(aviso, sizeof aviso, "%s", salvar() ? "JOGO SALVO!" : "NÃO DEU PARA SALVAR!");
    aviso_t = 100; som(4);
  }
  /* placa / estatua com cima */
  const Sala *s = &SALAS[sala];
  if (in.cima && !ant.cima) {
    if (s->placa && s->placa_x >= 0 && fabsf(px_ - s->placa_x * TILE) < 22) {
      snprintf(aviso, sizeof aviso, "%s", s->placa); aviso_t = 240; som(4);
    }
    if (s->estatua_x >= 0 && fabsf(px_ - s->estatua_x * TILE) < 24) {
      spawn_sala = sala; spawn_x = px_; spawn_y = py_; hp = hpmax;
      snprintf(aviso, sizeof aviso, "%s", salvar() ?
               "ESTÁTUA: VIDA CHEIA E JOGO SALVO!" : "ESTÁTUA: VIDA CHEIA! (SEM SALVAR)");
      aviso_t = 170; som(5);
    }
  }
  /* dash com toque duplo */
  int dir_in = in.dir ? 1 : in.esq ? -1 : 0;
  if (dir_in && dir_in != (ant.dir ? 1 : ant.esq ? -1 : 0)) {
    if (poderes[1] && dir_in == ultimo_toque_dir && frame_n - ultimo_toque_t < 16 && dash_cd <= 0) {
      dash_t = 13; dash_cd = 34; dash_nuvem = 0; pdir = dir_in; som(2);
    }
    ultimo_toque_dir = dir_in; ultimo_toque_t = frame_n;
  }
  if (dir_in) pdir = dir_in;
  float vel = dash_t > 0 ? 4.6f : poderes[6] ? 2.9f : 2.1f;
  pvx = dir_in * vel;
  /* gravidade / planar */
  float grav = 0.38f;
  if (!no_chao && poderes[4] && in.pulo && pvy > 0.7f) grav = 0.05f, pvy = 0.7f;
  pvy += grav;
  if (pvy > 7) pvy = 7;
  if (apertou_pulo) buffer_pulo = 6;
  else if (buffer_pulo > 0) buffer_pulo--;
  if (buffer_pulo > 0) {
    if (no_chao || coyote > 0) {
      pvy = poderes[7] ? -9.4f : -7.6f; no_chao = 0; coyote = 0; buffer_pulo = 0; salto = 1; som(1);
    } else if (poderes[2] && (colide(px_ - 2, py_, 14, 19) || colide(px_ + 2, py_, 14, 19))) {
      impulso_dir = colide(px_ - 2, py_, 14, 19) ? 1 : -1;
      impulso_vel = 3.4f; impulso_t = 10; buffer_pulo = 0; salto = 1;
      pvy = poderes[7] ? -9.2f : -7.8f; pvx = impulso_dir * impulso_vel; pdir = impulso_dir; som(1);
    }
  }
  if (!in.pulo && salto && pvy < -3) pvy = -3; /* pulo variavel */
  if (pvy >= -3) salto = 0;
  if (apertou_esp && poderes[8] && no_chao && fantasma_t <= 0) {
    fantasma_t = 240; som(2);
    snprintf(aviso, sizeof aviso, "FORMA FANTASMA! ATRAVESSE AS VINHAS!"); aviso_t = 110;
  }
  if (fantasma_t > 0) fantasma_t--;
  if (apertou_esp && poderes[3] && !no_chao && ar_dash) {
    ar_dash = 0; dash_t = 16; dash_nuvem = 1; pvy = 0; pvx = pdir * 5.0f; som(2);
  }
  /* so a nuvem plana no ar: pular durante o dash de chao pula
     de verdade e o dash aereo de toque duplo nao vira voo */
  if (dash_t > 0) { pvx = pdir * (dash_nuvem ? 5.0f : 4.6f); if (dash_nuvem && !no_chao) pvy = 0; }
  else if (impulso_t > 0) { pvx = impulso_dir * impulso_vel; impulso_t--; }
  /* fogo / carga */
  if (fogo_cd > 0) fogo_cd--;
  if (poderes[0]) {
    if (in.fogo && poderes[5] && carga < 90) carga++;
    if (apertou_fogo && fogo_cd <= 0 && !poderes[5]) {
      atirar(px_ + (pdir > 0 ? 15 : -8), py_ + 7, pdir * 4.4f, 0, 1, 1);
      fogo_cd = 16; som(0);
    }
    if (!in.fogo && ant.fogo && poderes[5] && fogo_cd <= 0) {
      int forte = carga > 34;
      atirar(px_ + (pdir > 0 ? 15 : -8), py_ + 7, pdir * (forte ? 5.4f : 4.4f), 0, forte ? 3 : 1, 1);
      fogo_cd = 16; carga = 0; som(0);
    }
    if (!in.fogo) carga = 0;
  }
  /* mover em passinhos: para encostado, sem atravessar nem
     ser empurrado para o outro lado da parede/plataforma */
  desenterrar();
  for (float resto = pvx; resto != 0; ) {
    float passo = resto > 0.5f ? 0.5f : resto < -0.5f ? -0.5f : resto;
    if (colide(px_ + passo, py_, 14, 19)) break;
    px_ += passo; resto -= passo;
  }
  for (float resto = pvy; resto != 0; ) {
    float passo = resto > 0.5f ? 0.5f : resto < -0.5f ? -0.5f : resto;
    if (colide(px_, py_ + passo, 14, 19)) { pvy = 0; break; }
    py_ += passo; resto -= passo;
  }
  /* no chao estavel: sonda 1px abaixo (pulo nao falha mais) */
  no_chao = pvy >= 0 && colide(px_, py_ + 1, 14, 19);
  if (no_chao) { ar_dash = 1; coyote = 6; }
  else if (coyote > 0) coyote--;
  if (dash_t > 0) { dash_t--; if (!dash_t) dash_nuvem = 0; }
  if (dash_cd > 0) dash_cd--;
  if (invuln > 0) invuln--;
  /* espinhos */
  for (int i = 0; i < s->nesp; i++) {
    Ret r = s->espinhos[i];
    if (px_ + 12 > r.x * TILE && px_ + 2 < (r.x + r.w) * TILE &&
        py_ + 19 > r.y * TILE + 6 && py_ < (r.y + 1) * TILE && pvy >= 0) {
      dano_jogador(1, px_ + 7 + pdir * 10);
      pvy = -5.5f; salto = 0;
    }
  }
  /* trocar de sala: so pela abertura de verdade (porta na altura
     do chao, buraco/teto no meio) - encostar na parede ou ficar
     de pe no chao nao atravessa sala */
  int na_porta = py_ > 157;
  int no_meio = px_ + 7 > 8 * TILE && px_ + 7 < 12 * TILE;
  if (px_ <= 17 && na_porta && VIZ[sala][0] >= 0 && chefe_id < 0) entrar_sala(VIZ[sala][0], 1);
  else if (px_ >= MUNDO_W - 31 && na_porta && VIZ[sala][1] >= 0 && chefe_id < 0) entrar_sala(VIZ[sala][1], 0);
  else if (py_ <= 17 && no_meio && VIZ[sala][2] >= 0 && chefe_id < 0) entrar_sala(VIZ[sala][2], 3);
  else if (py_ >= FB_H - 35 && no_meio && VIZ[sala][3] >= 0 && chefe_id < 0) entrar_sala(VIZ[sala][3], 2);
  if (px_ < 16) px_ = 16;
  if (px_ > MUNDO_W - 30) px_ = MUNDO_W - 30;
  if (py_ < 16) py_ = 16;
  if (py_ > FB_H - 35 && VIZ[sala][3] < 0) {
    /* abismo da ponte: so cai quem esta sobre o buraco */
    if (sala == 9 && px_ + 7 > 4 * TILE && px_ + 7 < 16 * TILE) {
      dano_jogador(1, px_ + 7 + pdir * 10); px_ = 30; py_ = 150; pvx = pvy = 0; impulso_t = 0;
    } else py_ = FB_H - 35;
  }
  pegar_itens();
  /* inimigos */
  for (int i = 0; i < nents; i++) {
    Ent *e = &ents[i];
    if (!e->vivo) continue;
    e->t++;
    if (e->tipo == 0) { e->x += e->dir * 0.5f; if (fabsf(e->x - e->x0) > 42) e->dir = -e->dir; }
    else if (e->tipo == 1) {
      e->x += (px_ > e->x ? 0.65f : -0.65f);
      e->y += ((py_ - 6) > e->y ? 0.4f : -0.4f) + sinf((frame_n + e->t) * 0.15f) * 0.5f;
    } else if (e->tipo == 2) {
      e->dir = px_ > e->x ? 1 : -1; e->x += e->dir * 0.55f;
      if (e->t % 140 == 0 && fabsf(px_ - e->x) < 130)
        atirar(e->x + 8, e->y + 8, e->dir * 2.2f, 0, 1, 0);
    } else {
      e->y += sinf((frame_n + e->t) * 0.06f) * 0.8f;
      e->x += (px_ > e->x ? 0.3f : -0.3f);
    }
    if (e->x < 16) e->x = 16;
    if (e->x > MUNDO_W - 32) e->x = MUNDO_W - 32;
    if (e->y < 20) e->y = 20;
    if (e->y > FB_H - 36) e->y = FB_H - 36;
    if (fabsf(px_ + 7 - (e->x + 8)) < 15 && fabsf(py_ + 10 - (e->y + 10)) < 17)
      dano_jogador(1, e->x + 8);
  }
  logica_chefe();
  /* tiros */
  for (int i = 0; i < MAXT; i++) {
    Tiro *t = &tiros[i];
    if (!t->vivo) continue;
    t->x += t->vx; t->y += t->vy; t->t++;
    if (t->x < 8 || t->x > MUNDO_W - 14 || t->y < 8 || t->y > FB_H - 14 || t->t > 110) { t->vivo = 0; continue; }
    int tx = (int)((t->x + 4) / TILE), ty = (int)((t->y + 3) / TILE);
    const Sala *ss = &SALAS[sala];
    if (ss->vinha_x >= 0 && !vinha_queimada[sala] && tx == ss->vinha_x && t->do_jogador) {
      vinha_queimada[sala] = 1; t->vivo = 0;
      snprintf(aviso, sizeof aviso, "AS VINHAS QUEIMARAM!"); aviso_t = 130; som(6);
      continue;
    }
    if (solido_tile(tx, ty) && ty < 14) { t->vivo = 0; continue; }
    if (t->do_jogador) {
      for (int j = 0; j < nents; j++) if (ents[j].vivo &&
          fabsf(t->x - ents[j].x) < 18 && fabsf(t->y - ents[j].y) < 20) {
        ents[j].hp -= t->dano; t->vivo = 0; som(8);
        if (ents[j].hp <= 0) { ents[j].vivo = 0; som(6); }
        break;
      }
      if (t->vivo && chefe_id >= 0 &&
          fabsf(t->x - (chefe_x + 18)) < 30 && fabsf(t->y - (chefe_y + 22)) < 40) {
        chefe_hp -= t->dano; t->vivo = 0; som(8);
        if (chefe_hp <= 0) {
          chefes[chefe_id] = 1; int id = chefe_id; chefe_id = -1; som(6);
          if (id == 2) { estado = EST_VITORIA; musica(2); }
          else {
            snprintf(aviso, sizeof aviso, "CHEFE DERROTADO! O CAMINHO ABRIU!");
            aviso_t = 200;
          }
        }
      }
    } else if (fabsf(t->x - px_) < 16 && fabsf(t->y - py_) < 20) {
      t->vivo = 0; dano_jogador(1, t->x + 4);
    }
  }
  if (aviso_t > 0) aviso_t--;
}

void motor_frame(Entrada in) {
  int estado_antes = estado;
  frame_n++;
  if (estado == EST_TITULO) {
    fundo(); desloc = OX; desenhar_tiles(); primeiro_plano();
    nuvem_fofa(36, 52, 1, C(120, 110, 190));
    nuvem_fofa(288, 84, 1, C(110, 100, 180));
    /* lua crescente atras do logo */
    rect_redondo_a(58, 28, 204, 76, 24, C(20, 14, 42), 222);
    brilho(216, 48, 44, C(255, 220, 170), 38);
    elipse(216, 46, 25, 25, C(250, 238, 196));
    elipse_a(228, 39, 21, 21, C(38, 30, 64), 235);
    elipse(205, 58, 3, 3, C(232, 220, 184));
    for (int i = 0; i < 5; i++) { /* morceguinhos voando */
      int bx = 44 + i * 58 + (int)(sinf(frame_n * 0.05f + i * 2) * 6);
      int by = 34 + (i % 3) * 16 + (int)(cosf(frame_n * 0.07f + i) * 3);
      int asa = (frame_n / 6 + i) % 2 ? 3 : -1;
      elipse(bx, by, 3, 2, C(30, 22, 48));
      linha_curva(bx - 2, by, bx - 10, by - asa, -2, 1, C(30, 22, 48));
      linha_curva(bx + 2, by, bx + 10, by - asa, 2, 1, C(30, 22, 48));
      px(bx - 1, by - 1, C(255, 120, 160)); px(bx + 1, by - 1, C(255, 120, 160));
    }
    /* logo com contorno grosso e degradê rosa */
    for (int oy = -2; oy <= 2; oy++) for (int ox = -2; ox <= 2; ox++)
      if (ox || oy) texto((MUNDO_W - texto_larg(4, "AKUJI")) / 2 + ox, 40 + oy, 4,
                          C(52, 20, 66), "AKUJI");
    { int lx = (MUNDO_W - texto_larg(4, "AKUJI")) / 2;
      clip_y0 = 39; clip_y1 = 46; texto(lx, 39, 4, C(255, 222, 240), "AKUJI");
      clip_y0 = 46; clip_y1 = 53; texto(lx, 39, 4, C(255, 158, 208), "AKUJI");
      clip_y0 = 53; clip_y1 = 60; texto(lx, 39, 4, C(228, 82, 166), "AKUJI");
      clip_y0 = 68; clip_y1 = 73; texto_cs(68, 2, C(255, 246, 214), "THE DEMON");
      clip_y0 = 73; clip_y1 = 79; texto_cs(68, 2, C(232, 184, 96), "THE DEMON");
      clip_y0 = 0; clip_y1 = FB_H; }
    linha_curva(96, 88, 224, 88, 3, 2, C(224, 184, 100));
    elipse(92, 88, 4, 4, C(255, 140, 190)); elipse(228, 88, 4, 4, C(140, 230, 255));
    texto_cs(96, 1, C(205, 225, 255), "RECRIAÇÃO FIEL AO CLÁSSICO - PT-BR");
    desenhar_akuji(147, 116, 1, 1);
    /* menu em pilulas */
    rect_redondo(103, 155, 114, 19, 9, C(224, 184, 100));
    rect_redondo_a(104, 156, 112, 17, 8, C(24, 16, 46), 248);
    arco(160, 173, 50, 5, 1, C(224, 184, 100));
    if ((frame_n / 28) % 2) texto_cs(161, 1, C(255,255,255), "A: NOVO JOGO");
    else texto_cs(161, 1, C(255, 220, 235), "A: NOVO JOGO");
    if (tem_save) {
      rect_redondo(103, 177, 114, 19, 9, C(140, 230, 255));
      rect_redondo_a(104, 178, 112, 17, 8, C(24, 16, 46), 248);
      texto_cs(183, 1, C(170,245,255), "Y: CONTINUAR");
    }
    for (int i = 0; i < 7; i++) /* brilhos ao redor do logo */
      if ((frame_n / 12 + i) % 3 == 0)
        estrela_brilho(74 + i * 30, 34 + (i % 3) * 22, C(255, 210, 235));
    florzinha(88, 162, C(255, 150, 200)); florzinha(232, 162, C(255, 220, 130));
    texto_cs(212, 1, C(205,195,230), "BY DARKNESSMETAL7");
    if (in.confirma && !ant.confirma) novo_jogo();
    else if (in.especial && !ant.especial && tem_save) carregar();
  } else if (estado == EST_INTRO) {
    fundo(); desloc = OX; desenhar_tiles(); primeiro_plano();
    painel(24, 36, 272, 136);
    texto_cs(54, 2, C(255,170,210), "AKUJI, O DEMÔNIO ROSA");
    texto_cs(84, 1, C(255,255,255), "O HERÓI ROUBOU MEUS PODERES");
    texto_cs(98, 1, C(255,255,255), "E ME PRENDEU NESTE LABIRINTO.");
    texto_cs(116, 1, C(255,240,190), "ACHE AS 9 ESFERAS E AS 6 CAVEIRAS,");
    texto_cs(130, 1, C(255,240,190), "MANA SOBE A VIDA. RECUPERE TUDO E FUJA!");
    if ((frame_n / 28) % 2) texto_cs(150, 1, C(170,245,255), "APERTE A");
    florzinha(52, 58, C(255, 150, 200)); florzinha(268, 58, C(255, 220, 130));
    desenhar_akuji(147, 196, 1, 0);
    if (in.confirma && !ant.confirma) estado = EST_JOGO;
  } else if (estado == EST_JOGO) {
    logica_jogo(in);
    desenhar_jogo();
  } else if (estado == EST_PODER) {
    desenhar_jogo(); desloc = OX;
    painel(44, 82, 232, 68);
    texto_cs(96, 2, C(255,230,150), "NOVO PODER!");
    texto_cs(122, 1, C(255,255,255), aviso);
    if ((frame_n / 28) % 2) texto_cs(138, 1, C(170,245,255), "APERTE A");
    if ((in.confirma && !ant.confirma) || (in.especial && !ant.especial) ||
        (in.cancela && !ant.cancela)) { estado = EST_JOGO; aviso_t = 0; }
  } else if (estado == EST_PAUSA) {
    desenhar_jogo(); desloc = OX;
    painel(66, 56, 188, 118);
    texto_cs(74, 2, C(255,255,255), "PAUSA");
    texto_cs(100, 1, C(255,240,190), SALAS[sala].nome);
    texto_cs(116, 1, C(255,255,255), "START: CONTINUAR");
    texto_cs(130, 1, C(255,255,255), "SELECT: SALVAR");
    texto_cs(144, 1, C(170,245,255), "ESFERAS, MANA E LIVROS NO HUD");
    if (in.pausa && !ant.pausa) { estado = EST_JOGO; aviso_t = 0; }
    if (aviso_t > 0) texto_cs(158, 1, C(255,240,190), aviso);
    if (in.cancela && !ant.cancela) {
      spawn_sala = sala; spawn_x = px_; spawn_y = py_;
      snprintf(aviso, sizeof aviso, "%s", salvar() ? "JOGO SALVO!" : "NÃO DEU PARA SALVAR!");
      aviso_t = 100;
    }
  } else if (estado == EST_MORTE) {
    fundo(); desloc = OX; desenhar_tiles(); primeiro_plano();
    painel(52, 58, 216, 84);
    texto_cs(78, 3, C(255,110,130), "AKUJI CAIU...");
    texto_cs(116, 1, C(255,255,255), "APERTE A PARA VOLTAR À ESTÁTUA");
    desenhar_akuji(147, 160, 1, 0);
    if (in.confirma && !ant.confirma) {
      hp = hpmax; entrar_sala(spawn_sala, 0); px_ = spawn_x; py_ = spawn_y;
      pvx = pvy = 0; desenterrar(); invuln = 70;
      estado = EST_JOGO;
    }
  } else if (estado == EST_VITORIA) {
    fundo(); desloc = OX; desenhar_tiles(); primeiro_plano();
    painel(24, 32, 272, 146);
    texto_cs(50, 2, C(255,230,150), "AKUJI VENCEU!");
    texto_cs(80, 1, C(255,255,255), "O HERÓI CAIU E OS PODERES");
    texto_cs(94, 1, C(255,255,255), "VOLTARAM PARA O DEMÔNIO ROSA.");
    texto_cs(112, 1, C(170,245,255), "O LABIRINTO FICOU PARA TRÁS.");
    { char vb[64]; snprintf(vb, sizeof vb, "LIVRINHOS %d/7 - OBRIGADO POR JOGAR!", livrinhos); texto_cs(130, 1, C(255,240,190), vb); }
    texto_cs(148, 1, C(190,180,220), "BY DARKNESSMETAL7");
    if ((frame_n / 28) % 2) texto_cs(164, 1, C(170,245,255), "APERTE A");
    desenhar_akuji(118, 196, 1, 1);
    desenhar_akuji(182, 196, -1, 1);
    if (in.confirma && !ant.confirma) estado = EST_TITULO;
  }
  desloc = 0;
  if (estado_antes == EST_TITULO || estado_antes == EST_INTRO ||
      estado_antes == EST_MORTE || estado_antes == EST_VITORIA)
    acabamento();
  ant = in;
}
