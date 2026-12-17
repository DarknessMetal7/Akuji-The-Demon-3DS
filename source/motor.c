/* Akuji The Demon 3DS - versao redesenhada fiel, EMBUTIDA no .cia.
   Arte, mapas, musicas e textos proprios (nenhum asset do original),
   recriando a estrutura do classico: demonio rosa preso no
   labirinto, caveiras de cristal que aumentam a vida, poderes na
   ordem fogo/dash/wallkick/nuvem/morcego, chefes e o heroi final.
   Sem arquivos de dados no SD: instalou, jogou. Save opcional em
   sdmc:/akuji3ds-save.bin (se nao der pra gravar, joga igual).
   Framebuffer 400x240 nativo (tela de cima cheia, sem barras):
   salas 320x240 como o original, centradas, com o cenario
   estendido nas laterais e detalhe pixel a pixel (dithering,
   grao nos tiles, sombreamento nos sprites). */
#include "motor.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

#define TILE 16
#define MUNDO_W 320 /* largura da sala; tela cheia tem 400 */
#define OX ((FB_W - MUNDO_W) / 2) /* 40: mundo centrado */
static int desloc = 0; /* OX ao desenhar o mundo, 0 no fundo/HUD */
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
  else if (lado == 1) { px_ = MUNDO_W - 34; py_ = 190; }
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
  if (x < 0 || x >= FB_W || y < 0 || y >= FB_H || alfa <= 0) return;
  fb[y * FB_W + x] = mistura(fb[y * FB_W + x], c, alfa > 255 ? 255 : alfa);
}
static void rect_a(int x, int y, int w, int h, uint32_t c, int alfa) {
  for (int j = y; j < y + h; j++) for (int i = x; i < x + w; i++) pxa(i, j, c, alfa);
}
static unsigned hash2(int x, int y) {
  unsigned h = (unsigned)x * 374761393u + (unsigned)y * 668265263u;
  h = (h ^ (h >> 13)) * 1274126177u;
  return h ^ (h >> 16);
}
static void brilho(int cx, int cy, int raio, uint32_t c, int alfa) {
  for (int y = cy - raio; y <= cy + raio; y++)
    for (int x = cx - raio; x <= cx + raio; x++) {
      int dx = x - cx, dy = y - cy, d2 = dx * dx + dy * dy;
      if (d2 < raio * raio) pxa(x, y, c, alfa * (raio * raio - d2) / (raio * raio));
    }
}
static void sombra_chao(int cx, int y, int w) {
  for (int i = -w; i <= w; i++) {
    int a = 90 - abs(i) * 90 / (w + 1);
    pxa(cx + i, y, C(8, 4, 16), a);
    pxa(cx + i, y + 1, C(8, 4, 16), a / 2);
  }
}
static void painel(int x, int y, int w, int h) {
  rect_a(x + 3, y + 4, w, h, C(0, 0, 0), 110);
  for (int j = 0; j < h; j++)
    rect(x, y + j, w, 1, mistura(C(46, 30, 72), C(24, 16, 44), j * 255 / h));
  rect(x, y, w, 2, C(214, 172, 92)); rect(x, y + h - 2, w, 2, C(140, 104, 52));
  rect(x, y, 2, h, C(214, 172, 92)); rect(x + w - 2, y, 2, h, C(140, 104, 52));
  rect(x + 4, y + 4, w - 8, 1, C(120, 90, 160));
  rect(x + 4, y + h - 5, w - 8, 1, C(90, 64, 130));
  const int cx[4] = {x + 5, x + w - 8, x + 5, x + w - 8};
  const int cy[4] = {y + 5, y + 5, y + h - 8, y + h - 8};
  for (int i = 0; i < 4; i++) { rect(cx[i], cy[i], 3, 3, C(255, 220, 130)); px(cx[i] + 1, cy[i] + 1, C(160, 110, 40)); }
}
static void texto_s(int x, int y, int esc, uint32_t c, const char *t) {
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
  for (int r = 0; r < h; r++) {
    const char *linha = rows[r];
    for (int col = 0; linha[col] && col < w; col++) {
      char ch = linha[col];
      if (ch == '.' || ch == ' ') continue;
      uint32_t c = 0; int achou = 0;
      for (int i = 0; i < npal; i++) if (pal[i].ch == ch) { c = pal[i].c; achou = 1; break; }
      if (!achou) continue;
      int dx = flip ? (w - 1 - col) : col;
      /* luz de cima/esquerda: cada subpixel ganha seu tom */
      for (int sy = 0; sy < esc; sy++) for (int sx = 0; sx < esc; sx++) {
        int luz = (h - r) * 26 / h + (w - col) * 10 / w
                + (esc - sy) * 7 / esc + (esc - sx) * 3 / esc;
        uint32_t c2 = luz > 24 ? mistura(c, C(255, 255, 255), luz - 24)
                               : mistura(c, C(10, 4, 20), 24 - luz);
        px(x + dx * esc + sx, y + r * esc + sy, c2);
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
    rect(tx, ty, 2, 2, i % 2 ? rabo : rabo_d);
  }
  int pxp = rx - dir * 10, pyp = y + 14;
  rect(pxp, pyp, 3, 3, rabo_d); rect(pxp + (dir > 0 ? -2 : 3), pyp + 1, 2, 1, rabo_d);
  /* asinha batendo quando no ar */
  if (no_ar && (frame_n / 4) % 2) y -= 1;
  static const Pal pal[] = {
    {'K',0},{'Y',0},{'M',0},{'m',0},{'P',0},{'p',0},{'E',0},{'W',0},
    {'B',0},{'V',0},{'v',0},{'G',0},{'A',0},{'a',0}};
  Pal p[14]; memcpy(p, pal, sizeof p);
  p[0].c = C(58, 26, 64);   p[1].c = C(255, 240, 200); p[2].c = C(196, 74, 158);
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
}

/* ---------- fundos por zona ---------- */
static void tocha(int tx, int ty, int semente) {
  int f = (frame_n / 5 + semente) % 3;
  brilho(tx + 2, ty - 6, 26, C(255, 150, 60), 42);
  rect(tx, ty, 4, 12, C(96, 62, 34));
  rect(tx - 1, ty + 10, 6, 3, C(70, 44, 24));
  rect(tx - 2, ty - 3, 8, 4, C(60, 40, 26));
  /* chama em gota animada */
  rect(tx - 2, ty - 9 - f, 8, 7, C(255, 120, 28));
  rect(tx - 1, ty - 12 - f, 6, 5, C(255, 160, 40));
  rect(tx + 1, ty - 15 - f, 3, 5, C(255, 190, 70));
  rect(tx, ty - 8, 4, 5, C(255, 226, 130));
  px(tx + 1, ty - 6, C(255, 252, 220));
  if ((frame_n + semente * 17) % 23 == 0) px(tx + 2, ty - 18 - f, C(255, 200, 110));
}
/* camada extra: neblina, raios, reflexos e miudezas por zona */
static void fundo_detalhe(int z) {
  /* neblina baixa em faixas onduladas */
  for (int f = 0; f < 3; f++) {
    int base_y = 192 + f * 14;
    for (int x = 0; x < FB_W; x += 4) {
      int yy = base_y + (int)(sinf((x + frame_n / 3 + f * 60) * 0.045f) * 3);
      rect_a(x, yy, 4, 3, C(210, 220, 255), 14 + f * 8);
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
    for (int i = 0; i < 26; i++) /* poeira no raio */
      pxa(150 + OX + (hash2(i, 51) % 90), 104 + (hash2(i, 53) % 76),
          C(230, 238, 255), 60 + (i % 3) * 40);
  } else if (z == 1) { /* pocinhas refletindo os cristais */
    for (int i = 0; i < 6; i++) {
      int cx = 36 + i * 66 + (hash2(i, 61) % 20);
      brilho(cx, 222, 20, i % 2 ? C(120, 240, 255) : C(200, 150, 255), 34);
      rect_a(cx - 16, 220, 32, 2, C(190, 245, 255), 70);
      rect_a(cx - 10, 223, 20, 1, C(255, 255, 255), 60);
    }
  } else if (z == 2) { /* lamparinas penduradas */
    for (int i = 0; i < 3; i++) {
      int cx = 66 + i * 134, f = (frame_n / 5 + i) % 3;
      rect(cx, 14, 1, 30, C(60, 44, 28));
      brilho(cx, 52, 34, C(255, 190, 100), 42);
      rect(cx - 5, 44, 11, 13, C(70, 50, 30));
      rect(cx - 3, 46, 7, 9, C(255, 196, 96));
      rect(cx - 1, 47 - f, 3, 6, C(255, 240, 190));
    }
  } else if (z == 3) { /* colina da frente, pinheiros e estrela cadente */
    for (int x = 0; x < FB_W; x++) {
      int alt = 20 + (int)(sinf(x * 0.017f + 2.0f) * 9);
      rect(x, 214 - alt, 1, alt, C(18, 24, 56));
    }
    for (int i = 0; i < 9; i++) {
      int tx = 14 + i * 48 + (hash2(i, 71) % 18), ty = 196 + (hash2(i, 73) % 8);
      for (int j = 0; j < 18; j++) {
        int larg = 2 + j / 2;
        rect(tx - larg / 2, ty - 18 + j, larg, 1, C(14, 34, 40));
      }
      rect(tx - 1, ty, 3, 6, C(30, 20, 26));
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
      rect(cx - 2, 210, 5, 10, C(244, 236, 214));
      rect(cx - 1, 203 - f, 3, 6, C(255, 180, 70));
      px(cx, 205 - f, C(255, 250, 220));
    }
  }
  /* brilhos miudos espalhados (mais pixels vivos) */
  for (int i = 0; i < 46; i++) {
    int sx = hash2(i, 91 + z) % FB_W, sy = 20 + (hash2(i, 97) % 196);
    if (((frame_n / 14) + i) % 5 == 0) pxa(sx, sy, C(255, 246, 214), 120);
  }
}
static void fundo(void) {
  int z = SALAS[sala].zona;
  uint32_t topo = z == 0 ? C(26, 22, 48) : z == 1 ? C(16, 30, 30) : z == 2 ? C(34, 24, 18) :
                  z == 3 ? C(10, 14, 44) : C(40, 16, 34);
  uint32_t baixo = z == 0 ? C(48, 40, 72) : z == 1 ? C(30, 52, 44) : z == 2 ? C(58, 42, 26) :
                   z == 3 ? C(38, 44, 92) : C(74, 30, 52);
  for (int y = 0; y < FB_H; y++) { /* gradiente com dithering */
    uint32_t c0 = mistura(topo, baixo, y * 255 / FB_H);
    uint32_t c1 = mistura(topo, baixo, (y + 7 > FB_H ? FB_H : y + 7) * 255 / FB_H);
    for (int x = 0; x < FB_W; x++) px(x, y, ((x ^ y) & 1) ? c1 : c0);
  }
  if (z == 0) { /* prisao: parede de pedra, janela gradeada, correntes */
    for (int ty = 0; ty < ROWS; ty++) for (int tx = -3; tx < COLS + 3; tx++) {
      int bx = OX + tx * TILE + (ty % 2 ? -8 : 0);
      uint32_t c = mistura(C(52, 46, 78), C(66, 58, 94), (hash2(tx, ty) % 5) * 40);
      rect(bx + 1, ty * TILE + 1, TILE - 2, TILE - 2, c);
      rect(bx + 1, ty * TILE + 1, TILE - 2, 2, mistura(c, C(255, 255, 255), 26));
      if (hash2(tx * 3, ty * 7) % 9 == 0) { /* rachadura */
        px(bx + 5, ty * TILE + 4, C(30, 26, 48)); px(bx + 6, ty * TILE + 7, C(30, 26, 48));
        px(bx + 5, ty * TILE + 10, C(30, 26, 48));
      }
      for (int i = 0; i < 5; i++) /* grao da pedra */
        px(bx + 2 + (hash2(tx * 7 + i, ty) % 11), ty * TILE + 3 + (hash2(tx, ty * 7 + i) % 10),
           i % 2 ? mistura(c, C(255, 255, 255), 34) : mistura(c, C(0, 0, 0), 44));
      if (ty > 11 && hash2(tx, ty * 5) % 4 == 0) /* musgo embaixo */
        rect(bx + 3, ty * TILE + 11, 6, 3, C(52, 96, 62));
    }
    int wx = 132 + OX, wy = 44; /* janela com lua */
    brilho(wx + 28, wy + 30, 60, C(150, 170, 255), 26);
    rect(wx - 4, wy - 4, 64, 76, C(70, 62, 96));
    for (int j = 0; j < 68; j++) rect(wx, wy + j, 56, 1, mistura(C(14, 20, 58), C(52, 64, 120), j * 255 / 68));
    rect(wx + 36, wy + 8, 13, 13, C(246, 240, 205));
    rect(wx + 33, wy + 11, 19, 7, C(246, 240, 205));
    px(wx + 40, wy + 12, C(220, 212, 180)); px(wx + 45, wy + 16, C(220, 212, 180));
    for (int i = 0; i < 12; i++) px(wx + (hash2(i, 3) % 52), wy + (hash2(i, 9) % 40), C(255, 255, 230));
    for (int i = 0; i < 4; i++) rect(wx + 6 + i * 14, wy, 3, 68, C(28, 24, 40));
    rect(wx, wy + 32, 56, 3, C(28, 24, 40));
    for (int i = 0; i < 2; i++) { /* correntes penduradas */
      int cx = 44 + OX + i * 224;
      for (int j = 0; j < 9; j++) {
        rect(cx + (j % 2), 16 + j * 6, 4, 5, C(96, 96, 112));
        rect(cx + 1 + (j % 2), 17 + j * 6, 2, 3, C(40, 40, 54));
      }
      rect(cx - 2, 70, 8, 6, C(80, 80, 96));
    }
    tocha(52 + OX, 74, 1); tocha(262 + OX, 74, 2);
  } else if (z == 1) { /* caverna: estratos, estalactites, cristais */
    for (int y = 0; y < FB_H; y += 12) {
      uint32_t c = mistura(C(24, 42, 40), C(44, 66, 56), (hash2(0, y) % 5) * 40);
      for (int x = 0; x < FB_W; x += 8) {
        int yy = y + (int)(sinf((x + y * 3) * 0.05f) * 3);
        rect(x, yy, 8, 12, mistura(c, C(0, 0, 0), (hash2(x, y) % 4) * 22));
      }
    }
    for (int i = 0; i < 14; i++) { /* estalactites */
      int sx = 12 + i * 30 + (hash2(i, 1) % 12), comp = 18 + (hash2(i, 2) % 30);
      for (int j = 0; j < comp; j++) {
        int larg = 9 - j * 8 / comp;
        rect(sx - larg / 2, 14 + j, larg, 1, mistura(C(58, 84, 74), C(30, 48, 44), j * 255 / comp));
      }
      px(sx, 14 + comp, C(190, 240, 230));
    }
    for (int i = 0; i < 8; i++) { /* cristais brilhantes */
      int cx = 30 + i * 54 + (hash2(i, 4) % 18), cy = 196 + (hash2(i, 6) % 16);
      uint32_t cc = i % 2 ? C(120, 240, 255) : C(200, 150, 255);
      brilho(cx, cy, 20, cc, 44);
      rect(cx - 2, cy - 12, 5, 14, cc); rect(cx - 6, cy - 6, 4, 8, mistura(cc, C(0, 0, 0), 60));
      rect(cx + 4, cy - 8, 4, 10, mistura(cc, C(255, 255, 255), 50));
      px(cx, cy - 10, C(255, 255, 255));
    }
    for (int i = 0; i < 10; i++) { /* cogumelos */
      int mx = 22 + i * 40 + (hash2(i, 8) % 14), my = 214;
      rect(mx + 2, my, 3, 6, C(232, 220, 196));
      rect(mx - 2, my - 4, 11, 5, C(200, 70, 90));
      px(mx + 1, my - 3, C(255, 240, 230)); px(mx + 5, my - 2, C(255, 240, 230));
    }
    tocha(70 + OX, 84, 3); tocha(244 + OX, 84, 4);
  } else if (z == 2) { /* biblioteca: estantes de livros e velas */
    for (int s = 0; s < 6; s++) {
      int sx = 18 + OX - 78 + s * 78;
      rect(sx - 4, 36, 68, 178, C(58, 38, 22));
      rect(sx - 4, 36, 68, 5, C(84, 56, 32));
      for (int pr = 0; pr < 4; pr++) {
        int py = 48 + pr * 42;
        int bx = sx;
        while (bx < sx + 56) {
          int larg = 5 + (hash2(bx, pr + s * 9) % 5);
          int alt = 26 + (hash2(bx * 2, pr) % 8);
          static const uint32_t cores[] = {0, 0, 0, 0, 0, 0};
          (void)cores;
          uint32_t c = (uint32_t[]){C(150, 52, 58), C(52, 96, 140), C(62, 140, 84),
            C(170, 128, 52), C(116, 66, 150), C(176, 96, 52)}[hash2(bx, pr * 3 + s) % 6];
          rect(bx, py + 34 - alt, larg, alt, mistura(c, C(0, 0, 0), 46));
          rect(bx, py + 34 - alt, larg, 3, mistura(c, C(255, 255, 255), 40));
          rect(bx + 1, py + 38 - alt, larg - 2, 2, C(232, 210, 150));
          bx += larg + 1;
        }
        rect(sx - 4, py + 34, 68, 5, C(84, 56, 32));
      }
    }
    rect_a(0, 0, FB_W, FB_H, C(20, 12, 8), 46);
    for (int i = 0; i < 3; i++) { /* velas */
      int cx = 56 + OX + i * 104, f = (frame_n / 5 + i) % 3;
      brilho(cx, 66, 30, C(255, 180, 90), 40);
      rect(cx - 2, 68, 5, 12, C(244, 236, 214));
      rect(cx - 1, 60 - f, 3, 7, C(255, 170, 60));
      px(cx, 62 - f, C(255, 248, 210));
    }
  } else if (z == 3) { /* torre: ceu noturno, lua, montanhas, castelo */
    for (int i = 0; i < 130; i++) {
      int sx = hash2(i, 11) % FB_W, sy = 16 + (hash2(i, 13) % 150);
      int tw = ((frame_n / 18) + i) % 4;
      px(sx, sy, tw ? C(230, 236, 255) : C(140, 150, 210));
      if (i % 13 == 0) { px(sx - 1, sy, C(160, 170, 230)); px(sx + 1, sy, C(160, 170, 230)); }
    }
    brilho(262 + OX, 58, 52, C(220, 228, 255), 40);
    for (int j = -20; j <= 20; j++) {
      int larg = (int)(sqrtf(400.0f - j * j));
      rect(262 + OX - larg, 58 + j, larg * 2, 1, C(248, 242, 210));
    }
    rect(250 + OX, 50, 7, 7, C(224, 216, 186)); rect(264 + OX, 62, 9, 9, C(224, 216, 186));
    rect(254 + OX, 66, 5, 5, C(232, 224, 196));
    for (int i = 0; i < 4; i++) { /* nuvens passando */
      int cx = ((hash2(i, 21) % 440) + frame_n / (6 + i * 2)) % 460 - 40;
      int cy = 44 + i * 26;
      rect_a(cx, cy, 52, 7, C(90, 100, 160), 70);
      rect_a(cx + 10, cy - 5, 30, 6, C(90, 100, 160), 60);
    }
    for (int x = 0; x < FB_W; x++) { /* montanhas longe */
      int alt = 44 + (int)(sinf(x * 0.021f) * 16 + sinf(x * 0.007f) * 12);
      rect(x, 196 - alt, 1, alt, C(30, 36, 78));
      if ((x % 37) == 0) px(x, 196 - alt + 8, C(255, 220, 150));
    }
    rect(28 + OX, 128, 16, 58, C(22, 26, 62)); /* castelo longe */
    rect(24 + OX, 120, 24, 10, C(22, 26, 62));
    rect(30 + OX, 106, 12, 16, C(22, 26, 62));
    px(35 + OX, 100, C(255, 90, 110)); rect(35 + OX, 100, 7, 4, C(255, 90, 110));
    rect(34 + OX, 140, 4, 6, C(255, 220, 150)); rect(34 + OX, 158, 4, 6, C(255, 220, 150));
  } else { /* altar: templo, vitral, pilares, estandartes */
    for (int ty = 0; ty < ROWS; ty++) for (int tx = -3; tx < COLS + 3; tx++) {
      uint32_t c = mistura(C(66, 36, 56), C(84, 46, 70), (hash2(tx, ty) % 5) * 36);
      rect(OX + tx * TILE + 1, ty * TILE + 1, TILE - 2, TILE - 2, c);
    }
    int vx = 124 + OX, vy = 30; /* vitral */
    brilho(vx + 36, vy + 44, 66, C(255, 150, 170), 30);
    rect(vx - 5, vy - 5, 82, 98, C(96, 70, 60));
    for (int j = 0; j < 88; j++) for (int i = 0; i < 72; i++) {
      uint32_t c = (i / 12 + j / 14) % 3 == 0 ? C(190, 60, 90) :
                   (i / 12 + j / 14) % 3 == 1 ? C(90, 80, 190) : C(240, 180, 80);
      px(vx + i, vy + j, mistura(c, C(30, 16, 40), (hash2(i / 6, j / 6) % 4) * 30));
    }
    rect(vx + 26, vy + 18, 20, 20, C(255, 226, 160)); /* lua do vitral */
    rect(vx + 30, vy + 22, 12, 12, C(190, 60, 90));
    for (int i = 0; i < 6; i++) rect(vx + i * 14, vy, 2, 88, C(40, 26, 34));
    for (int i = 0; i < 6; i++) rect(vx, vy + i * 16, 72, 2, C(40, 26, 34));
    for (int i = 0; i < 2; i++) { /* pilares + estandartes */
      int pxp = 30 + OX + i * 244;
      rect(pxp, 30, 18, 190, C(96, 74, 84));
      rect(pxp - 3, 24, 24, 10, C(130, 102, 110));
      rect(pxp - 3, 212, 24, 10, C(130, 102, 110));
      for (int j = 0; j < 8; j++) rect(pxp + 3 + j * 2, 36, 1, 172, C(74, 56, 66));
      int bx = i ? pxp - 26 : pxp + 22;
      rect(bx, 40, 22, 58, C(150, 36, 58));
      rect(bx, 40, 22, 4, C(214, 172, 92));
      for (int j = 0; j < 10; j++) rect(bx + j, 98 + j, 22 - j * 2, 1, C(150, 36, 58));
      rect(bx + 8, 56, 6, 6, C(255, 226, 160));
      rect(bx + 10, 62, 2, 8, C(255, 226, 160));
    }
    tocha(84 + OX, 96, 5); tocha(228 + OX, 96, 6);
  }
  fundo_detalhe(z);
  /* poeira / vagalumes flutuando */
  for (int i = 0; i < 36; i++) {
    int dx = (hash2(i, 31) % FB_W + frame_n / (9 + i % 5)) % FB_W;
    int dy = 40 + (hash2(i, 37) % 170) + (int)(sinf((frame_n + i * 40) * 0.03f) * 4);
    pxa(dx, dy, C(255, 240, 200), 70 + (i % 3) * 30);
  }
  /* vinheta */
  for (int i = 0; i < 14; i++) {
    rect_a(0, i, FB_W, 1, C(6, 4, 14), (14 - i) * 7);
    rect_a(0, FB_H - 1 - i, FB_W, 1, C(6, 4, 14), (14 - i) * 7);
    rect_a(i, 0, 1, FB_H, C(6, 4, 14), (14 - i) * 6);
    rect_a(FB_W - 1 - i, 0, 1, FB_H, C(6, 4, 14), (14 - i) * 6);
  }
}

/* ---------- tiles texturizados ---------- */
static void desenhar_tiles(void) {
  int z = SALAS[sala].zona;
  uint32_t pedra = z == 1 ? C(66, 92, 80) : z == 2 ? C(104, 78, 50) : z == 3 ? C(72, 84, 136) :
                   z == 4 ? C(112, 60, 82) : C(88, 78, 118);
  uint32_t topo = z == 1 ? C(96, 176, 110) : z == 2 ? C(176, 134, 82) : z == 3 ? C(150, 168, 226) :
                  z == 4 ? C(214, 120, 148) : C(158, 148, 198);
  uint32_t escuro = mistura(pedra, C(0, 0, 0), 110);
  /* sombra projetada das plataformas */
  for (int ty = 0; ty < ROWS; ty++) for (int tx = 0; tx < COLS; tx++)
    if (solido_tile(tx, ty) && !solido_tile(tx, ty + 1))
      rect_a(tx * TILE, (ty + 1) * TILE, TILE, 7, C(6, 4, 14), 66);
  for (int ty = 0; ty < ROWS; ty++) for (int tx = 0; tx < COLS; tx++) {
    if (!solido_tile(tx, ty)) continue;
    int x = tx * TILE, y = ty * TILE;
    int exp_topo = !solido_tile(tx, ty - 1);
    uint32_t base = mistura(pedra, C(255, 255, 255), (hash2(tx, ty) % 4) * 14);
    base = mistura(base, C(0, 0, 0), (hash2(tx * 5, ty) % 3) * 16);
    rect(x, y, TILE, TILE, base);
    /* fiadas de tijolo/pedra */
    rect(x, y + 5, TILE, 1, escuro);
    rect(x, y + 11, TILE, 1, escuro);
    int junta = (ty % 2) ? 4 : 11;
    rect(x + junta, y, 1, 5, escuro);
    rect(x + ((junta + 8) % 16), y + 6, 1, 5, escuro);
    rect(x + junta, y + 12, 1, 4, escuro);
    /* grao fino: salpicos claros e escuros pixel a pixel */
    for (int i = 0; i < 12; i++) {
      int gx = x + (hash2(tx * 9 + i, ty) % 14) + 1;
      int gy = y + (hash2(tx, ty * 9 + i) % 14) + 1;
      px(gx, gy, i % 3 ? mistura(base, C(255, 255, 255), 38 + (i % 4) * 16)
                       : mistura(base, C(0, 0, 0), 52));
    }
    /* poros e musgo escorrendo */
    if (hash2(tx * 17, ty * 3) % 7 == 0)
      rect(x + 3 + (hash2(tx, ty) % 9), y + 6, 2, 6, mistura(base, C(46, 120, 66), 120));
    if (hash2(tx * 13, ty * 7) % 11 == 0) {
      px(x + 4, y + 3, escuro); px(x + 5, y + 6, escuro); px(x + 4, y + 9, escuro);
      px(x + 6, y + 12, escuro);
    }
    if (!solido_tile(tx - 1, ty)) rect(x, y, 2, TILE, mistura(base, C(255, 255, 255), 52));
    if (!solido_tile(tx + 1, ty)) rect(x + TILE - 2, y, 2, TILE, escuro);
    if (!solido_tile(tx, ty + 1)) rect(x, y + TILE - 3, TILE, 3, escuro);
    if (exp_topo) { /* tampo: pedra clara, musgo/grama, flores */
      rect(x, y, TILE, 4, topo);
      rect(x, y, TILE, 1, mistura(topo, C(255, 255, 255), 90));
      rect(x, y + 4, TILE, 1, escuro);
      if (z == 1 || z == 0) {
        for (int i = 0; i < 4; i++) {
          int gx = x + (hash2(tx * 7 + i, ty) % 13) + 1;
          rect(gx, y - 3 - (hash2(i, tx) % 3), 2, 4, z == 1 ? C(110, 210, 120) : C(90, 150, 100));
        }
        if (hash2(tx, ty * 3) % 6 == 0) {
          px(x + 8, y - 4, C(255, 150, 190)); px(x + 7, y - 3, C(255, 190, 215));
          px(x + 9, y - 3, C(255, 190, 215)); px(x + 8, y - 3, C(255, 240, 170));
        }
      }
      if (z == 3) for (int i = 0; i < 3; i++) /* neve/brilho lunar */
        px(x + (hash2(tx + i, ty) % 14) + 1, y + 1, C(255, 255, 255));
    }
  }
  const Sala *s = &SALAS[sala];
  for (int i = 0; i < s->nesp; i++) { /* espinhos metalicos */
    Ret r = s->espinhos[i];
    rect(r.x * TILE, (r.y + 1) * TILE - 3, r.w * TILE, 3, C(52, 48, 66));
    for (int x = r.x * TILE; x < (r.x + r.w) * TILE; x += 8) {
      for (int k = 0; k < 8; k++) {
        int alt = k < 4 ? (k + 1) * 3 : (8 - k) * 3;
        rect(x + k, (r.y + 1) * TILE - 3 - alt, 1, alt, k < 4 ? C(226, 230, 242) : C(150, 156, 178));
      }
      px(x + 3, r.y * TILE + 1, C(255, 255, 255));
    }
  }
  if (s->vinha_x >= 0 && !vinha_queimada[sala]) { /* parede de vinhas */
    int vx = s->vinha_x * TILE;
    for (int y = 8 * TILE; y < 14 * TILE; y += 4) {
      rect(vx + 6 + (int)(sinf(y * 0.14f) * 2), y, 4, 5, C(34, 104, 48));
      rect(vx + 1, y + 1, 7, 5, C(52, 156, 70));
      rect(vx + 9, y + 2, 7, 5, C(66, 180, 84));
      px(vx + 3, y + 2, C(140, 230, 150)); px(vx + 12, y + 3, C(140, 230, 150));
      if ((y / 4) % 5 == 0) { px(vx + 8, y, C(255, 150, 190)); px(vx + 7, y + 1, C(255, 190, 215)); }
    }
  }
  if (sala == 11 && caveiras < 6) { /* porta selada do altar */
    int dx = TILE;
    rect(dx - 2, 7 * TILE + 8, TILE + 4, 6 * TILE + 8, C(70, 52, 66));
    for (int j = 0; j < 6 * TILE; j += 12) {
      rect(dx, 8 * TILE + j, TILE, 10, mistura(C(112, 78, 46), C(0, 0, 0), (j / 12 % 2) * 36));
      rect(dx, 8 * TILE + j, TILE, 2, C(150, 108, 62));
    }
    rect(dx + 6, 8 * TILE, 4, 6 * TILE, C(70, 70, 84));
    for (int i = 0; i < 6; i++) {
      int cy = 8 * TILE + 10 + i * 15;
      if (i < caveiras) brilho(dx + 8, cy + 3, 11, C(120, 240, 255), 70);
      rect(dx + 5, cy, 7, 6, i < caveiras ? C(170, 245, 255) : C(52, 48, 62));
      px(dx + 6, cy + 2, C(20, 40, 60)); px(dx + 9, cy + 2, C(20, 40, 60));
    }
  }
  if (s->placa_x >= 0) { /* placa de madeira */
    int x = s->placa_x * TILE;
    sombra_chao(x + 8, 14 * TILE - 1, 9);
    rect(x + 7, 12 * TILE + 12, 3, TILE + 4, C(92, 62, 34));
    rect(x, 12 * TILE, 17, 13, C(150, 104, 54));
    rect(x, 12 * TILE, 17, 2, C(186, 138, 78));
    rect(x, 12 * TILE + 6, 17, 1, C(110, 74, 38));
    rect(x, 12 * TILE + 12, 17, 1, C(92, 62, 34));
    px(x + 2, 12 * TILE + 2, C(70, 48, 26)); px(x + 14, 12 * TILE + 2, C(70, 48, 26));
    texto_s(x + 7, 12 * TILE + 3, 1, C(255, 240, 190), "!");
    if ((frame_n / 24) % 2) brilho(x + 8, 12 * TILE + 6, 12, C(255, 220, 140), 30);
  }
  if (s->estatua_x >= 0) { /* estatua que cura/salva */
    int ex = s->estatua_x * TILE;
    brilho(ex + 8, 11 * TILE, 30, C(255, 236, 170), 34);
    sombra_chao(ex + 8, 14 * TILE - 1, 12);
    rect(ex - 2, 13 * TILE + 8, 20, 8, C(104, 104, 126));
    rect(ex - 2, 13 * TILE + 8, 20, 2, C(160, 160, 186));
    rect(ex + 2, 11 * TILE + 6, 12, 22, C(168, 168, 192));      /* manto */
    rect(ex + 4, 11 * TILE + 6, 3, 22, C(205, 205, 228));
    rect(ex + 10, 11 * TILE + 8, 3, 20, C(128, 128, 152));
    rect(ex - 4, 10 * TILE + 10, 7, 14, C(150, 150, 176));      /* asas */
    rect(ex + 13, 10 * TILE + 10, 7, 14, C(150, 150, 176));
    rect(ex + 4, 10 * TILE - 2, 8, 9, C(196, 196, 218));        /* cabeca */
    rect(ex + 3, 10 * TILE - 7, 10, 3, C(255, 226, 140));       /* aureola */
    px(ex + 6, 10 * TILE + 2, C(90, 90, 116)); px(ex + 10, 10 * TILE + 2, C(90, 90, 116));
    rect(ex + 6, 11 * TILE + 12, 5, 5, C(255, 150, 190));       /* coracao */
    if ((frame_n / 20) % 2) texto_s(ex - 8, 9 * TILE + 2, 1, C(255, 240, 170), "SALVAR");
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
  } else if (e->tipo == 1) {
    blit(x - 2, y, SPR_MORCEGO[(frame_n / 5 + e->t) % 2], 9, 18, px_ < e->x,
         PALETA({'K', C(40, 26, 66)}, {'B', C(138, 96, 198)}, {'A', C(96, 64, 148)},
                {'E', C(255, 70, 80)}, {'W', C(255, 255, 255)}), 1);
  } else if (e->tipo == 2) {
    int passo = (frame_n / 7 + e->t) % 2;
    sombra_chao(x + 8, y + 17, 8);
    blit(x, y + 8 + passo, SPR_ESQUELETO, 14, 15, e->dir < 0,
         PALETA({'K', C(74, 70, 62)}, {'W', C(240, 234, 214)}), 1);
    int sx = e->dir > 0 ? x + 14 : x - 6; /* espada enferrujada */
    rect(sx, y + 10, 3, 12, C(196, 202, 216));
    rect(sx - 2, y + 20, 7, 2, C(150, 110, 60));
  } else {
    int bal = (int)(sinf((frame_n + e->t) * 0.08f) * 2);
    rect(x + 7, 16, 1, y - 16 + bal, C(200, 200, 220)); /* fio */
    blit(x, y + bal, SPR_ARANHA, 9, 14, 0,
         PALETA({'K', C(38, 26, 56)}, {'A', C(112, 78, 154)}, {'E', C(255, 80, 90)}), 1);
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
    int cx = px_ < chefe_x ? x - 14 : x + 52; /* cajado com cristal */
    rect(cx, y - 20, 3, 58, C(140, 100, 54));
    brilho(cx + 1, y - 18, 16, C(140, 240, 255), 80);
    rect(cx - 3, y - 24, 9, 11, C(150, 240, 255));
    px(cx, y - 21, C(255, 255, 255));
  } else {
    blit(x - 12, y + 2, SPR_HEROI, 20, 21, px_ < chefe_x,
         PALETA({'K', C(52, 44, 66)}, {'Y', C(246, 206, 84)}, {'y', C(214, 168, 54)},
                {'F', C(252, 214, 178)}, {'E', C(40, 52, 96)}, {'A', C(226, 232, 246)},
                {'a', C(176, 186, 212)}, {'W', C(96, 130, 220)}, {'B', C(255, 220, 110)},
                {'C', C(206, 62, 70)}, {'c', C(164, 42, 54)}, {'S', C(214, 220, 234)},
                {'s', C(160, 168, 190)}, {'D', C(84, 84, 116)}), 3);
  }
  for (int i = 0; i < 10; i++) { /* faiscas ao redor do chefe */
    int sx = x - 14 + (hash2(i, frame_n / 9) % 72);
    int sy = y - 18 + (hash2(i, frame_n / 9 + 40) % 66);
    if (((frame_n / 7) + i) % 3 == 0) pxa(sx, sy, C(255, 226, 170), 150);
  }
  /* barra do chefe ornamentada */
  const char *nome = chefe_id == 0 ? "GOLEM DE PEDRA" : chefe_id == 1 ? "MAGO DA CAVERNA" : "O HEROI";
  painel(56, 38, 208, 24);
  texto_cs(43, 1, C(255, 230, 190), nome);
  rect(64, 53, 192, 5, C(52, 24, 36));
  int larg = 190 * chefe_hp / chefe_max;
  for (int i = 0; i < larg; i++)
    rect(65 + i, 54, 1, 3, mistura(C(255, 92, 92), C(255, 180, 90), i * 255 / 190));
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
static void desenhar_item(const Item *it) {
  int x = it->x * TILE, y = it->y * TILE + ((frame_n / 12) % 2 ? -2 : 0);
  if (it->tipo == 0) {
    brilho(x + 8, y + 6, 20, C(130, 235, 255), 58);
    blit(x + 1, y, SPR_CAVEIRA, 10, 12, 0,
         PALETA({'K', C(38, 96, 128)}, {'C', C(176, 246, 255)}, {'c', C(120, 214, 242)},
                {'W', C(255, 255, 255)}, {'E', C(24, 70, 104)}), 1);
    if ((frame_n / 9) % 3 == 0) { px(x + 2, y - 3, C(255, 255, 255)); px(x + 14, y + 2, C(255, 255, 255)); }
  } else if (it->tipo == 1) {
    brilho(x + 6, y + 5, 16, C(255, 110, 150), 52);
    blit(x + 1, y + 1, SPR_CORACAO, 9, 11, 0,
         PALETA({'K', C(120, 30, 56)}, {'R', C(255, 88, 122)}, {'r', C(222, 52, 92)},
                {'W', C(255, 220, 230)}), 1);
  } else { /* altar de poder com orbe brilhante */
    uint32_t c = it->id == 0 || it->id == 5 ? C(255, 150, 44) : it->id == 1 ? C(120, 240, 255) :
                 it->id == 2 ? C(150, 255, 160) : it->id == 3 ? C(240, 244, 255) : C(206, 150, 255);
    brilho(x + 8, y + 4, 24, c, 66);
    sombra_chao(x + 8, y + 17, 10);
    rect(x - 1, y + 12, 18, 5, C(150, 128, 96));
    rect(x - 1, y + 12, 18, 2, C(196, 170, 128));
    rect(x + 2, y + 9, 12, 4, C(120, 100, 74));
    int pulso = (frame_n / 8) % 2;
    rect(x + 4 - pulso, y - 2 - pulso, 8 + pulso * 2, 11 + pulso, c);
    rect(x + 2, y + 1, 12, 6, c);
    rect(x + 5, y - 1, 4, 5, mistura(c, C(255, 255, 255), 150));
    px(x + 6, y, C(255, 255, 255));
    if ((frame_n / 7) % 3 == 0) { px(x - 2, y - 5, C(255, 246, 200)); px(x + 17, y + 3, C(255, 246, 200)); }
  }
}
static void hud(void) {
  for (int j = 0; j < 34; j++) { /* HUD na largura cheia da tela */
    uint32_t c0 = mistura(C(30, 20, 54), C(16, 11, 34), j * 255 / 34);
    uint32_t c1 = mistura(C(30, 20, 54), C(16, 11, 34), (j + 5) * 255 / 34);
    for (int x = -OX; x < FB_W - OX; x++) px(x, j, ((x ^ j) & 1) ? c1 : c0);
  }
  rect(-OX, 33, FB_W, 1, C(214, 172, 92));
  rect(-OX, 32, FB_W, 1, C(110, 84, 46));
  for (int i = 0; i < hpmax; i++) {
    int x = 6 + i * 12;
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
  const char *sigla[] = {"FOGO", "DASH", "PAREDE", "NUVEM", "MORCEGO", "FOGO+"};
  const uint32_t pcores[] = {0, 0, 0, 0, 0, 0};
  (void)pcores;
  int x = 66;
  for (int i = 0; i < 6; i++) if (poderes[i]) {
    uint32_t c = i == 0 || i == 5 ? C(255, 170, 80) : i == 1 ? C(140, 240, 255) :
                 i == 2 ? C(160, 255, 170) : i == 3 ? C(240, 244, 255) : C(216, 170, 255);
    int w = texto_larg(1, sigla[i]) + 12;
    rect_a(x, 19, w, 11, C(10, 6, 22), 150);
    rect(x, 19, w, 1, c); rect(x, 29, w, 1, mistura(c, C(0, 0, 0), 90));
    rect(x + 3, 22, 5, 5, c); px(x + 4, 23, C(255, 255, 255));
    texto_s(x + 10, 21, 1, C(255, 244, 214), sigla[i]);
    x += w + 4;
  }
  texto_s(FB_W - OX - texto_larg(1, SALAS[sala].nome) - 8, 8, 1, C(216, 204, 244), SALAS[sala].nome);
  if (aviso_t > 0) {
    int w = texto_larg(1, aviso) + 20;
    if (w > 308) w = 308;
    painel((MUNDO_W - w) / 2, 196, w, 22);
    texto_cs(203, 1, C(255, 240, 190), aviso);
  }
}
static void desenhar_jogo(void) {
  fundo(); desloc = OX; desenhar_tiles();
  for (int i = 0; i < NITENS; i++)
    if (ITENS[i].sala == sala && !itens_pegos[i]) desenhar_item(&ITENS[i]);
  for (int i = 0; i < nents; i++) if (ents[i].vivo) desenhar_inimigo(&ents[i]);
  if (chefe_id >= 0) desenhar_chefe();
  for (int i = 0; i < MAXT; i++) if (tiros[i].vivo) {
    int tx = (int)tiros[i].x, ty = (int)tiros[i].y;
    if (tiros[i].do_jogador) { /* bola de fogo com rastro */
      brilho(tx + 4, ty + 3, tiros[i].dano > 1 ? 18 : 13, C(255, 140, 50), 80);
      rect(tx, ty, 9, 7, C(255, 120, 32));
      rect(tx + 2, ty - 1, 6, 9, C(255, 170, 60));
      rect(tx + 3, ty + 1, 4, 4, C(255, 240, 180));
      int dir = tiros[i].vx > 0 ? -1 : 1;
      rect(tx + dir * -6 + (dir > 0 ? 9 : -5), ty + 2, 5, 3, C(255, 90, 30));
    } else {
      brilho(tx + 4, ty + 3, 13, C(180, 120, 255), 70);
      rect(tx, ty, 8, 7, C(150, 90, 230));
      rect(tx + 2, ty + 1, 4, 4, C(230, 200, 255));
    }
  }
  sombra_chao((int)px_ + 7, (int)py_ + 20, 11);
  if (!(invuln > 0 && (frame_n / 3) % 2))
    desenhar_akuji((int)px_ - 6, (int)py_ - 9, pdir, no_chao && fabsf(pvx) > 0.3f);
  if (carga > 10) {
    int cx = (int)px_ + (pdir > 0 ? 18 : -4), cy = (int)py_ + 8;
    brilho(cx, cy, 10 + carga / 6, C(255, 160, 60), 90);
    rect(cx - 4, cy - 4, 8, 8, C(255, 180, 70));
    rect(cx - 2, cy - 2, 4, 4, C(255, 248, 210));
  }
  if (dash_t > 0) /* rastro do dash */
    rect_a((int)px_ - pdir * 14, (int)py_ + 2, 16, 14, C(255, 170, 210), 60);
  hud(); desloc = 0;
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
  else if (px_ >= MUNDO_W - 31 && VIZ[sala][1] >= 0 && chefe_id < 0) entrar_sala(VIZ[sala][1], 0);
  else if (py_ <= 17 && VIZ[sala][2] >= 0 && chefe_id < 0) entrar_sala(VIZ[sala][2], 3);
  else if (py_ >= FB_H - 35 && VIZ[sala][3] >= 0 && chefe_id < 0) entrar_sala(VIZ[sala][3], 2);
  if (px_ < 16) px_ = 16;
  if (px_ > MUNDO_W - 30) px_ = MUNDO_W - 30;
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
      t->vivo = 0; dano_jogador(1);
    }
  }
  if (aviso_t > 0) aviso_t--;
}

void motor_frame(Entrada in) {
  frame_n++;
  if (estado == EST_TITULO) {
    fundo(); desloc = OX; desenhar_tiles();
    painel(30, 30, 260, 98);
    texto_cs(48, 3, C(255,170,210), "AKUJI");
    texto_cs(76, 2, C(255,240,200), "THE DEMON 3DS");
    texto_cs(98, 1, C(200,220,255), "VERSAO REDESENHADA FIEL - PT-BR");
    desenhar_akuji(147, 148, 1, 1);
    if ((frame_n / 28) % 2) texto_cs(182, 1, C(255,255,255), "APERTE A PARA COMECAR");
    if (tem_save) texto_cs(198, 1, C(170,245,255), "APERTE Y PARA CONTINUAR");
    texto_cs(212, 1, C(190,180,220), "BY DARKNESSMETAL7");
    if (in.confirma && !ant.confirma) novo_jogo();
    else if (in.especial && !ant.especial && tem_save) carregar();
  } else if (estado == EST_INTRO) {
    fundo(); desloc = OX; desenhar_tiles();
    painel(24, 36, 272, 136);
    texto_cs(54, 2, C(255,170,210), "AKUJI, O DEMONIO ROSA");
    texto_cs(84, 1, C(255,255,255), "O HEROI ROUBOU MEUS PODERES");
    texto_cs(98, 1, C(255,255,255), "E ME PRENDEU NESTE LABIRINTO.");
    texto_cs(116, 1, C(255,240,190), "ACHE AS 6 CAVEIRAS DE CRISTAL,");
    texto_cs(130, 1, C(255,240,190), "RECUPERE SEUS PODERES E FUJA!");
    if ((frame_n / 28) % 2) texto_cs(150, 1, C(170,245,255), "APERTE A");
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
    if (in.confirma && !ant.confirma) { estado = EST_JOGO; aviso_t = 0; }
  } else if (estado == EST_PAUSA) {
    desenhar_jogo(); desloc = OX;
    painel(66, 56, 188, 118);
    texto_cs(74, 2, C(255,255,255), "PAUSA");
    texto_cs(104, 1, C(255,240,190), SALAS[sala].nome);
    texto_cs(122, 1, C(255,255,255), "START: CONTINUAR");
    texto_cs(138, 1, C(255,255,255), "SELECT: SALVAR");
    texto_cs(154, 1, C(170,245,255), "CAVEIRAS E PODERES NO HUD");
    if (in.pausa && !ant.pausa) estado = EST_JOGO;
    if (in.cancela && !ant.cancela) {
      spawn_sala = sala; spawn_x = px_; spawn_y = py_; salvar();
      snprintf(aviso, sizeof aviso, "JOGO SALVO!"); aviso_t = 100;
    }
  } else if (estado == EST_MORTE) {
    fundo(); desloc = OX;
    texto_cs(80, 3, C(255,90,110), "AKUJI CAIU...");
    texto_cs(126, 1, C(255,255,255), "APERTE A PARA VOLTAR A ESTATUA");
    desenhar_akuji(152, 160, 1, 0);
    if (in.confirma && !ant.confirma) {
      hp = hpmax; entrar_sala(spawn_sala, 0); px_ = spawn_x; py_ = spawn_y;
      estado = EST_JOGO;
    }
  } else if (estado == EST_VITORIA) {
    fundo(); desloc = OX; desenhar_tiles();
    painel(24, 32, 272, 146);
    texto_cs(50, 2, C(255,230,150), "AKUJI VENCEU!");
    texto_cs(80, 1, C(255,255,255), "O HEROI CAIU E OS PODERES");
    texto_cs(94, 1, C(255,255,255), "VOLTARAM PARA O DEMONIO ROSA.");
    texto_cs(112, 1, C(170,245,255), "O LABIRINTO FICOU PARA TRAS.");
    texto_cs(130, 1, C(255,240,190), "OBRIGADO POR JOGAR!");
    texto_cs(148, 1, C(190,180,220), "BY DARKNESSMETAL7");
    desenhar_akuji(118, 196, 1, 1);
    desenhar_akuji(182, 196, -1, 1);
    if (in.confirma && !ant.confirma) estado = EST_TITULO;
  }
  desloc = 0;
  ant = in;
}
