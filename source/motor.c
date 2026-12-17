/* Akuji The Demon 3DS - versao redesenhada fiel, EMBUTIDA no .cia.
   Arte, mapas, musicas e textos proprios (nenhum asset do original),
   recriando a estrutura do classico: demonio rosa preso no
   labirinto, caveiras de cristal que aumentam a vida, poderes na
   ordem fogo/dash/wallkick/nuvem/morcego, chefes e o heroi final.
   Sem arquivos de dados no SD: instalou, jogou. Save opcional em
   sdmc:/akuji3ds-save.bin (se nao der pra gravar, joga igual).
   Framebuffer 320x240, salas tela-a-tela como o original. */
#include "motor.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

#define TILE 16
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
  if (x >= 0 && x < FB_W && y >= 0 && y < FB_H) fb[y * FB_W + x] = c;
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
static void texto(int x, int y, int esc, uint32_t c, const char *t) {
  for (int i = 0; t[i]; i++) {
    char ch = t[i];
    if (ch >= 'a' && ch <= 'z') ch -= 32;
    const char *p = strchr(GLIFOS, ch);
    if (!p) continue;
    const unsigned char *g = FONTE[p - GLIFOS];
    for (int r = 0; r < 5; r++) for (int col = 0; col < 3; col++)
      if (g[r] & (4 >> col)) rect(x + i * 4 * esc + col * esc, y + r * esc, esc, esc, c);
  }
}
static int texto_larg(int esc, const char *t) { return (int)strlen(t) * 4 * esc; }
static void texto_c(int y, int esc, uint32_t c, const char *t) {
  texto((FB_W - texto_larg(esc, t)) / 2, y, esc, c, t);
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
 /*0*/ {"PRISAO DO LABIRINTO", Z_PRISAO, 2, {P(3,11,4),P(9,9,4),P(14,11,3)},3, {{0,0,0,0}},0, -1, 4, "O HEROI ROUBOU MEUS PODERES. VOU SAIR DAQUI!", 2},
 /*1*/ {"CORREDOR ESCURO", Z_PRISAO, 1|2|4, {P(2,11,3),P(8,9,4),P(14,11,3),P(8,5,4)},4, {{6,13,3,1}},1, -1, 16, "CAVEIRAS DE CRISTAL AUMENTAM SUA VIDA.", -1},
 /*2*/ {"SALA DO FOGO", Z_CAVERNA, 1|2, {P(3,11,4),P(8,8,4),P(13,11,4)},3, {{0,0,0,0}},0, 18, 3, "PEGUE O PODER DO FOGO NO ALTAR.", -1},
 /*3*/ {"JARDIM DE VINHAS", Z_CAVERNA, 1|2, {P(2,11,3),P(7,8,3),P(12,11,3),P(15,8,3)},4, {{5,13,4,1}},1, -1, -1, NULL, -1},
 /*4*/ {"ARENA DO GOLEM", Z_CAVERNA, 1|4, {P(2,11,3),P(15,11,3),P(8,8,4),P(8,5,4)},4, {{0,0,0,0}},0, -1, -1, NULL, 2},
 /*5*/ {"SUBIDA DO VENTO", Z_BIBLIO, 8|1, {P(14,11,4),P(9,9,3),P(4,11,3),P(8,5,4)},4, {{6,13,6,1}},1, -1, 16, "TOQUE 2X NA DIRECAO PARA CORRER (DASH).", -1},
 /*6*/ {"BIBLIOTECA SOMBRIA", Z_BIBLIO, 2|1|8, {P(2,11,4),P(8,8,4),P(14,11,4),P(8,4,4)},4, {{0,0,0,0}},0, -1, 3, "LIVROS ANTIGOS FALAM DE UM DEMONIO ROSA.", 16},
 /*7*/ {"POCO PROFUNDO", Z_BIBLIO, 2|4, {P(14,11,4),P(9,9,3),P(4,11,3),P(3,7,3),P(13,7,3),P(8,4,4)},6, {{7,13,5,1}},1, -1, 16, "PULO NA PAREDE: WALLKICK.", -1},
 /*8*/ {"TORRE DA LUA", Z_TORRE, 8|2, {P(2,11,4),P(8,8,4),P(14,11,4)},3, {{0,0,0,0}},0, -1, 3, "A NUVEM DA UM AVANCO NO AR (Y OU R).", 16},
 /*9*/ {"PONTE DO CEU", Z_TORRE, 1|2, {P(1,11,3),P(16,11,3)},2, {{4,13,12,1}},1, -1, -1, NULL, -1},
 /*10*/{"CAVERNA DO MORCEGO", Z_TORRE, 1|4, {P(2,11,3),P(8,8,4),P(15,11,3),P(8,5,4)},4, {{6,13,7,1}},1, -1, 3, "SEGURE O PULO CAINDO PARA PLANAR.", -1},
 /*11*/{"ALTAR SELADO", Z_ALTAR, 8|1, {P(14,11,4),P(8,8,4),P(2,11,4)},3, {{0,0,0,0}},0, -1, 15, "A PORTA PEDE 6 CAVEIRAS DE CRISTAL.", 16},
 /*12*/{"TRONO DO HEROI", Z_ALTAR, 2, {P(2,11,3),P(15,11,3),P(8,8,4)},3, {{0,0,0,0}},0, -1, -1, NULL, -1},
 /*13*/{"CELA ESQUECIDA", Z_PRISAO, 8, {P(2,11,4),P(8,8,4),P(14,11,4)},3, {{0,0,0,0}},0, -1, -1, NULL, -1},
 /*14*/{"SOTAO EMPOEIRADO", Z_BIBLIO, 8|2, {P(2,11,3),P(7,8,3),P(12,11,3)},3, {{5,13,4,1}},1, -1, -1, NULL, -1},
 /*15*/{"SALA DO FOGO MAIOR", Z_TORRE, 1, {P(14,11,4),P(8,8,4),P(2,11,4)},3, {{6,13,7,1}},1, -1, 15, "FOGO MAIOR: SEGURE B PARA CARREGAR.", -1},
};
#define NSALAS 16
/* vizinhos: [sala][esq,dir,cima,baixo] */
static const int VIZ[NSALAS][4] = {
 {-1,1,-1,-1},{0,2,13,-1},{1,3,-1,-1},{2,4,-1,-1},{3,-1,5,-1},
 {6,-1,-1,4},{7,5,14,-1},{-1,6,8,-1},{-1,9,-1,7},{8,10,-1,-1},
 {9,-1,11,-1},{12,-1,-1,10},{-1,11,-1,-1},{-1,-1,-1,1},
 {-1,15,-1,6},{14,-1,-1,-1}};
