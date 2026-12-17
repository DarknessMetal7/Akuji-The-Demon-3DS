/* Ver motor.h. Formatos lidos (documentados pelo source port em
   Object Pascal de AbdullahTrees/akuji, MIT, e conferidos aqui):
   - bmp.qda: QDA0, diretorio em 0x100, entradas de 268 bytes
     (offset, tamanho, tamanho, nome[256]); conteudo = BMPs crus.
   - map/NNN.map: 6 int32 (larg,alt,tileW,tileH,cols,rows) +
     uint16 por tile; 0xFFFF = vazio.
   - data/stage.dat: CSV 16 colunas (surf,spr,3 mapas,3 tilesets,...,
     terreno na ultima).
   - data/surfNNN.dat: CSV nome,larg,alt por slot (bitmap do QDA).
   - data/sprNNN.dat: CSV 7 ints -> grade de frames.
   - data/evNNN.dat: CSV opcode,flagReq,flagBloq,tileX,tileY,ParamA,ParamB.
     ParamA: "TTTT-K-args" (tipo da entidade + letra). ParamB: programa
     "guard-subop-args" separado por '/' e '.'.
   - data/save.dat: registro cru de 4580 bytes (flags + campos).
   - lang/*.po: dialogo por chave "tkNNN:i"; pt.po por cima do en.po.
   Colorkey dos sprites: preto puro, como no original. */
#include "motor.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <math.h>

static uint32_t fb[FB_W * FB_H];
static char g_dir[256] = "";
static char g_erro[1024] = "";
static char g_status[512] = "";
static int g_tem_dados = 0, g_frame = 0;
static int g_musica_pedido = -1, g_som_fila[16], g_som_ini = 0, g_som_fim = 0;

uint32_t *motor_fb(void) { return fb; }
const char *motor_erro(void) { return g_erro; }
const char *motor_status(void) { return g_status; }
const char *motor_dir_dados(void) { return g_dir; }
int motor_tem_dados(void) { return g_tem_dados; }
int motor_musica_pedido(void) { int m = g_musica_pedido; g_musica_pedido = -1; return m; }
int motor_som_pedido(void) {
  if (g_som_ini == g_som_fim) return -1;
  int s = g_som_fila[g_som_ini % 16]; g_som_ini++; return s;
}
static void pedir_som(int id) { if (g_som_fim - g_som_ini < 16) g_som_fila[g_som_fim++ % 16] = id; }
static uint32_t RGB(int r, int g, int b) {
  return ((uint32_t)r << 24) | ((uint32_t)g << 16) | ((uint32_t)b << 8) | 255;
}
static void fb_ret(int x, int y, int w, int h, uint32_t c) {
  for (int j = y; j < y + h; j++) {
    if (j < 0 || j >= FB_H) continue;
    for (int i = x; i < x + w; i++)
      if (i >= 0 && i < FB_W) fb[j * FB_W + i] = c;
  }
}
/* fonte propria 5x7 (ASCII, sem acentos) p/ textos pt-BR do motor */
static const char *FONTE =
 "                                   "
 "  ###  ###  ###  ###   ##       ###"
 " ## # ## # ## # ## # ## # ## # ## #"
 "  ## ########## # # #### #### ###  "
 "  #   ### ###   ###   ## ####   #  "
 "##   ###  #### ##### ####  ###  ###"
 " ###  #    ##  ### ########### ####"
 "  ###  ###  ###  ###  ###  ###  ###"
 "  ### ### ###  ###  ###   ###   ###"
 "###   ###  ###   ##  ###  ### ###  "
 "  #    #   ###  ###  ###   #    #  "
 "  #    #    #  #####  #    #    #  "
 " ###  ###  ###  ### ###  ###  ###  "
 "###################################"
 " ###  ###  ###  ###  ###  ###  ### "
 "   #    #   #    #   ##   #   ##   "
 " ###  # # #### ####### #  # #  ### "
 " ##    #    #    #    #    #   ####"
 "####   ##    #   ##  ##   ##  #### "
 "####    #   ##   ##    #    # #### "
 "  ##   ##  ###  # # #### #####   # "
 " ###  #    ##   ###    #    # #### "
 " ###  #   #### #### ## ## # #  ### "
 "####   ##   ##   ##   #   ##   ##  "
 " ###  # #  ###  ### ## # ## #  ### "
 " ### ## # ## # ####  ###    #  ### "
 " ###  ##                  ##   ### "
 " ###             #   ###  ### ###  "
 "   ##  ## ###  ###  ###    ##    ##"
 "########## ###       ### ##########"
 "##   ###   ###   ##  ### ###  ##   "
 " ###    #   ##   #    #    #    #  "
 " ### ## ### ######### #####    ### "
 " ##   ###  ###  # #  ### ####### ##"
 "#### ## # ## # #### #### ## ###### "
 " ###  ##   #   ##    #    ##   ### "
 "#### ## # ## #### #### #### # #### "
 "#### ##   ##   #### #### ##   #### "
 " #### #    #    ###  ###  #    #   "
 " ###  #   ##   ## # ## ## # ## ### "
 "## # ## # ## # #### #### ## # ## # "
 "####  ##    #    #    #   ##  #### "
 " ####   ##   ##   ##   ##   #######"
 "## ###### ###  ###  #### ## # ## ##"
 " #    #    #    #    #    #    ####"
 "## #### ################### #### ##"
 "## #### ######################## ##"
 " ### ## # ## #### #### #### #  ### "
 "#### ## #### ###### #### ##   ##   "
 " ### ## # ## #### #### #  ###    # "
 "#### ## # ## # #### #### ## # ## ##"
 " ### ##   ###   ###   ##    # #### "
 "##### ##    #    #    #    #    #  "
 "## #### #### #### #### #### #  ### "
 "## #### #  # #  # #  ###  ###  ##  "
 "#   ##   ## ############### # ## # "
 "## ## ###  ###  ##   ###  ### ## ##"
 "## #### #  ###  ##    #    #    #  "
 "#####  ##   ##   #   ##   #   #####";
static void fb_texto(int x, int y, int esc, uint32_t c, const char *t) {
  for (; *t; t++) {
    unsigned char ch = (unsigned char)*t;
    if (ch >= 'a' && ch <= 'z') ch -= 32;
    if (ch < 32 || ch > 90) ch = 32;
    const char *g = FONTE + (ch - 32) * 35;
    for (int j = 0; j < 7; j++)
      for (int i = 0; i < 5; i++)
        if (g[j * 5 + i] != ' ') fb_ret(x + i * esc, y + j * esc, esc, esc, c);
    x += 6 * esc;
  }
}
static int texto_larg(int esc, const char *t) { return (int)strlen(t) * 6 * esc; }
static void fb_texto_c(int cx, int y, int esc, uint32_t c, const char *t) {
  fb_texto(cx - texto_larg(esc, t) / 2, y, esc, c, t);
}