/* poderes: 0 fogo 1 dash 2 wallkick 3 nuvem 4 morcego 5 fogo maior */
static const char *PODER_NOME[] = {"PODER DO FOGO!","DASH! CORRA COM 2 TOQUES","WALLKICK! PULE NA PAREDE",
  "NUVEM! AVANCO NO AR COM Y","MORCEGO! SEGURE PULO E PLANE","FOGO MAIOR! SEGURE B E CARREGUE"};
typedef struct { int sala, x, y, tipo, id; } Item; /* tipo 0 caveira 1 coracao 2 poder */
static const Item ITENS[] = {
 {2,10,7,2,0},{4,10,7,2,1},{7,5,10,2,2},{8,10,7,2,3},{10,10,7,2,4},{15,4,10,2,5},
 {3,16,7,0,0},{5,10,4,0,1},{13,10,7,0,2},{14,8,7,0,3},{9,10,9,0,4},{6,10,3,0,5},
 {1,10,8,1,0},{6,4,10,1,1},{11,4,10,1,2},{8,16,10,1,3}};
#define NITENS 16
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
static int pdir = 1, no_chao = 0, hp = 6, hpmax = 6, caveiras = 0;
static int poderes[6], itens_pegos[NITENS], chefes[3];
static int invuln = 0, dash_t = 0, dash_cd = 0, ar_dash = 1, carga = 0, fogo_cd = 0;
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
  if (s->vinha_x >= 0 && !vinha_queimada[sala] && tx == s->vinha_x && ty >= 8) return 1;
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
static void entrar_sala(int nova, int lado) {
  sala = nova;
  if (lado == 0) { px_ = 18; py_ = 190; }
  else if (lado == 1) { px_ = FB_W - 34; py_ = 190; }
  else if (lado == 2) { px_ = 152; py_ = 18; pvy = 1; }
  else if (lado == 3) { px_ = 152; py_ = FB_H - 70; pvy = -7.5f; }
  memset(tiros, 0, sizeof tiros);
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
             chefe_id == 1 ? "MAGO DA CAVERNA!" : "O HEROI! DEVOLVA MEUS PODERES!");
    aviso_t = 150; som(6);
  }
  musica(SALAS[sala].zona == Z_ALTAR ? 2 : SALAS[sala].zona >= Z_TORRE ? 1 : 0);
}
static void novo_jogo(void) {
  hp = hpmax = 6; caveiras = 0;
  memset(poderes, 0, sizeof poderes); memset(itens_pegos, 0, sizeof itens_pegos);
  memset(chefes, 0, sizeof chefes); memset(vinha_queimada, 0, sizeof vinha_queimada);
  spawn_sala = 0; spawn_x = 48; spawn_y = 190;
  entrar_sala(0, 0); px_ = 48; py_ = 190; pvx = pvy = 0;
  estado = EST_INTRO;
}
static const char *SAVE_PATH = "sdmc:/akuji3ds-save.bin";
static void salvar(void) {
  FILE *f = fopen(SAVE_PATH, "wb");
  if (!f) f = fopen("/tmp/akuji3ds-save.bin", "wb");
  if (!f) return;
  int dados[8 + 6 + NITENS + 3 + NSALAS];
  dados[0] = 0x414B4A49; dados[1] = sala; dados[2] = hp; dados[3] = hpmax;
  dados[4] = caveiras; dados[5] = spawn_sala;
  dados[6] = (int)spawn_x; dados[7] = (int)spawn_y;
  memcpy(dados + 8, poderes, sizeof poderes);
  memcpy(dados + 14, itens_pegos, sizeof itens_pegos);
  memcpy(dados + 14 + NITENS, chefes, sizeof chefes);
  memcpy(dados + 17 + NITENS, vinha_queimada, sizeof vinha_queimada);
  fwrite(dados, sizeof dados, 1, f); fclose(f); tem_save = 1;
}
static int carregar(void) {
  FILE *f = fopen(SAVE_PATH, "rb");
  if (!f) f = fopen("/tmp/akuji3ds-save.bin", "rb");
  if (!f) return 0;
  int dados[8 + 6 + NITENS + 3 + NSALAS];
  int ok = fread(dados, sizeof dados, 1, f) == 1 && dados[0] == 0x414B4A49;
  fclose(f);
  if (!ok) return 0;
  hp = dados[2]; hpmax = dados[3]; caveiras = dados[4];
  spawn_sala = dados[5]; spawn_x = dados[6]; spawn_y = dados[7];
  memcpy(poderes, dados + 8, sizeof poderes);
  memcpy(itens_pegos, dados + 14, sizeof itens_pegos);
  memcpy(chefes, dados + 14 + NITENS, sizeof chefes);
  memcpy(vinha_queimada, dados + 17 + NITENS, sizeof vinha_queimada);
  entrar_sala(spawn_sala, 0); px_ = spawn_x; py_ = spawn_y;
  estado = EST_JOGO;
  return 1;
}
int motor_iniciar(const char *dir) {
  (void)dir; /* embutido: nao precisa de arquivos */
  srand(12345);
  FILE *f = fopen(SAVE_PATH, "rb");
  if (!f) f = fopen("/tmp/akuji3ds-save.bin", "rb");
  tem_save = f != NULL; if (f) fclose(f);
  estado = EST_TITULO; sala = 0; px_ = 48; py_ = 190;
  entrar_sala(0, 0); px_ = 48; py_ = 190;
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
    "AKUJI THE DEMON 3DS\n%s\nVida %d/%d  Caveiras %d/6\nPoderes: %s%s%s%s%s%s\n"
    "D-Pad andar  A pular\nB/X fogo  Y/R nuvem\nSTART pausa  SELECT salvar",
    SALAS[sala].nome, hp, hpmax, caveiras,
    poderes[0] ? "FOGO " : "", poderes[1] ? "DASH " : "",
    poderes[2] ? "WALLKICK " : "", poderes[3] ? "NUVEM " : "",
    poderes[4] ? "MORCEGO " : "", poderes[5] ? "FOGO+ " : "");
  return buf;
}
void motor_debug(char *buf, int cap) {
  snprintf(buf, cap, "estado=%d sala=%d x=%.0f y=%.0f hp=%d caveiras=%d poderes=%d%d%d%d%d%d chefes=%d%d%d",
    estado, sala, px_, py_, hp, caveiras, poderes[0], poderes[1], poderes[2],
    poderes[3], poderes[4], poderes[5], chefes[0], chefes[1], chefes[2]);
}

/* ---------- desenho ---------- */
static const uint32_t ZBG[5][3] = {
 {0,0,0},{0,0,0},{0,0,0},{0,0,0},{0,0,0}};
static void fundo(void) {
  int z = SALAS[sala].zona;
  uint32_t base = z == 0 ? C(38,32,58) : z == 1 ? C(30,44,40) : z == 2 ? C(44,34,24) :
                  z == 3 ? C(24,30,64) : C(52,24,40);
  uint32_t tij = z == 0 ? C(44,38,66) : z == 1 ? C(36,52,46) : z == 2 ? C(52,41,28) :
                 z == 3 ? C(30,37,74) : C(61,30,47);
  rect(0, 0, FB_W, FB_H, base);
  for (int y = 0; y < ROWS; y++) for (int x = 0; x < COLS; x++) {
    if ((x + y) % 2 == 0) rect(x * TILE, y * TILE, TILE, TILE, tij);
    rect(x * TILE, y * TILE + 15, TILE, 1, base);
    if ((x + y) % 2) rect(x * TILE + 8, y * TILE, 1, TILE, base);
  }
  /* janelas com lua na torre/altar, tochas nas outras */
  if (z >= 3) {
    for (int i = 0; i < 3; i++) {
      int wx = 40 + i * 110;
      rect(wx, 26, 34, 48, C(12,16,44)); rect(wx, 26, 34, 3, C(90,80,60));
      rect(wx + 15, 26, 3, 48, C(90,80,60));
      rect(wx + 20, 34, 8, 8, C(240,236,200));
    }
  } else {
    for (int i = 0; i < 3; i++) {
      int tx = 52 + i * 108, chama = (frame_n / 6 + i) % 3;
      rect(tx, 52, 4, 14, C(90,60,30));
      rect(tx - 3, 40 - chama, 10, 12, C(255,140,30));
      rect(tx - 1, 44 - chama, 6, 8, C(255,220,90));
    }
  }
  (void)ZBG;
}
static void desenhar_tiles(void) {
  int z = SALAS[sala].zona;
  uint32_t pedra = z == 1 ? C(70,96,84) : z == 2 ? C(110,84,52) : z == 3 ? C(76,88,140) :
                   z == 4 ? C(120,64,88) : C(92,82,124);
  uint32_t topo = z == 1 ? C(120,170,130) : z == 2 ? C(170,130,80) : z == 3 ? C(140,160,220) :
                  z == 4 ? C(200,110,140) : C(150,140,190);
  for (int ty = 0; ty < ROWS; ty++) for (int tx = 0; tx < COLS; tx++)
    if (solido_tile(tx, ty)) {
      rect(tx * TILE, ty * TILE, TILE, TILE, pedra);
      rect(tx * TILE, ty * TILE, TILE, 4, topo);
      rect(tx * TILE, ty * TILE + 12, TILE, 2, C(0,0,0));
      px(tx * TILE + ((tx * 7 + ty * 3) % 12) + 2, ty * TILE + 7, C(0,0,0));
    }
  const Sala *s = &SALAS[sala];
  for (int i = 0; i < s->nesp; i++) {
    Ret r = s->espinhos[i];
    for (int x = r.x * TILE; x < (r.x + r.w) * TILE; x += 8)
      for (int k = 0; k < 8; k++) rect(x + k, r.y * TILE + 14 - (k < 4 ? k * 3 : (7 - k) * 3), 1, 2, C(220,220,230));
  }
  if (s->vinha_x >= 0 && !vinha_queimada[sala])
    for (int y = 8 * TILE; y < 14 * TILE; y += 6) {
      rect(s->vinha_x * TILE + 6, y, 4, 6, C(40,140,60));
      rect(s->vinha_x * TILE + 1, y + 2, 5, 4, C(60,180,80));
      rect(s->vinha_x * TILE + 10, y + 3, 5, 4, C(60,180,80));
    }
  if (sala == 11 && caveiras < 6) {
    rect(TILE, 8 * TILE, TILE, 6 * TILE, C(90,70,40));
    for (int i = 0; i < 6; i++)
      rect(TILE + 4 + (i % 2) * 6, 8 * TILE + 8 + i * 14, 4, 4,
           i < caveiras ? C(120,240,255) : C(50,50,60));
  }
  if (s->placa_x >= 0) {
    rect(s->placa_x * TILE + 2, 12 * TILE + 4, 12, 10, C(140,100,50));
    rect(s->placa_x * TILE + 7, 13 * TILE, 2, TILE, C(100,70,35));
    texto(s->placa_x * TILE + 5, 12 * TILE + 6, 1, C(60,40,20), "!");
  }
  if (s->estatua_x >= 0) {
    int ex = s->estatua_x * TILE;
    rect(ex + 3, 11 * TILE, 10, 12, C(170,170,190));
    rect(ex + 5, 10 * TILE + 6, 6, 8, C(200,200,220));
    rect(ex + 1, 13 * TILE, 14, 4, C(120,120,140));
    if ((frame_n / 20) % 2) texto(ex - 6, 10 * TILE - 8, 1, C(255,240,160), "SALVAR");
  }
}
static void desenhar_akuji(int x, int y, int dir, int andando) {
  uint32_t rosa = C(255,150,190), rosa2 = C(230,100,150), esc = C(120,40,80);
  int passo = andando ? (frame_n / 6) % 2 : 0;
  rect(x - dir * 8, y + 17, 8, 4, rosa2);                    /* rabo */
  rect(x + (dir > 0 ? -5 : 17), y + 6, 7, 11, esc);          /* asa */
  rect(x + 3, y + 21, 5, 5 - passo, rosa2);                  /* pernas */
  rect(x + 11, y + 21, 5, 4 + passo, rosa2);
  rect(x + 1, y + 10, 17, 12, rosa);                         /* corpo */
  rect(x + 1, y + 18, 17, 4, C(90,40,120));
  rect(x + (dir > 0 ? 16 : -2), y + 12, 5, 8, rosa);         /* braco */
  rect(x, y, 19, 12, rosa);                                  /* cabeca */
  rect(x - 1, y - 6, 4, 7, C(255,240,200));                  /* chifres */
  rect(x + 16, y - 6, 4, 7, C(255,240,200));
  rect(x - 4, y + 3, 4, 6, rosa2);                           /* orelhas */
  rect(x + 19, y + 3, 4, 6, rosa2);
  rect(x + 3, y - 2, 13, 4, C(160,60,140));                  /* cabelo */
  int olho = dir > 0 ? x + 12 : x + 4;
  rect(olho, y + 5, 4, 5, C(30,10,30));
  px(olho + 1, y + 6, C(255,255,255)); px(olho + 2, y + 6, C(255,255,255));
  rect(x + 8, y + 11, 4, 1, esc);
  rect(x + (dir > 0 ? 15 : 2), y + 9, 3, 3, C(255,110,160)); /* bochecha */
}
static void desenhar_inimigo(Ent *e) {
  int x = (int)e->x, y = (int)e->y;
  if (e->tipo == 0) { /* gosma */
    int pula = abs((frame_n / 5 + e->t) % 6 - 3);
    rect(x, y + 8 - pula, 16, 8 + pula, C(80,220,120));
    rect(x + 3, y + 5 - pula, 3, 4, C(20,60,30));
    rect(x + 10, y + 5 - pula, 3, 4, C(20,60,30));
  } else if (e->tipo == 1) { /* morcego */
    int asa = (frame_n / 4) % 2 ? -4 : 2;
    rect(x - 6, y + 4 + asa, 8, 4, C(90,60,140));
    rect(x + 14, y + 4 + asa, 8, 4, C(90,60,140));
    rect(x + 3, y + 2, 10, 10, C(130,90,190));
    rect(x + 5, y + 5, 2, 2, C(255,60,60)); rect(x + 10, y + 5, 2, 2, C(255,60,60));
  } else if (e->tipo == 2) { /* esqueleto */
    rect(x + 3, y, 10, 9, C(235,230,210));
    rect(x + 5, y + 3, 2, 3, C(20,20,30)); rect(x + 9, y + 3, 2, 3, C(20,20,30));
    rect(x + 4, y + 9, 8, 7, C(210,205,190));
    rect(x + 4, y + 16, 3, 6, C(210,205,190)); rect(x + 9, y + 16, 3, 6, C(210,205,190));
    rect(x + (e->dir > 0 ? 12 : 0), y + 8, 4, 3, C(180,180,200));
  } else { /* aranha */
    for (int i = 0; i < 4; i++) {
      rect(x - 4, y + 4 + i * 3, 6, 2, C(60,40,80));
      rect(x + 14, y + 4 + i * 3, 6, 2, C(60,40,80));
    }
    rect(x + 2, y + 2, 12, 11, C(100,70,140));
    rect(x + 5, y + 5, 2, 2, C(255,80,80)); rect(x + 9, y + 5, 2, 2, C(255,80,80));
  }
}
static void desenhar_chefe(void) {
  int x = (int)chefe_x, y = (int)chefe_y;
  if (chefe_id == 0) { /* golem */
    rect(x, y, 40, 44, C(120,120,135)); rect(x + 6, y - 14, 28, 16, C(140,140,155));
    rect(x + 11, y - 8, 5, 5, C(255,80,40)); rect(x + 24, y - 8, 5, 5, C(255,80,40));
    rect(x - 12, y + 4, 12, 30, C(105,105,120)); rect(x + 40, y + 4, 12, 30, C(105,105,120));
    rect(x + 4, y + 44, 12, 14, C(105,105,120)); rect(x + 24, y + 44, 12, 14, C(105,105,120));
    rect(x + 14, y + 14, 12, 12, C(255,160,60));
  } else if (chefe_id == 1) { /* mago */
    rect(x + 4, y + 12, 24, 38, C(70,40,140));
    rect(x + 8, y, 16, 14, C(240,200,170));
    rect(x + 2, y - 12, 28, 6, C(50,30,110)); rect(x + 9, y - 24, 14, 13, C(60,36,130));
    rect(x + 11, y + 5, 3, 3, C(30,20,60)); rect(x + 19, y + 5, 3, 3, C(30,20,60));
    rect(x + 28, y - 6, 3, 34, C(140,100,50)); rect(x + 25, y - 12, 9, 9, C(160,240,255));
  } else { /* heroi */
    rect(x + 6, y + 14, 22, 34, C(220,225,240));
    rect(x + 6, y + 14, 22, 10, C(60,90,200));
    rect(x + 9, y, 16, 15, C(250,210,175));
    rect(x + 8, y - 4, 18, 6, C(240,200,70));
    rect(x + 12, y + 6, 3, 3, C(30,40,80)); rect(x + 20, y + 6, 3, 3, C(30,40,80));
    rect(x - 8, y + 16, 12, 26, C(200,60,60));
    rect(x + 28, y + 10, 4, 30, C(230,235,245)); rect(x + 26, y + 8, 8, 4, C(240,200,70));
    rect(x + 8, y + 48, 7, 12, C(80,80,110)); rect(x + 20, y + 48, 7, 12, C(80,80,110));
  }
  /* barra do chefe */
  rect(60, 26, 200, 8, C(40,20,30));
  rect(61, 27, 198 * chefe_hp / chefe_max, 6, C(255,70,70));
}
static void desenhar_item(const Item *it) {
  int x = it->x * TILE, y = it->y * TILE + ((frame_n / 10) % 2 ? -2 : 0);
  if (it->tipo == 0) { /* caveira de cristal */
    rect(x + 3, y + 2, 10, 9, C(170,245,255));
    rect(x + 5, y + 5, 2, 3, C(20,60,90)); rect(x + 9, y + 5, 2, 3, C(20,60,90));
    rect(x + 5, y + 11, 6, 3, C(140,220,240));
    px(x + 4, y + 3, C(255,255,255));
  } else if (it->tipo == 1) {
    rect(x + 2, y + 3, 5, 5, C(255,80,110)); rect(x + 9, y + 3, 5, 5, C(255,80,110));
    rect(x + 3, y + 7, 10, 4, C(255,80,110)); rect(x + 5, y + 11, 6, 3, C(230,50,90));
    rect(x + 7, y + 14, 2, 2, C(230,50,90)); px(x + 4, y + 4, C(255,255,255));
  } else { /* altar de poder */
    rect(x, y + 12, 16, 4, C(150,130,90));
    uint32_t c = it->id == 0 || it->id == 5 ? C(255,140,30) : it->id == 1 ? C(120,240,255) :
                 it->id == 2 ? C(160,255,160) : it->id == 3 ? C(240,240,255) : C(200,140,255);
    rect(x + 5, y, 6, 10, c); rect(x + 3, y + 3, 10, 5, c);
    if ((frame_n / 8) % 2) rect(x + 7, y - 4, 2, 3, C(255,255,200));
  }
}
static void hud(void) {
  rect(0, 0, FB_W, 34, C(16,12,32));
  for (int i = 0; i < hpmax; i++) {
    int x = 8 + i * 13;
    uint32_t c = i < hp ? C(255,80,110) : C(70,50,70);
    rect(x, 8, 4, 4, c); rect(x + 6, 8, 4, 4, c);
    rect(x + 1, 11, 8, 4, c); rect(x + 3, 15, 4, 3, c);
  }
  rect(8, 22, 9, 8, C(170,245,255)); rect(10, 24, 2, 2, C(20,60,90)); rect(13, 24, 2, 2, C(20,60,90));
  char b[16]; snprintf(b, sizeof b, "X%d/6", caveiras);
  texto(20, 23, 1, C(255,255,255), b);
  const char *sigla[] = {"FOGO","DASH","PAREDE","NUVEM","MORCEGO","FOGO+"};
  int x = 90;
  for (int i = 0; i < 6; i++) if (poderes[i]) {
    texto(x, 23, 1, C(255,230,150), sigla[i]);
    x += texto_larg(1, sigla[i]) + 8;
  }
  if (aviso_t > 0) {
    int w = texto_larg(1, aviso) + 12;
    rect((FB_W - w) / 2, 200, w, 16, C(20,14,36));
    texto_c(205, 1, C(255,240,190), aviso);
  }
}
static void desenhar_jogo(void) {
  fundo(); desenhar_tiles();
  for (int i = 0; i < NITENS; i++)
    if (ITENS[i].sala == sala && !itens_pegos[i]) desenhar_item(&ITENS[i]);
  for (int i = 0; i < nents; i++) if (ents[i].vivo) desenhar_inimigo(&ents[i]);
  if (chefe_id >= 0) desenhar_chefe();
  for (int i = 0; i < MAXT; i++) if (tiros[i].vivo) {
    uint32_t c = tiros[i].do_jogador ? C(255,150,40) : C(180,120,255);
    rect((int)tiros[i].x, (int)tiros[i].y, tiros[i].dano > 1 ? 10 : 7, 6, c);
    rect((int)tiros[i].x + 2, (int)tiros[i].y + 1, 3, 3, C(255,240,180));
  }
  if (!(invuln > 0 && (frame_n / 3) % 2))
    desenhar_akuji((int)px_ - 3, (int)py_ - 6, pdir, no_chao && fabsf(pvx) > 0.3f);
  if (carga > 10) rect((int)px_ + (pdir > 0 ? 16 : -8), (int)py_ + 6, 8, 8, C(255,180,60));
  hud();
}