/* ---------- arquivos ---------- */
static unsigned char *ler_arquivo(const char *path, long *tam) {
  FILE *f = fopen(path, "rb");
  if (!f) return NULL;
  fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
  unsigned char *b = malloc(n > 0 ? n : 1);
  if (!b || fread(b, 1, n, f) != (size_t)n) { free(b); fclose(f); return NULL; }
  fclose(f); if (tam) *tam = n; return b;
}
static int existe(const char *path) { FILE *f = fopen(path, "rb"); if (f) fclose(f); return f != NULL; }
static void caminho(char *dst, size_t cap, const char *rel) {
  snprintf(dst, cap, "%s/%s", g_dir, rel);
}
static uint32_t le32(const unsigned char *p) {
  return p[0] | (p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}
static uint16_t le16(const unsigned char *p) { return p[0] | (p[1] << 8); }

/* ---------- QDA0 + BMP ---------- */
typedef struct { char nome[64]; uint32_t off, tam; } QdaEntrada;
static QdaEntrada g_qda[128]; static int g_qda_n = 0;
static FILE *g_qda_f = NULL;
static int qda_abrir(const char *path) {
  g_qda_f = fopen(path, "rb");
  if (!g_qda_f) return -1;
  unsigned char cab[12];
  if (fread(cab, 1, 12, g_qda_f) != 12 || memcmp(cab + 4, "QDA0", 4)) return -2;
  uint32_t n = le32(cab + 8);
  if (n > 128) n = 128;
  g_qda_n = 0;
  for (uint32_t i = 0; i < n; i++) {
    unsigned char e[268];
    fseek(g_qda_f, 0x100 + (long)i * 268, SEEK_SET);
    if (fread(e, 1, 268, g_qda_f) != 268) break;
    g_qda[g_qda_n].off = le32(e);
    g_qda[g_qda_n].tam = le32(e + 4);
    snprintf(g_qda[g_qda_n].nome, 64, "%s", (char *)e + 12);
    g_qda_n++;
  }
  return g_qda_n;
}
typedef struct { int w, h; uint32_t *px; } Imagem;
static int bmp_decodificar(const unsigned char *b, long n, Imagem *img) {
  img->w = img->h = 0; img->px = NULL;
  if (n < 54 || b[0] != 'B' || b[1] != 'M') return -1;
  uint32_t dados = le32(b + 10);
  int32_t w = (int32_t)le32(b + 18), h = (int32_t)le32(b + 22);
  int bpp = le16(b + 28);
  if (w <= 0 || w > 2048 || h == 0 || h > 2048 || h < -2048) return -1;
  int invertido = h > 0; if (h < 0) h = -h;
  img->w = w; img->h = h;
  img->px = malloc((size_t)w * h * 4);
  if (!img->px) return -1;
  int linha = ((w * bpp + 31) / 32) * 4;
  for (int y = 0; y < h; y++) {
    int sy = invertido ? (h - 1 - y) : y;
    const unsigned char *row = b + dados + (long)sy * linha;
    if (row + linha > b + n) { memset(img->px + (size_t)y * w, 0, w * 4); continue; }
    for (int x = 0; x < w; x++) {
      int r = 0, g = 0, bl = 0;
      if (bpp == 24 || bpp == 32) {
        const unsigned char *p = row + x * (bpp / 8);
        bl = p[0]; g = p[1]; r = p[2];
      } else if (bpp == 8) {
        const unsigned char *pal = b + 54 + row[x] * 4;
        if (pal + 3 <= b + n) { bl = pal[0]; g = pal[1]; r = pal[2]; }
      } else if (bpp == 4) {
        int idx = (x & 1) ? (row[x / 2] & 15) : (row[x / 2] >> 4);
        const unsigned char *pal = b + 54 + idx * 4;
        if (pal + 3 <= b + n) { bl = pal[0]; g = pal[1]; r = pal[2]; }
      }
      img->px[y * w + x] = RGB(r, g, bl);
    }
  }
  return 0;
}
static int qda_imagem(const char *nome, Imagem *img) {
  for (int i = 0; i < g_qda_n; i++) {
    const char *a = g_qda[i].nome, *c = nome;
    int igual = 1;
    while (*a && *c) { if (tolower((unsigned char)*a) != tolower((unsigned char)*c)) { igual = 0; break; } a++; c++; }
    if (!igual || *a || *c) continue;
    unsigned char *b = malloc(g_qda[i].tam ? g_qda[i].tam : 1);
    if (!b) return -1;
    fseek(g_qda_f, g_qda[i].off, SEEK_SET);
    size_t lido = fread(b, 1, g_qda[i].tam, g_qda_f);
    int r = bmp_decodificar(b, (long)lido, img);
    free(b);
    return r;
  }
  /* solto na pasta bmp/ (releases antigas) */
  char path[512]; snprintf(path, sizeof path, "%s/bmp/%s", g_dir, nome);
  long n; unsigned char *b = ler_arquivo(path, &n);
  if (!b) return -1;
  int r = bmp_decodificar(b, n, img); free(b); return r;
}
static void blit(const Imagem *img, int sx, int sy, int w, int h, int dx, int dy, int chave) {
  if (!img || !img->px) return;
  for (int j = 0; j < h; j++) {
    int yy = dy + j, syy = sy + j;
    if (yy < 0 || yy >= FB_H || syy < 0 || syy >= img->h) continue;
    for (int i = 0; i < w; i++) {
      int xx = dx + i, sxx = sx + i;
      if (xx < 0 || xx >= FB_W || sxx < 0 || sxx >= img->w) continue;
      uint32_t c = img->px[syy * img->w + sxx];
      if (chave && (c & 0xFFFFFF00u) == 0) continue; /* preto = transparente */
      fb[yy * FB_W + xx] = c;
    }
  }
}

/* ---------- tabelas do jogo ---------- */
#define MAX_STAGES 128
static int g_stage[MAX_STAGES][16], g_stage_n = 0;
static const int TERRENO_SOLIDO[10] = {0,0x32,0x32,0x3C,0x32,0x46,0x3C,0x3C,0x3C,0x50};
static const int TERRENO_MATA[10] = {0,29,29,29,29,29,29,29,29,1000};

#define MAX_SURF 32
static Imagem g_surf[MAX_SURF]; static char g_surf_nome[MAX_SURF][64];
#define MAX_FRAMES 8192
typedef struct { int surf, x, y, w, h; } Frame;
static Frame g_frames[MAX_FRAMES]; static int g_frames_n = 0;

typedef struct { int w, h, tw, th, cols, rows; uint16_t *tiles; } Mapa;
static Mapa g_mapas[3];
static int g_tileset[3];

#define MAX_EVENTOS 2048
typedef struct {
  int op, precisa, bloqueia, tx, ty, ativo, morto;
  char paramA[64], paramB[160];
} Evento;
static Evento g_eventos[MAX_EVENTOS]; static int g_eventos_n = 0;

/* idioma: pares chave->texto (pt por cima de en) */
#define MAX_LANG 4096
static char *g_lang_chave[MAX_LANG], *g_lang_valor[MAX_LANG];
static int g_lang_n = 0;
static const char *lang_get(const char *chave) {
  for (int i = g_lang_n - 1; i >= 0; i--)
    if (!strcmp(g_lang_chave[i], chave)) return g_lang_valor[i];
  return NULL;
}
static void lang_set(const char *chave, const char *valor) {
  for (int i = 0; i < g_lang_n; i++)
    if (!strcmp(g_lang_chave[i], chave)) {
      free(g_lang_valor[i]); g_lang_valor[i] = strdup(valor); return;
    }
  if (g_lang_n < MAX_LANG) {
    g_lang_chave[g_lang_n] = strdup(chave);
    g_lang_valor[g_lang_n] = strdup(valor);
    g_lang_n++;
  }
}
static void lang_carregar_po(const char *path) {
  long n; unsigned char *b = ler_arquivo(path, &n);
  if (!b) return;
  char *txt = (char *)b, *linha, *save = NULL;
  char chave[128] = "";
  for (linha = strtok_r(txt, "\n", &save); linha; linha = strtok_r(NULL, "\n", &save)) {
    char *p;
    if ((p = strstr(linha, "msgid \"")) != NULL) {
      p += 7; char *fim = strrchr(p, '"');
      if (fim) { size_t l = fim - p; if (l > 120) l = 120; memcpy(chave, p, l); chave[l] = 0; }
    } else if ((p = strstr(linha, "msgstr \"")) != NULL && chave[0]) {
      p += 8; char *fim = strrchr(p, '"');
      if (fim && fim > p) {
        char valor[512]; size_t l = fim - p; if (l > 500) l = 500;
        memcpy(valor, p, l); valor[l] = 0;
        /* desescapa \n \k \e \w mantendo os codigos do jogo */
        lang_set(chave, valor);
      }
      chave[0] = 0;
    }
  }
  free(b);
}

/* save original: registro cru preservado */
#define SAVE_TAM 4580
static unsigned char g_save[SAVE_TAM];
static int save_campo(int off) { return (int)le32(g_save + off); }
static void save_set_campo(int off, int v) {
  g_save[off] = v; g_save[off+1] = v >> 8; g_save[off+2] = v >> 16; g_save[off+3] = v >> 24;
}
#define FLAG(i) (g_save[10 + ((i) >= 0 && (i) < 4493 ? (i) : 0)])
static void save_novo(void) {
  memset(g_save, 0, sizeof g_save);
  save_set_campo(0x11A0, 0);            /* estagio */
  save_set_campo(0x11A4, 96);           /* spawn x */
  save_set_campo(0x11A8, 115);          /* spawn y */
  save_set_campo(0x11AC, 0);
  save_set_campo(0x11B0, 448);
  save_set_campo(0x11B4, 3);            /* vidas */
  save_set_campo(0x11B8, 3);            /* vidas max */
  save_set_campo(0x11C8, 300);
  save_set_campo(0x11D0, 0x68);         /* forca do pulo */
}
static int save_carregar(void) {
  char path[512]; caminho(path, sizeof path, "data/save.dat");
  long n; unsigned char *b = ler_arquivo(path, &n);
  if (!b || n < SAVE_TAM) { free(b); return -1; }
  memcpy(g_save, b, SAVE_TAM); free(b); return 0;
}
static void save_gravar(void) {
  char path[512]; caminho(path, sizeof path, "data/save.dat");
  FILE *f = fopen(path, "wb");
  if (f) { fwrite(g_save, 1, SAVE_TAM, f); fclose(f); }
}

/* CSV simples: campos separados por virgula/tab, aspas opcionais */
static int csv_campos(char *linha, char campos[][160], int max) {
  int n = 0; char *p = linha;
  while (*p && n < max) {
    while (*p == ' ' || *p == '\t' || *p == '\r') p++;
    char *ini = p;
    if (*p == '"') { ini = ++p; while (*p && *p != '"') p++; }
    else while (*p && *p != ',' && *p != '\t' && *p != '\r' && *p != '\n') p++;
    size_t l = p - ini; if (l > 158) l = 158;
    memcpy(campos[n], ini, l); campos[n][l] = 0; n++;
    if (*p == '"') p++;
    while (*p && *p != ',') p++;
    if (*p == ',') p++;
  }
  return n;
}
static int carregar_stage_dat(void) {
  char path[512]; caminho(path, sizeof path, "data/stage.dat");
  long n; unsigned char *b = ler_arquivo(path, &n);
  if (!b) return -1;
  g_stage_n = 0;
  char *save = NULL;
  for (char *linha = strtok_r((char *)b, "\n", &save); linha && g_stage_n < MAX_STAGES;
       linha = strtok_r(NULL, "\n", &save)) {
    char campos[16][160];
    if (csv_campos(linha, campos, 16) < 16) continue;
    for (int i = 0; i < 16; i++) g_stage[g_stage_n][i] = atoi(campos[i]);
    g_stage_n++;
  }
  free(b);
  return g_stage_n;
}
static void liberar_surfaces(void) {
  for (int i = 0; i < MAX_SURF; i++) { free(g_surf[i].px); g_surf[i].px = NULL; g_surf[i].w = g_surf[i].h = 0; }
}
static int carregar_surf(int conjunto) {
  liberar_surfaces();
  char rel[64], path[512];
  snprintf(rel, sizeof rel, "data/surf%03d.dat", conjunto);
  caminho(path, sizeof path, rel);
  long n; unsigned char *b = ler_arquivo(path, &n);
  if (!b) return -1;
  int slot = 0, ok = 0; char *save = NULL;
  for (char *linha = strtok_r((char *)b, "\n", &save); linha && slot < MAX_SURF;
       linha = strtok_r(NULL, "\n", &save)) {
    char campos[4][160];
    if (csv_campos(linha, campos, 4) < 3) continue;
    snprintf(g_surf_nome[slot], 64, "%s", campos[0]);
    if (qda_imagem(campos[0], &g_surf[slot]) == 0) ok++;
    slot++;
  }
  free(b);
  return ok;
}
static int carregar_spr(int conjunto) {
  g_frames_n = 0;
  char rel[64], path[512];
  snprintf(rel, sizeof rel, "data/spr%03d.dat", conjunto);
  caminho(path, sizeof path, rel);
  long n; unsigned char *b = ler_arquivo(path, &n);
  if (!b) return -1;
  char *save = NULL;
  for (char *linha = strtok_r((char *)b, "\n", &save); linha;
       linha = strtok_r(NULL, "\n", &save)) {
    char campos[8][160];
    if (csv_campos(linha, campos, 8) < 7) continue;
    int surf = atoi(campos[0]), fw = atoi(campos[1]), fh = atoi(campos[2]);
    int cols = atoi(campos[3]), rows = atoi(campos[4]);
    int ox = atoi(campos[5]), oy = atoi(campos[6]);
    for (int i = 0; i < cols * rows && g_frames_n < MAX_FRAMES; i++) {
      Frame *f = &g_frames[g_frames_n++];
      f->surf = surf; f->w = fw; f->h = fh;
      f->x = ox + (cols ? (i % cols) * fw : 0);
      f->y = oy + (cols ? (i / cols) * fh : 0);
    }
  }
  free(b);
  return g_frames_n;
}
static int carregar_mapa(Mapa *m, int indice) {
  free(m->tiles); m->tiles = NULL; m->w = m->h = 0;
  if (indice < 0) return -1;
  char rel[64], path[512];
  snprintf(rel, sizeof rel, "map/%03d.map", indice);
  caminho(path, sizeof path, rel);
  long n; unsigned char *b = ler_arquivo(path, &n);
  if (!b || n < 24) { free(b); return -1; }
  m->w = le32(b); m->h = le32(b + 4); m->tw = le32(b + 8); m->th = le32(b + 12);
  m->cols = le32(b + 16); m->rows = le32(b + 20);
  if (m->w <= 0 || m->h <= 0 || m->w > 1024 || m->h > 1024 ||
      n < 24 + (long)m->w * m->h * 2) { free(b); m->w = m->h = 0; return -1; }
  m->tiles = malloc((size_t)m->w * m->h * 2);
  memcpy(m->tiles, b + 24, (size_t)m->w * m->h * 2);
  free(b);
  return 0;
}
static int carregar_eventos(int estagio) {
  g_eventos_n = 0;
  char rel[64], path[512];
  snprintf(rel, sizeof rel, "data/ev%03d.dat", estagio);
  caminho(path, sizeof path, rel);
  long n; unsigned char *b = ler_arquivo(path, &n);
  if (!b) return -1;
  char *save = NULL;
  for (char *linha = strtok_r((char *)b, "\n", &save); linha && g_eventos_n < MAX_EVENTOS;
       linha = strtok_r(NULL, "\n", &save)) {
    char campos[8][160];
    if (csv_campos(linha, campos, 8) < 5) continue;
    Evento *e = &g_eventos[g_eventos_n];
    memset(e, 0, sizeof *e);
    e->op = atoi(campos[0]); e->precisa = atoi(campos[1]);
    e->bloqueia = atoi(campos[2]); e->tx = atoi(campos[3]); e->ty = atoi(campos[4]);
    if (campos[5][0]) snprintf(e->paramA, 64, "%s", campos[5]);
    if (campos[6][0]) snprintf(e->paramB, 160, "%s", campos[6]);
    g_eventos_n++;
  }
  free(b);
  return g_eventos_n;
}

/* ---------- estado do jogo ---------- */
enum { TELA_ERRO, TELA_TITULO, TELA_JOGO, TELA_PAUSA, TELA_FIM };
static int g_tela = TELA_ERRO, g_menu = 0, g_estagio = 0, g_terreno = 1;
static float g_px = 96, g_py = 115, g_vx = 0, g_vy = 0;
static int g_face = 1, g_chao = 0, g_invuln = 0, g_tiro_cd = 0, g_carga = 0;
static int g_camx = 0, g_camy = 448;
static Entrada g_prev;
static int g_tap_dir = 0, g_tap_t = 0, g_dash = 0;
static char g_msg[256] = ""; static int g_msg_t = 0;
static char g_dialogo[1024] = ""; static int g_dialogo_ativo = 0, g_dialogo_simnao = 0;
static int g_espera = 0;

#define MAX_ENT 289
typedef struct {
  int vivo, tipo, variante, evento, hp, dir, t, sprite;
  float x, y, vx, vy, base_x, base_y;
} Entidade;
static Entidade g_ent[MAX_ENT];
typedef struct { int vivo, dono, dano; float x, y, vx, vy; } Tiro;
static Tiro g_tiros[64];

static int tile_em(int camada, int tx, int ty) {
  Mapa *m = &g_mapas[camada];
  if (!m->tiles || tx < 0 || ty < 0 || tx >= m->w || ty >= m->h) return 0xFFFF;
  return m->tiles[ty * m->w + tx];
}
static int camada_colisao(void) { return g_mapas[1].tiles ? 1 : 0; }
static int solido_px(float x, float y) {
  Mapa *m = &g_mapas[camada_colisao()];
  if (!m->tiles || m->tw <= 0) return 0;
  int t = tile_em(camada_colisao(), (int)(x / m->tw), (int)(y / m->th));
  int lim = (g_terreno >= 1 && g_terreno <= 9) ? TERRENO_SOLIDO[g_terreno] : 0x32;
  return t != 0xFFFF && t >= lim;
}
static int caixa_solida(float x, float y, float w, float h) {
  return solido_px(x, y) || solido_px(x + w - 1, y) ||
         solido_px(x, y + h - 1) || solido_px(x + w - 1, y + h - 1) ||
         solido_px(x + w / 2, y + h - 1);
}
static void dizer(const char *t) { snprintf(g_msg, sizeof g_msg, "%s", t); g_msg_t = 300; }

static int carregar_estagio(int estagio, int spawn_x, int spawn_y) {
  if (estagio < 0 || estagio >= g_stage_n) return -1;
  g_estagio = estagio;
  int *rec = g_stage[estagio];
  carregar_surf(rec[0]);
  carregar_spr(rec[1]);
  for (int i = 0; i < 3; i++) {
    carregar_mapa(&g_mapas[i], rec[2 + i]);
    g_tileset[i] = rec[5 + i];
  }
  g_terreno = rec[15];
  carregar_eventos(estagio);
  memset(g_ent, 0, sizeof g_ent);
  memset(g_tiros, 0, sizeof g_tiros);
  g_px = spawn_x; g_py = spawn_y; g_vx = g_vy = 0;
  g_camx = (int)g_px - 160; g_camy = (int)g_py - 120;
  /* entidades dos eventos visiveis sao criadas no frame (spawn window) */
  return 0;
}
static void spawn_entidade(Evento *e, int idx) {
  /* ParamA: TTTT-K-args */
  int tipo = atoi(e->paramA);
  char kind = 0; int args[4] = {0,0,0,0}, na = 0;
  const char *p = strchr(e->paramA, '-');
  if (p) {
    kind = p[1];
    const char *q = p + 2;
    while (*q && na < 4) {
      if (*q == '-') { args[na++] = atoi(q + 1); q++; while (*q && *q != '-') q++; }
      else q++;
    }
  }
  for (int i = 1; i < MAX_ENT; i++) if (!g_ent[i].vivo) {
    Entidade *en = &g_ent[i];
    memset(en, 0, sizeof *en);
    en->vivo = 1; en->tipo = tipo; en->evento = idx;
    en->variante = (kind == 'A' || kind == 'J') ? args[0] : 0;
    en->x = en->base_x = e->tx * 32 + 16;
    en->y = en->base_y = e->ty * 32 + 16;
    en->dir = 1; en->hp = 3; en->t = i * 13;
    en->sprite = tipo; /* frame aproximado: handlers originais animam por tipo */
    e->ativo = 1;
    return;
  }
}
static void executar_programa(Evento *e, int idx);
static void iniciar_evento(int idx) {
  if (idx < 0 || idx >= g_eventos_n) return;
  Evento *e = &g_eventos[idx];
  if (e->op == 5) { /* flag de progresso dos 4 primeiros digitos */
    int f = atoi(e->paramB);
    if (f > 0 && f < 4493) FLAG(f) = 1;
    return;
  }
  executar_programa(e, idx);
}
static void executar_programa(Evento *e, int idx) {
  /* ParamB: passos '/' alternativas '.' guard-subop-args */
  char prog[160]; snprintf(prog, sizeof prog, "%s", e->paramB);
  if (!prog[0] || !strcmp(prog, "*")) return;
  int so_digitos = 1;
  for (char *p = prog; *p; p++) if (!isdigit((unsigned char)*p)) so_digitos = 0;
  if (so_digitos) return; /* id puro, nao e programa */
  char *save1 = NULL;
  for (char *passo = strtok_r(prog, "/", &save1); passo;
       passo = strtok_r(NULL, "/", &save1)) {
    char alt_txt[160]; snprintf(alt_txt, sizeof alt_txt, "%s", passo);
    char *save2 = NULL; int executou = 0;
    for (char *alt = strtok_r(alt_txt, ".", &save2); alt && !executou;
         alt = strtok_r(NULL, ".", &save2)) {
      int campos[12], nc = 0;
      char copia[160]; snprintf(copia, sizeof copia, "%s", alt);
      char *p = copia;
      while (*p && nc < 12) {
        campos[nc++] = atoi(p);
        while (*p && *p != '-') p++;
        if (*p == '-') {
          if (isdigit((unsigned char)p[1]) && nc > 0 && p > copia && p[-1] == '-') {}
          p++;
          if (*p == '-') { /* sinal */ }
        }
      }
      if (nc < 2) continue;
      int guard = campos[0], subop = campos[1];
      if (guard > 0 && guard < 4493 && !FLAG(guard)) continue;
      executou = 1;
      int *a = campos + 2;
      switch (subop) {
        case 0: /* carregar estagio: a = estagio, tileX, tileY, scrollX, scrollY */
          if (nc >= 5) {
            save_set_campo(0x11A0, a[0]);
            carregar_estagio(a[0], a[1] * 32 + 16, a[2] * 32 + 19);
            if (nc >= 7) { g_camx = a[3]; g_camy = a[4]; }
          }
          break;
        case 3: { /* dialogo tkNNN:i */
          char chave[32];
          snprintf(chave, sizeof chave, "tk%03d:%d", g_estagio, nc >= 3 ? a[0] : 0);
          const char *txt = lang_get(chave);
          if (!txt) {
            char rel[64], path[512];
            snprintf(rel, sizeof rel, "data/tk%03d.dat", g_estagio);
            caminho(path, sizeof path, rel);
            long n; unsigned char *b = ler_arquivo(path, &n);
            if (b) {
              int alvo = nc >= 3 ? a[0] : 0, linha_i = 0; char *sv = NULL;
              for (char *l = strtok_r((char *)b, "\n", &sv); l;
                   l = strtok_r(NULL, "\n", &sv), linha_i++)
                if (linha_i == alvo) { snprintf(g_dialogo, sizeof g_dialogo, "%s", l); break; }
              free(b);
            } else snprintf(g_dialogo, sizeof g_dialogo, "(sem texto: %s)", chave);
          } else snprintf(g_dialogo, sizeof g_dialogo, "%s", txt);
          g_dialogo_ativo = 1;
          g_dialogo_simnao = strstr(g_dialogo, "\\w") != NULL;
          break;
        }
        case 4: if (nc >= 3 && a[0] > 0 && a[0] < 4493) FLAG(a[0]) = 1; break;
        case 5: if (nc >= 3 && a[0] > 0 && a[0] < 4493) FLAG(a[0]) = 0; break;
        case 7: e->morto = 1; e->op = -1; break;
        case 8: for (int i = 1; i < MAX_ENT; i++)
                  if (g_ent[i].vivo && g_ent[i].evento == idx) g_ent[i].vivo = 0;
                e->ativo = 0; break;
        case 9: if (nc >= 3) pedir_som(a[0]); break;
        case 12: if (nc >= 3) g_musica_pedido = a[0]; break;
        case 13: /* salvar na estatua */
          save_set_campo(0x11A0, g_estagio);
          save_set_campo(0x11A4, (int)g_px);
          save_set_campo(0x11A8, (int)g_py);
          save_gravar();
          dizer("Jogo salvo!");
          break;
        case 17: if (nc >= 3) g_espera = a[0]; break;
        case 80: dizer("Uma alma foi recuperada!"); break;
        default: break; /* 10,15,16,99: sem efeito visual aqui */
      }
    }
  }
}

static int poder(int i) { return g_save[i]; } /* Head[4..7] habilidades */
static void dano_jogador(void) {
  if (g_invuln > 0) return;
  int vidas = save_campo(0x11B4) - 1;
  save_set_campo(0x11B4, vidas);
  g_invuln = 100; g_vy = -4;
  pedir_som(22);
  if (vidas < 0) { g_tela = TELA_FIM; }
  else dizer("Ai! Akuji se machucou.");
}
static void atirar(float x, float y, float vx, float vy, int dono, int dano) {
  for (int i = 0; i < 64; i++) if (!g_tiros[i].vivo) {
    g_tiros[i].vivo = 1; g_tiros[i].dono = dono; g_tiros[i].dano = dano;
    g_tiros[i].x = x; g_tiros[i].y = y; g_tiros[i].vx = vx; g_tiros[i].vy = vy;
    return;
  }
}
static void atualizar_jogo(Entrada in) {
  if (g_espera > 0) { g_espera--; return; }
  if (g_dialogo_ativo) {
    if ((in.confirma && !g_prev.confirma) || (in.pulo && !g_prev.pulo) ||
        (in.fogo && !g_prev.fogo)) g_dialogo_ativo = 0;
    return;
  }
  if (in.pausa && !g_prev.pausa) { g_tela = TELA_PAUSA; return; }
  /* spawn window: eventos perto da camera */
  for (int i = 0; i < g_eventos_n; i++) {
    Evento *e = &g_eventos[i];
    if (e->morto || e->op < 0) continue;
    if (e->bloqueia > 0 && e->bloqueia < 4493 && FLAG(e->bloqueia) == 1) {
      e->morto = 1; continue;
    }
    if (e->precisa > 0 && e->precisa < 4493 && !FLAG(e->precisa)) continue;
    int ex = e->tx * 32, ey = e->ty * 32;
    int perto = ex > g_camx - 96 && ex < g_camx + FB_W + 96 &&
                ey > g_camy - 96 && ey < g_camy + FB_H + 96;
    if ((perto || e->op == 4) && !e->ativo && e->paramA[0] && isdigit((unsigned char)e->paramA[0]))
      spawn_entidade(e, i);
    if (e->op == 4) iniciar_evento(i);
    /* toque */
    if ((e->op == 0 || e->op == 1 || e->op == 9) &&
        fabsf(ex + 16 - g_px) < 30 && fabsf(ey + 16 - (g_py - 18)) < 42) {
      if (e->op == 0 || e->op == 9 ||
          ((in.cima && !g_prev.cima) || (in.confirma && !g_prev.confirma))) {
        iniciar_evento(i);
        if (e->op == 9) e->morto = 1;
      }
    }
  }
  /* jogador */
  int arma = save_campo(0x11CC);
  float vel = 2.2f;
  int dir_in = (in.dir ? 1 : 0) - (in.esq ? 1 : 0);
  if (dir_in != 0 && dir_in != (g_prev.dir ? 1 : g_prev.esq ? -1 : 0)) {
    if (poder(4) && g_tap_dir == dir_in && g_tap_t > 0) g_dash = 40;
    g_tap_dir = dir_in; g_tap_t = 30;
  }
  if (g_tap_t > 0) g_tap_t--;
  if (g_dash > 0) { g_dash--; vel = 4.4f; }
  g_vx = dir_in * vel;
  if (dir_in) g_face = dir_in;
  if (in.pulo && !g_prev.pulo) {
    if (g_chao) { g_vy = -7.4f; g_chao = 0; pedir_som(5); }
    else if (poder(5) && (caixa_solida(g_px - 12, g_py - 34, 4, 30) ||
                          caixa_solida(g_px + 8, g_py - 34, 4, 30))) {
      g_vy = -7.0f; g_vx = -g_face * 3.0f; /* wallkick Jump++ */
    } else if (poder(6) && (in.especial && !g_prev.especial)) {
      g_vx = g_face * 6.0f; g_vy = 0; g_invuln = 30; /* airdash Cloud */
    }
  }
  if (poder(6) && in.especial && !g_prev.especial && !g_chao) {
    g_vx = g_face * 6.0f; g_vy = 0; g_invuln = 30;
  }
  g_vy += 0.35f;
  if (poder(7) && in.pulo && g_vy > 1.2f) g_vy = 1.2f; /* glide Bat */
  if (g_vy > 9) g_vy = 9;
  /* fogo / carga */
  if (arma > 0 && in.fogo) {
    g_carga++;
    if (g_tiro_cd <= 0 && arma < 3) {
      atirar(g_px + g_face * 14, g_py - 22, g_face * 5.5f, 0, 0, arma);
      g_tiro_cd = 14; pedir_som(10);
    }
  } else {
    if (arma == 3 && g_carga > 10)
      atirar(g_px + g_face * 14, g_py - 22, g_face * 6.0f, 0, 0,
             g_carga >= 60 ? 5 : 2);
    g_carga = 0;
  }
  if (g_tiro_cd > 0) g_tiro_cd--;
  if (g_invuln > 0) g_invuln--;
  if (g_msg_t > 0) g_msg_t--;
  /* movimento com colisao (caixa 20x36, origem nos pes) */
  g_px += g_vx;
  if (caixa_solida(g_px - 10, g_py - 36, 20, 36)) {
    while (caixa_solida(g_px - 10, g_py - 36, 20, 36)) g_px -= g_vx > 0 ? 1 : -1;
  }
  g_py += g_vy; g_chao = 0;
  if (caixa_solida(g_px - 10, g_py - 36, 20, 36)) {
    if (g_vy > 0) { while (caixa_solida(g_px - 10, g_py - 36, 20, 36)) g_py -= 1; g_chao = 1; }
    else if (g_vy < 0) { while (caixa_solida(g_px - 10, g_py - 36, 20, 36)) g_py += 1; }
    g_vy = 0;
  }
  if (caixa_solida(g_px - 10, g_py - 35, 20, 36) == 0 &&
      caixa_solida(g_px - 10, g_py - 34, 20, 36)) g_chao = 1;
  /* tile que mata */
  {
    Mapa *m = &g_mapas[camada_colisao()];
    if (m->tiles && m->tw > 0) {
      int t = tile_em(camada_colisao(), (int)(g_px / m->tw), (int)((g_py - 4) / m->th));
      int mata = (g_terreno >= 1 && g_terreno <= 9) ? TERRENO_MATA[g_terreno] : 29;
      if (t == mata) dano_jogador();
    }
  }
  /* entidades: comportamento generico por faixa de tipo */
  for (int i = 1; i < MAX_ENT; i++) {
    Entidade *en = &g_ent[i];
    if (!en->vivo) continue;
    en->t++;
    if (en->tipo >= 22 && en->tipo <= 80) {
      /* monstros/chefes: patrulha ou persegue devagar */
      float dx = g_px - en->x;
      if (fabsf(dx) < 150 && fabsf(g_py - en->y) < 80)
        en->x += (dx > 0 ? 0.7f : -0.7f);
      else {
        en->x += en->dir * 0.55f;
        if (fabsf(en->x - en->base_x) > 64) en->dir *= -1;
      }
      if (fabsf(en->x - g_px) < 24 && fabsf(en->y - (g_py - 18)) < 34)
        dano_jogador();
    }
    if (en->tipo == 36) { /* item caindo / pickup */
      en->vy += 0.3f; en->y += en->vy;
      if (caixa_solida(en->x - 8, en->y - 8, 16, 16)) { en->y -= en->vy; en->vy = 0; }
      if (fabsf(en->x - g_px) < 24 && fabsf(en->y - (g_py - 18)) < 36) {
        en->vivo = 0;
        int c = save_campo(0x11C4) + 1;
        save_set_campo(0x11C4, c);
        dizer("Pedra de mana!");
        pedir_som(16);
      }
    }
  }
  /* tiros */
  for (int i = 0; i < 64; i++) {
    Tiro *t = &g_tiros[i];
    if (!t->vivo) continue;
    t->x += t->vx; t->y += t->vy;
    if (caixa_solida(t->x - 3, t->y - 3, 6, 6)) { t->vivo = 0; continue; }
    if (!t->dono) {
      for (int j = 1; j < MAX_ENT; j++) {
        Entidade *en = &g_ent[j];
        if (en->vivo && en->tipo >= 22 && fabsf(en->x - t->x) < 22 &&
            fabsf(en->y - t->y) < 28) {
          en->hp -= t->dano; t->vivo = 0;
          if (en->hp <= 0) {
            en->vivo = 0;
            if (en->evento >= 0) {
              Evento *e = &g_eventos[en->evento];
              e->ativo = 0;
              if (e->op == 5 || e->op == 7) iniciar_evento(en->evento);
            }
            pedir_som(22);
          }
          break;
        }
      }
    }
  }
  /* camera */
  int alvo_x = (int)g_px - 160, alvo_y = (int)g_py - 140;
  g_camx += (alvo_x - g_camx) / 6;
  g_camy += (alvo_y - g_camy) / 6;
  Mapa *m = &g_mapas[camada_colisao()];
  if (m->tiles) {
    int maxx = m->w * m->tw - FB_W, maxy = m->h * m->th - FB_H;
    if (g_camx < 0) g_camx = 0; if (maxx > 0 && g_camx > maxx) g_camx = maxx;
    if (g_camy < 0) g_camy = 0; if (maxy > 0 && g_camy > maxy) g_camy = maxy;
  }
  /* relogio */
  int ticks = save_campo(0x11C0) + 1;
  if (ticks >= 60) { ticks = 0; save_set_campo(0x11BC, save_campo(0x11BC) + 1); }
  save_set_campo(0x11C0, ticks);
}

/* ---------- desenho ---------- */
static void desenhar_camada(int camada) {
  Mapa *m = &g_mapas[camada];
  int slot = g_tileset[camada];
  if (!m->tiles || slot < 0 || slot >= MAX_SURF || !g_surf[slot].px) return;
  int tx0 = g_camx / m->tw, ty0 = g_camy / m->th;
  for (int ty = ty0; ty < ty0 + FB_H / m->th + 2; ty++)
    for (int tx = tx0; tx < tx0 + FB_W / m->tw + 2; tx++) {
      int t = tile_em(camada, tx, ty);
      if (t == 0xFFFF || m->cols <= 0 || t >= m->cols * m->rows) continue;
      int sx = (t % m->cols) * m->tw, sy = (t / m->cols) * m->th;
      blit(&g_surf[slot], sx, sy, m->tw, m->th,
           tx * m->tw - g_camx, ty * m->th - g_camy, camada > 0);
    }
}
static void desenhar_frame_sprite(int frame, int x, int y) {
  if (frame < 0 || frame >= g_frames_n) return;
  Frame *f = &g_frames[frame];
  if (f->surf < 0 || f->surf >= MAX_SURF) return;
  blit(&g_surf[f->surf], f->x, f->y, f->w, f->h, x - f->w / 2, y - f->h, 1);
}
static void desenhar_jogo(void) {
  fb_ret(0, 0, FB_W, FB_H, RGB(16, 12, 32));
  desenhar_camada(0);
  desenhar_camada(1);
  for (int i = 1; i < MAX_ENT; i++) if (g_ent[i].vivo)
    desenhar_frame_sprite(g_ent[i].sprite, (int)g_ent[i].x - g_camx,
                          (int)g_ent[i].y + 16 - g_camy);
  /* Akuji: frames originais do conjunto carregado (SPR_GROUND/AIR) */
  int frame;
  if (!g_chao) frame = g_face > 0 ? 15 : 5;
  else if (g_vx != 0) frame = (g_face > 0 ? 10 : 0) + (g_frame / 8) % 3;
  else frame = g_face > 0 ? 10 : 0;
  if (!(g_invuln > 0 && (g_frame / 4) % 2))
    desenhar_frame_sprite(frame, (int)g_px - g_camx, (int)g_py - g_camy);
  for (int i = 0; i < 64; i++) if (g_tiros[i].vivo)
    fb_ret((int)g_tiros[i].x - g_camx - 4, (int)g_tiros[i].y - g_camy - 4, 8, 8,
           RGB(255, 150, 50));
  desenhar_camada(2);
  /* HUD */
  int vidas = save_campo(0x11B4), vmax = save_campo(0x11B8);
  for (int i = 0; i < vmax && i < 12; i++)
    fb_ret(8 + i * 14, 8, 10, 10, i < vidas ? RGB(240, 60, 90) : RGB(80, 50, 70));
  char hud[64];
  snprintf(hud, sizeof hud, "MANA %d  TEMPO %d:%02d", save_campo(0x11C4),
           save_campo(0x11BC) / 60, save_campo(0x11BC) % 60);
  fb_texto(8, 24, 1, RGB(255, 255, 255), hud);
  if (g_msg_t > 0) {
    fb_ret(10, 196, 300, 34, RGB(20, 14, 40));
    fb_texto_c(160, 208, 1, RGB(255, 240, 190), g_msg);
  }
  if (g_dialogo_ativo) {
    fb_ret(8, 168, 304, 64, RGB(24, 18, 48));
    fb_ret(8, 168, 304, 3, RGB(255, 210, 80));
    /* quebra simples em linhas de 48 caracteres */
    char copia[1024]; snprintf(copia, sizeof copia, "%s", g_dialogo);
    int linha = 0; char *p = copia;
    while (*p && linha < 4) {
      char trecho[52]; int n = 0;
      while (p[n] && n < 48 && !(p[n] == '\\' && p[n+1] == 'n')) n++;
      memcpy(trecho, p, n); trecho[n] = 0;
      fb_texto(16, 178 + linha * 13, 1, RGB(255, 255, 255), trecho);
      p += n;
      if (p[0] == '\\' && p[1] == 'n') p += 2;
      linha++;
    }
    if (g_dialogo_simnao) fb_texto(16, 218, 1, RGB(255, 240, 190), "SIM    NAO");
  }
}
static void desenhar_erro(void) {
  fb_ret(0, 0, FB_W, FB_H, RGB(30, 16, 44));
  fb_texto_c(160, 18, 2, RGB(255, 170, 205), "AKUJI THE DEMON");
  fb_texto_c(160, 44, 1, RGB(255, 230, 160), "FALTAM OS ARQUIVOS ORIGINAIS NO SD");
  int y = 70;
  char copia[1024]; snprintf(copia, sizeof copia, "%s", g_erro);
  char *save = NULL;
  for (char *l = strtok_r(copia, "\n", &save); l && y < 210;
       l = strtok_r(NULL, "\n", &save), y += 13)
    fb_texto(14, y, 1, RGB(255, 255, 255), l);
  fb_texto_c(160, 220, 1, RGB(200, 185, 230), "By DarknessMetal7");
}
static void desenhar_titulo(void) {
  fb_ret(0, 0, FB_W, FB_H, RGB(26, 18, 52));
  desenhar_camada(0); desenhar_camada(1);
  fb_ret(0, 0, FB_W, 92, RGB(20, 14, 40));
  fb_texto_c(160, 16, 3, RGB(255, 170, 205), "AKUJI");
  fb_texto_c(160, 48, 2, RGB(255, 230, 160), "THE DEMON");
  fb_texto_c(160, 76, 1, RGB(220, 210, 255), "JOGO ORIGINAL NO 3DS - PT-BR");
  const char *opcoes[3] = {"NOVO JOGO", "CONTINUAR", "COMO JOGAR"};
  for (int i = 0; i < 3; i++) {
    if (i == g_menu) fb_ret(96, 128 + i * 26, 128, 20, RGB(90, 40, 110));
    fb_texto_c(160, 134 + i * 26, 1, RGB(255, 255, 255), opcoes[i]);
  }
  fb_texto_c(160, 220, 1, RGB(200, 185, 230), "By DarknessMetal7");
}
static int g_ajuda = 0;
static void desenhar_ajuda(void) {
  fb_ret(0, 0, FB_W, FB_H, RGB(26, 18, 52));
  fb_texto_c(160, 14, 2, RGB(255, 210, 240), "COMO JOGAR");
  const char *linhas[] = {
    "D-PAD/CIRCLE: ANDAR    A: PULAR",
    "B/X: FOGO (APOS PEGAR O PODER)",
    "TOQUE 2X NA DIRECAO: CORRER (DASH)",
    "PULO NA PAREDE: WALLKICK (JUMP++)",
    "SEGURE A CAINDO: PLANAR (BAT)",
    "R NO AR: AVANCO AEREO (CLOUD)",
    "CIMA NA PLACA/PORTA: INTERAGIR",
    "ESTATUAS SALVAM O JOGO",
    "RECUPERE OS PODERES E AS ALMAS",
    "E DERROTE O HEROI QUE VIROU REI!",
  };
  for (int i = 0; i < 10; i++) fb_texto_c(160, 52 + i * 17, 1, RGB(255,255,255), linhas[i]);
  fb_texto_c(160, 222, 1, RGB(255, 240, 190), "B: VOLTAR");
}
void motor_frame(Entrada in) {
  g_frame++;
  if (g_tela == TELA_ERRO) {
    desenhar_erro();
    snprintf(g_status, sizeof g_status,
             "AKUJI THE DEMON 3DS\nFaltam arquivos originais.\nVeja a tela de cima\ne ponha os dados em\nsdmc:/akuji/");
  } else if (g_ajuda) {
    desenhar_ajuda();
    if (in.cancela && !g_prev.cancela) g_ajuda = 0;
  } else if (g_tela == TELA_TITULO) {
    desenhar_titulo();
    if (in.baixo && !g_prev.baixo) g_menu = (g_menu + 1) % 3;
    if (in.cima && !g_prev.cima) g_menu = (g_menu + 2) % 3;
    if ((in.confirma && !g_prev.confirma) || (in.pulo && !g_prev.pulo)) {
      if (g_menu == 2) g_ajuda = 1;
      else {
        if (g_menu == 0) { save_novo(); carregar_estagio(0, 96, 115); }
        else {
          if (save_carregar() != 0) save_novo();
          carregar_estagio(save_campo(0x11A0), save_campo(0x11A4), save_campo(0x11A8));
          g_camx = save_campo(0x11AC); g_camy = save_campo(0x11B0);
        }
        g_tela = TELA_JOGO;
        g_musica_pedido = 0;
      }
    }
    snprintf(g_status, sizeof g_status,
             "AKUJI THE DEMON 3DS\nJogo original (Buster)\nrodando dos seus arquivos\nem sdmc:/akuji/\n\nA: escolher  D-Pad: menu\nBy DarknessMetal7");
  } else if (g_tela == TELA_PAUSA) {
    desenhar_jogo();
    fb_ret(70, 80, 180, 80, RGB(22, 16, 46));
    fb_texto_c(160, 96, 2, RGB(255,255,255), "PAUSA");
    fb_texto_c(160, 128, 1, RGB(255,240,190), "START: CONTINUAR");
    fb_texto_c(160, 144, 1, RGB(255,255,255), "SELECT: SALVAR E SAIR");
    if (in.pausa && !g_prev.pausa) g_tela = TELA_JOGO;
    if (in.cancela && !g_prev.cancela) {
      save_set_campo(0x11A0, g_estagio);
      save_set_campo(0x11A4, (int)g_px); save_set_campo(0x11A8, (int)g_py);
      save_gravar(); g_tela = TELA_TITULO;
    }
  } else if (g_tela == TELA_FIM) {
    fb_ret(0, 0, FB_W, FB_H, RGB(42, 10, 26));
    fb_texto_c(160, 80, 2, RGB(255, 130, 160), "AKUJI CAIU...");
    fb_texto_c(160, 130, 1, RGB(255,255,255), "A: VOLTAR AO TITULO");
    if (in.confirma && !g_prev.confirma) g_tela = TELA_TITULO;
  } else {
    atualizar_jogo(in);
    desenhar_jogo();
    snprintf(g_status, sizeof g_status,
             "AKUJI THE DEMON 3DS\nEstagio %d  Vidas %d/%d\nMana %d  Tempo %d:%02d\n\nA pular  B fogo  R avanco\nCima interagir  START pausa\nBy DarknessMetal7",
             g_estagio, save_campo(0x11B4), save_campo(0x11B8),
             save_campo(0x11C4), save_campo(0x11BC) / 60, save_campo(0x11BC) % 60);
  }
  g_prev = in;
}
int motor_iniciar(const char *dir) {
  snprintf(g_dir, sizeof g_dir, "%s", dir);
  g_erro[0] = 0; g_tem_dados = 0;
  char path[512]; int faltando = 0;
  /* aceita sdmc:/akuji ou sdmc:/akuji/assets */
  caminho(path, sizeof path, "bmp.qda");
  if (!existe(path)) {
    char alt[300]; snprintf(alt, sizeof alt, "%s/assets", dir);
    char path2[512]; snprintf(path2, sizeof path2, "%s/bmp.qda", alt);
    if (existe(path2)) snprintf(g_dir, sizeof g_dir, "%s", alt);
  }
  caminho(path, sizeof path, "bmp.qda");
  if (qda_abrir(path) < 0) {
    strcat(g_erro, "Nao achei bmp.qda\n");
    faltando = 1;
  }
  caminho(path, sizeof path, "data/stage.dat");
  if (!existe(path) || carregar_stage_dat() <= 0) {
    strcat(g_erro, "Nao achei data/stage.dat\n");
    faltando = 1;
  }
  caminho(path, sizeof path, "map/000.map");
  if (!existe(path)) { strcat(g_erro, "Nao achei map/000.map\n"); faltando = 1; }
  caminho(path, sizeof path, "data/ev000.dat");
  if (!existe(path)) { strcat(g_erro, "Nao achei data/ev000.dat\n"); faltando = 1; }
  if (faltando) {
    char resto[512];
    snprintf(resto, sizeof resto,
             "\nPonha os arquivos ORIGINAIS\n"
             "do jogo assim no SD:\n"
             "sdmc:/akuji/bmp.qda\n"
             "sdmc:/akuji/data/ (stage.dat,\n"
             " surf/spr/ev*.dat, save.dat)\n"
             "sdmc:/akuji/map/ (*.map)\n"
             "sdmc:/akuji/midi/ e wav/\n"
             "sdmc:/akuji/lang/ (pt.po)\n"
             "Depois abra o jogo de novo.");
    strcat(g_erro, resto);
    g_tela = TELA_ERRO;
    return -1;
  }
  /* idioma: en de base, pt por cima (traducao nossa) */
  caminho(path, sizeof path, "lang/en.po"); lang_carregar_po(path);
  caminho(path, sizeof path, "lang/pt.po"); lang_carregar_po(path);
  save_novo();
  carregar_estagio(0, 96, 115);
  g_tem_dados = 1;
  g_tela = TELA_TITULO;
  return 0;
}
void motor_debug(char *buf, int cap) {
  snprintf(buf, cap, "tela=%d estagio=%d px=%.0f py=%.0f vidas=%d dialogo=%d eventos=%d frames=%d",
           g_tela, g_estagio, g_px, g_py, save_campo(0x11B4),
           g_dialogo_ativo, g_eventos_n, g_frames_n);
}