/* ---------- logica ---------- */
static void dano_jogador(int d) {
  if (invuln > 0 || estado != EST_JOGO) return;
  hp -= d; invuln = 70; som(3);
  pvx = -pdir * 2.2f; pvy = -3.2f;
  if (hp <= 0) { estado = EST_MORTE; som(7); musica(2); }
}
static void atirar(float x, float y, float vx, float vy, int dano, int do_jogador) {
  for (int i = 0; i < MAXT; i++) if (!tiros[i].vivo) {
    tiros[i] = (Tiro){x, y, vx, vy, 1, dano, do_jogador, 0}; return;
  }
}
static void pegar_itens(void) {
  for (int i = 0; i < NITENS; i++) {
    if (ITENS[i].sala != sala || itens_pegos[i]) continue;
    float ix = ITENS[i].x * TILE, iy = ITENS[i].y * TILE;
    if (ITENS[i].tipo == 2 && ITENS[i].id == 1 && !chefes[0]) continue;
    if (ITENS[i].tipo == 2 && ITENS[i].id == 4 && !chefes[1]) continue;
    if (fabsf(px_ + 7 - (ix + 8)) < 16 && fabsf(py_ + 10 - (iy + 8)) < 20) {
      itens_pegos[i] = 1;
      if (ITENS[i].tipo == 0) {
        caveiras++; hpmax += 1; hp = hpmax;
        snprintf(aviso, sizeof aviso, "CAVEIRA DE CRISTAL! VIDA MAXIMA AUMENTOU!");
        aviso_t = 170; som(5);
      } else if (ITENS[i].tipo == 1) {
        hp = hp + 3 > hpmax ? hpmax : hp + 3;
        snprintf(aviso, sizeof aviso, "VIDA RECUPERADA!"); aviso_t = 90; som(4);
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
    chefe_y = 120 + sinf(frame_n * 0.04f) * 26;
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
    dano_jogador(1);
}
static void logica_jogo(Entrada in) {
  int apertou_pulo = in.pulo && !ant.pulo;
  int apertou_fogo = in.fogo && !ant.fogo;
  int apertou_esp = in.especial && !ant.especial;
  if (in.pausa && !ant.pausa) { estado = EST_PAUSA; return; }
  if (in.cancela && !ant.cancela) { /* SELECT: salvar */
    spawn_sala = sala; spawn_x = px_; spawn_y = py_; salvar();
    snprintf(aviso, sizeof aviso, "JOGO SALVO!"); aviso_t = 100; som(4);
  }
  /* placa / estatua com cima */
  const Sala *s = &SALAS[sala];
  if (in.cima && !ant.cima) {
    if (s->placa && s->placa_x >= 0 && fabsf(px_ - s->placa_x * TILE) < 22) {
      snprintf(aviso, sizeof aviso, "%s", s->placa); aviso_t = 240; som(4);
    }
    if (s->estatua_x >= 0 && fabsf(px_ - s->estatua_x * TILE) < 24) {
      spawn_sala = sala; spawn_x = px_; spawn_y = py_; hp = hpmax; salvar();
      snprintf(aviso, sizeof aviso, "ESTATUA: VIDA CHEIA E JOGO SALVO!");
      aviso_t = 170; som(5);
    }
  }
  /* dash com toque duplo */
  int dir_in = in.dir ? 1 : in.esq ? -1 : 0;
  if (dir_in && dir_in != (ant.dir ? 1 : ant.esq ? -1 : 0)) {
    if (poderes[1] && dir_in == ultimo_toque_dir && frame_n - ultimo_toque_t < 16 && dash_cd <= 0) {
      dash_t = 13; dash_cd = 34; pdir = dir_in; som(2);
    }
    ultimo_toque_dir = dir_in; ultimo_toque_t = frame_n;
  }
  if (dir_in) pdir = dir_in;
  float vel = dash_t > 0 ? 4.6f : 2.1f;
  pvx = dir_in * vel;
  /* gravidade / planar */
  float grav = 0.38f;
  if (!no_chao && poderes[4] && in.pulo && pvy > 0.7f) grav = 0.05f, pvy = 0.7f;
  pvy += grav;
  if (pvy > 7) pvy = 7;
  if (apertou_pulo) {
    if (no_chao) { pvy = -7.6f; no_chao = 0; som(1); }
    else if (poderes[2] && (colide(px_ - 2, py_, 14, 19) || colide(px_ + 2, py_, 14, 19))) {
      pvy = -7.8f; pvx = colide(px_ - 2, py_, 14, 19) ? 3.4f : -3.4f;
      pdir = pvx > 0 ? 1 : -1; som(1);
      px_ += pvx * 2;
    }
  }
  if (!in.pulo && pvy < -3) pvy = -3; /* pulo variavel */
  if (apertou_esp && poderes[3] && !no_chao && ar_dash) {
    ar_dash = 0; dash_t = 12; pvy = 0; pvx = pdir * 5.0f; som(2);
  }
  if (dash_t > 0) { pvx = pdir * (poderes[3] && !no_chao ? 5.0f : 4.6f); if (!no_chao) pvy = 0; }
  /* fogo / carga */
  if (fogo_cd > 0) fogo_cd--;
  if (poderes[0]) {
    if (in.fogo && poderes[5]) carga++;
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
  /* mover X */
  px_ += pvx;
  if (colide(px_, py_, 14, 19)) {
    while (colide(px_, py_, 14, 19)) px_ -= pvx > 0 ? 0.5f : -0.5f;
  }
  /* mover Y */
  py_ += pvy; no_chao = 0;
  if (colide(px_, py_, 14, 19)) {
    while (colide(px_, py_, 14, 19)) py_ -= pvy > 0 ? 0.5f : -0.5f;
    if (pvy > 0) { no_chao = 1; ar_dash = 1; }
    pvy = 0;
  }
  if (dash_t > 0) dash_t--;
  if (dash_cd > 0) dash_cd--;
  if (invuln > 0) invuln--;
  /* espinhos */
  for (int i = 0; i < s->nesp; i++) {
    Ret r = s->espinhos[i];
    if (px_ + 12 > r.x * TILE && px_ + 2 < (r.x + r.w) * TILE &&
        py_ + 19 > r.y * TILE + 6 && py_ < (r.y + 1) * TILE) {
      dano_jogador(1);
      py_ = 150; pvy = -5;
    }
  }
  /* trocar de sala */
  if (px_ <= 17 && VIZ[sala][0] >= 0 && chefe_id < 0) entrar_sala(VIZ[sala][0], 1);
  else if (px_ >= FB_W - 31 && VIZ[sala][1] >= 0 && chefe_id < 0) entrar_sala(VIZ[sala][1], 0);
  else if (py_ <= 17 && VIZ[sala][2] >= 0 && chefe_id < 0) entrar_sala(VIZ[sala][2], 3);
  else if (py_ >= FB_H - 35 && VIZ[sala][3] >= 0 && chefe_id < 0) entrar_sala(VIZ[sala][3], 2);
  if (px_ < 16) px_ = 16;
  if (px_ > FB_W - 30) px_ = FB_W - 30;
  if (py_ < 16) py_ = 16;
  if (py_ > FB_H - 36 && VIZ[sala][3] < 0) {
    if (sala == 9) { dano_jogador(1); px_ = 30; py_ = 150; pvx = pvy = 0; }
    else py_ = FB_H - 36;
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
    if (fabsf(px_ + 7 - (e->x + 8)) < 15 && fabsf(py_ + 10 - (e->y + 10)) < 17)
      dano_jogador(1);
  }
  logica_chefe();
  /* tiros */
  for (int i = 0; i < MAXT; i++) {
    Tiro *t = &tiros[i];
    if (!t->vivo) continue;
    t->x += t->vx; t->y += t->vy; t->t++;
    if (t->x < 8 || t->x > FB_W - 14 || t->y < 8 || t->y > FB_H - 14 || t->t > 110) { t->vivo = 0; continue; }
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
      t->vivo = 0; dano_jogador(1);
    }
  }
  if (aviso_t > 0) aviso_t--;
}

void motor_frame(Entrada in) {
  frame_n++;
  if (estado == EST_TITULO) {
    fundo(); desenhar_tiles();
    rect(30, 34, 260, 92, C(24,16,44));
    texto_c(48, 3, C(255,170,210), "AKUJI");
    texto_c(76, 2, C(255,240,200), "THE DEMON 3DS");
    texto_c(98, 1, C(200,220,255), "VERSAO REDESENHADA FIEL - PT-BR");
    desenhar_akuji(152, 140, 1, 1);
    if ((frame_n / 28) % 2) texto_c(182, 1, C(255,255,255), "APERTE A PARA COMECAR");
    if (tem_save) texto_c(198, 1, C(170,245,255), "APERTE Y PARA CONTINUAR");
    texto_c(212, 1, C(190,180,220), "BY DARKNESSMETAL7");
    if (in.confirma && !ant.confirma) novo_jogo();
    else if (in.especial && !ant.especial && tem_save) carregar();
  } else if (estado == EST_INTRO) {
    fundo(); desenhar_tiles();
    rect(24, 40, 272, 130, C(20,14,40));
    texto_c(54, 2, C(255,170,210), "AKUJI, O DEMONIO ROSA");
    texto_c(84, 1, C(255,255,255), "O HEROI ROUBOU MEUS PODERES");
    texto_c(98, 1, C(255,255,255), "E ME PRENDEU NESTE LABIRINTO.");
    texto_c(116, 1, C(255,240,190), "ACHE AS 6 CAVEIRAS DE CRISTAL,");
    texto_c(130, 1, C(255,240,190), "RECUPERE SEUS PODERES E FUJA!");
    if ((frame_n / 28) % 2) texto_c(150, 1, C(170,245,255), "APERTE A");
    desenhar_akuji(152, 190, 1, 0);
    if (in.confirma && !ant.confirma) estado = EST_JOGO;
  } else if (estado == EST_JOGO) {
    logica_jogo(in);
    desenhar_jogo();
  } else if (estado == EST_PODER) {
    desenhar_jogo();
    rect(44, 84, 232, 64, C(24,16,48));
    texto_c(96, 2, C(255,230,150), "NOVO PODER!");
    texto_c(122, 1, C(255,255,255), aviso);
    if (in.confirma && !ant.confirma) { estado = EST_JOGO; aviso_t = 0; }
  } else if (estado == EST_PAUSA) {
    desenhar_jogo();
    rect(70, 60, 180, 110, C(20,14,40));
    texto_c(74, 2, C(255,255,255), "PAUSA");
    texto_c(104, 1, C(255,240,190), SALAS[sala].nome);
    texto_c(122, 1, C(255,255,255), "START: CONTINUAR");
    texto_c(138, 1, C(255,255,255), "SELECT: SALVAR");
    texto_c(154, 1, C(170,245,255), "CAVEIRAS E PODERES NO HUD");
    if (in.pausa && !ant.pausa) estado = EST_JOGO;
    if (in.cancela && !ant.cancela) {
      spawn_sala = sala; spawn_x = px_; spawn_y = py_; salvar();
      snprintf(aviso, sizeof aviso, "JOGO SALVO!"); aviso_t = 100;
    }
  } else if (estado == EST_MORTE) {
    fundo();
    texto_c(80, 3, C(255,90,110), "AKUJI CAIU...");
    texto_c(126, 1, C(255,255,255), "APERTE A PARA VOLTAR A ESTATUA");
    desenhar_akuji(152, 160, 1, 0);
    if (in.confirma && !ant.confirma) {
      hp = hpmax; entrar_sala(spawn_sala, 0); px_ = spawn_x; py_ = spawn_y;
      estado = EST_JOGO;
    }
  } else if (estado == EST_VITORIA) {
    fundo(); desenhar_tiles();
    rect(24, 36, 272, 140, C(24,16,48));
    texto_c(50, 2, C(255,230,150), "AKUJI VENCEU!");
    texto_c(80, 1, C(255,255,255), "O HEROI CAIU E OS PODERES");
    texto_c(94, 1, C(255,255,255), "VOLTARAM PARA O DEMONIO ROSA.");
    texto_c(112, 1, C(170,245,255), "O LABIRINTO FICOU PARA TRAS.");
    texto_c(130, 1, C(255,240,190), "OBRIGADO POR JOGAR!");
    texto_c(148, 1, C(190,180,220), "BY DARKNESSMETAL7");
    desenhar_akuji(120, 190, 1, 1);
    desenhar_akuji(186, 190, -1, 1);
    if (in.confirma && !ant.confirma) estado = EST_TITULO;
  }
  ant = in;
}
