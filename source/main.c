/* Akuji The Demon 3DS - o jogo ORIGINAL rodando no 3DS.
   O motor (motor.c) le os arquivos originais do usuario em
   sdmc:/akuji/ (bmp.qda, data/, map/, midi/, wav/, lang/) e desenha
   num framebuffer 320x240 igual ao original; aqui ele vai pra tela
   de cima (400x240, barras laterais), a de baixo mostra status em
   pt-BR. Musica: MIDI original sintetizado; sons: WAV originais.
   Nenhum asset do original vai no .cia. Old/New 3DS, 2DS, 64MB. */
#include <3ds.h>
#include <citro2d.h>
#include <citro3d.h>
#include <dirent.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "motor.h"

static C3D_RenderTarget *topT, *botT;
static C2D_TextBuf buf;
static C3D_Tex fbTex;
static Tex3DS_SubTexture fbSub;
static C2D_Image fbImg;

static void texto(float x, float y, float s, u32 c, const char *t) {
  C2D_Text tx; C2D_TextBufClear(buf); C2D_TextParse(&tx, buf, t);
  C2D_TextOptimize(&tx);
  C2D_DrawText(&tx, C2D_WithColor, x, y, 0.9f, s, s, c);
}
/* sobe o framebuffer 320x240 p/ textura 512x256 (tiles 8x8 Morton) */
static void subir_fb(void) {
  uint32_t *fb = motor_fb();
  uint32_t *dst = (uint32_t *)fbTex.data;
  for (int y = 0; y < FB_H; y++)
    for (int x = 0; x < FB_W; x++) {
      int m = (x & 1) | ((y & 1) << 1) | ((x & 2) << 1) | ((y & 2) << 2) |
              ((x & 4) << 2) | ((y & 4) << 3);
      int off = ((y >> 3) * 64 + (x >> 3)) * 64 + m;
      dst[off] = fb[y * FB_W + x];
    }
  C3D_TexFlush(&fbTex);
}

/* ---------- audio: MIDI original sintetizado + WAV originais ---------- */
static int g_ndsp = 0;
static ndspWaveBuf g_musica_wb, g_som_wb[8];
static void *g_musica_buf = NULL, *g_som_buf[8];
static char g_midis[64][256]; static int g_midis_n = 0;
static char g_wavs[128][256]; static int g_wavs_n = 0;
static int cmp_str(const void *a, const void *b) { return strcmp(a, b); }
static void listar(const char *pasta, const char *ext, char lista[][256],
                   int *n, int max) {
  *n = 0;
  DIR *d = opendir(pasta);
  if (!d) return;
  struct dirent *e;
  while ((e = readdir(d)) && *n < max) {
    const char *ponto = strrchr(e->d_name, '.');
    if (!ponto) continue;
    int igual = 1;
    for (int i = 0; ext[i]; i++)
      if ((ponto[i] | 32) != ext[i]) igual = 0;
    if (!igual) continue;
    snprintf(lista[*n], 256, "%s/%s", pasta, e->d_name);
    (*n)++;
  }
  closedir(d);
  qsort(lista, *n, 256, cmp_str);
}
static int dsp_disponivel(void) {
  FILE *f = fopen("sdmc:/3ds/dspfirm.cdc", "rb");
  if (!f) return 0;
  fclose(f); return 1;
}
static void audio_iniciar(const char *dir) {
  char pasta[300];
  snprintf(pasta, sizeof pasta, "%s/midi", dir);
  listar(pasta, ".mid", g_midis, &g_midis_n, 64);
  if (!g_midis_n) { snprintf(pasta, sizeof pasta, "%s/midi", dir);
    listar(pasta, ".midi", g_midis, &g_midis_n, 64); }
  snprintf(pasta, sizeof pasta, "%s/wav", dir);
  listar(pasta, ".wav", g_wavs, &g_wavs_n, 128);
  if (!dsp_disponivel() || ndspInit() != 0) return;
  ndspSetOutputMode(NDSP_OUTPUT_STEREO);
  g_ndsp = 1;
}
/* renderiza um MIDI (notas) p/ PCM mono 22050, loop, teto 90s */
typedef struct { int tick, nota, canal, ligado; } NotaEv;
static int ler_vlq(const unsigned char *b, long n, long *pos) {
  int v = 0;
  while (*pos < n) {
    unsigned char c = b[(*pos)++];
    v = (v << 7) | (c & 0x7F);
    if (!(c & 0x80)) break;
  }
  return v;
}
static void tocar_midi(int faixa) {
  if (!g_ndsp || faixa < 0 || faixa >= g_midis_n) return;
  FILE *f = fopen(g_midis[faixa], "rb");
  if (!f) return;
  fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
  unsigned char *b = malloc(n);
  if (!b || fread(b, 1, n, f) != (size_t)n) { free(b); fclose(f); return; }
  fclose(f);
  if (n < 14 || memcmp(b, "MThd", 4)) { free(b); return; }
  int div = (b[12] << 8) | b[13];
  if (div <= 0 || div > 960) div = 480;
  NotaEv *evs = malloc(sizeof(NotaEv) * 65536);
  int ev_n = 0, us_por_quarter = 500000;
  long pos = 14;
  while (pos + 8 <= n) {
    int tam = (b[pos+4] << 24) | (b[pos+5] << 16) | (b[pos+6] << 8) | b[pos+7];
    if (!memcmp(b + pos, "MTrk", 4)) {
      long p = pos + 8, fim = p + tam; if (fim > n) fim = n;
      int tick = 0, status = 0;
      while (p < fim) {
        tick += ler_vlq(b, fim, &p);
        if (p >= fim) break;
        if (b[p] & 0x80) status = b[p++];
        int tipo = status & 0xF0, canal = status & 0x0F;
        if (status == 0xFF) {
          int meta = b[p++]; int len = ler_vlq(b, fim, &p);
          if (meta == 0x51 && len == 3)
            us_por_quarter = (b[p] << 16) | (b[p+1] << 8) | b[p+2];
          p += len;
        } else if (status == 0xF0 || status == 0xF7) {
          int len = ler_vlq(b, fim, &p); p += len;
        } else if (tipo == 0x90 || tipo == 0x80) {
          int nota = b[p], vel = b[p+1]; p += 2;
          if (ev_n < 65536 && canal != 9) {
            evs[ev_n].tick = tick; evs[ev_n].nota = nota;
            evs[ev_n].canal = canal;
            evs[ev_n].ligado = (tipo == 0x90 && vel > 0);
            ev_n++;
          }
        } else if (tipo == 0xC0 || tipo == 0xD0) p += 1;
        else p += 2;
      }
    }
    pos += 8 + tam;
  }
  free(b);
  if (!ev_n) { free(evs); return; }
  double seg_por_tick = (us_por_quarter / 1e6) / div;
  int max_tick = 0;
  for (int i = 0; i < ev_n; i++) if (evs[i].tick > max_tick) max_tick = evs[i].tick;
  double dur = max_tick * seg_por_tick + 0.5;
  if (dur > 90) dur = 90;
  int amostras = (int)(dur * 22050);
  int16_t *pcm = linearAlloc(amostras * 2);
  if (!pcm) { free(evs); return; }
  memset(pcm, 0, amostras * 2);
  int ativas[16][128]; memset(ativas, 0, sizeof ativas);
  int ei = 0;
  /* ordena por tick (insertion simples: arquivos ja vem quase ordenados) */
  for (int i = 1; i < ev_n; i++) {
    NotaEv tmp = evs[i]; int j = i - 1;
    while (j >= 0 && evs[j].tick > tmp.tick) { evs[j+1] = evs[j]; j--; }
    evs[j+1] = tmp;
  }
  for (int s = 0; s < amostras; s++) {
    double t = s / 22050.0;
    while (ei < ev_n && evs[ei].tick * seg_por_tick <= t) {
      ativas[evs[ei].canal][evs[ei].nota] = evs[ei].ligado;
      ei++;
    }
    double v = 0; int vozes = 0;
    for (int c = 0; c < 16; c++)
      for (int nota = 0; nota < 128; nota++) if (ativas[c][nota]) {
        double freq = 440.0 * pow(2.0, (nota - 69) / 12.0);
        double fase = fmod(t * freq, 1.0);
        v += (c < 4 ? (fase < 0.5 ? 0.5 : -0.5) : sin(2 * M_PI * freq * t)) * 0.16;
        vozes++;
      }
    if (vozes > 8) v *= 8.0 / vozes;
    if (v > 0.9) v = 0.9; if (v < -0.9) v = -0.9;
    pcm[s] = (int16_t)(v * 32767);
  }
  free(evs);
  ndspChnReset(0);
  if (g_musica_buf) linearFree(g_musica_buf);
  g_musica_buf = pcm;
  float mix[12] = {0.7f, 0.7f};
  ndspChnSetInterp(0, NDSP_INTERP_LINEAR);
  ndspChnSetRate(0, 22050.0f);
  ndspChnSetFormat(0, NDSP_FORMAT_MONO_PCM16);
  ndspChnSetMix(0, mix);
  DSP_FlushDataCache(pcm, amostras * 2);
  memset(&g_musica_wb, 0, sizeof g_musica_wb);
  g_musica_wb.data_vaddr = pcm;
  g_musica_wb.nsamples = amostras;
  g_musica_wb.looping = true;
  ndspChnWaveBufAdd(0, &g_musica_wb);
}
static void tocar_wav(int id) {
  if (!g_ndsp || id < 0 || id >= g_wavs_n) return;
  FILE *f = fopen(g_wavs[id], "rb");
  if (!f) return;
  fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
  unsigned char *b = malloc(n);
  if (!b || fread(b, 1, n, f) != (size_t)n) { free(b); fclose(f); return; }
  fclose(f);
  if (n < 44 || memcmp(b, "RIFF", 4)) { free(b); return; }
  int canais = b[22] | (b[23] << 8);
  int taxa = b[24] | (b[25] << 8) | (b[26] << 16) | (b[27] << 24);
  int bits = b[34] | (b[35] << 8);
  long pos = 12; const unsigned char *dados = NULL; long dados_n = 0;
  while (pos + 8 <= n) {
    long tam = b[pos+4] | (b[pos+5] << 8) | (b[pos+6] << 16) | ((long)b[pos+7] << 24);
    if (!memcmp(b + pos, "data", 4)) { dados = b + pos + 8; dados_n = tam; break; }
    pos += 8 + tam + (tam & 1);
  }
  if (!dados || bits != 16 || taxa <= 0) { free(b); return; }
  int amostras = dados_n / (2 * (canais > 0 ? canais : 1));
  int16_t *pcm = linearAlloc(amostras * 2);
  if (!pcm) { free(b); return; }
  for (int i = 0; i < amostras; i++) {
    const unsigned char *p = dados + i * 2 * canais;
    pcm[i] = (int16_t)(p[0] | (p[1] << 8));
  }
  free(b);
  static int canal = 1;
  canal = 1 + (canal % 7);
  ndspChnReset(canal);
  if (g_som_buf[canal]) linearFree(g_som_buf[canal]);
  g_som_buf[canal] = pcm;
  float mix[12] = {0.8f, 0.8f};
  ndspChnSetInterp(canal, NDSP_INTERP_LINEAR);
  ndspChnSetRate(canal, (float)taxa);
  ndspChnSetFormat(canal, NDSP_FORMAT_MONO_PCM16);
  ndspChnSetMix(canal, mix);
  DSP_FlushDataCache(pcm, amostras * 2);
  memset(&g_som_wb[canal], 0, sizeof g_som_wb[canal]);
  g_som_wb[canal].data_vaddr = pcm;
  g_som_wb[canal].nsamples = amostras;
  g_som_wb[canal].looping = false;
  ndspChnWaveBufAdd(canal, &g_som_wb[canal]);
}

int main(void) {
  gfxInitDefault();
  C3D_Init(C3D_DEFAULT_CMDBUF_SIZE);
  C2D_Init(C2D_DEFAULT_MAX_OBJECTS);
  C2D_Prepare();
  topT = C2D_CreateScreenTarget(GFX_TOP, GFX_LEFT);
  botT = C2D_CreateScreenTarget(GFX_BOTTOM, GFX_LEFT);
  buf = C2D_TextBufNew(8192);
  C3D_TexInit(&fbTex, 512, 256, GPU_RGBA8);
  C3D_TexSetFilter(&fbTex, GPU_LINEAR, GPU_LINEAR);
  fbSub.width = FB_W; fbSub.height = FB_H;
  fbSub.left = 0; fbSub.top = 1.0f;
  fbSub.right = FB_W / 512.0f; fbSub.bottom = 1.0f - FB_H / 256.0f;
  fbImg.tex = &fbTex; fbImg.subtex = &fbSub;

  motor_iniciar("sdmc:/akuji");
  audio_iniciar(motor_dir_dados());

  while (aptMainLoop()) {
    hidScanInput();
    u32 held = hidKeysHeld();
    circlePosition cp; hidCircleRead(&cp);
    Entrada in = {0};
    in.esq = (held & KEY_LEFT) || cp.dx < -40;
    in.dir = (held & KEY_RIGHT) || cp.dx > 40;
    in.cima = (held & KEY_UP) || cp.dy > 40;
    in.baixo = (held & KEY_DOWN) || cp.dy < -40;
    in.pulo = !!(held & KEY_A);
    in.fogo = !!(held & (KEY_B | KEY_X));
    in.especial = !!(held & (KEY_R | KEY_Y));
    in.pausa = !!(held & KEY_START);
    in.confirma = !!(held & KEY_A);
    in.cancela = !!(held & (KEY_B | KEY_SELECT));
    motor_frame(in);
    int musica = motor_musica_pedido();
    if (musica >= 0) tocar_midi(musica);
    int som;
    while ((som = motor_som_pedido()) >= 0) tocar_wav(som);

    subir_fb();
    C3D_FrameBegin(C3D_FRAME_SYNCDRAW);
    C2D_TargetClear(topT, C2D_Color32(20, 14, 40, 255));
    C2D_SceneBegin(topT);
    C2D_DrawImageAt(fbImg, 40, 0, 0.5f, NULL, 1.0f, 1.0f);
    C2D_TargetClear(botT, C2D_Color32(26, 18, 50, 255));
    C2D_SceneBegin(botT);
    char status[512];
    snprintf(status, sizeof status, "%s", motor_status());
    int y = 24; char *save = NULL;
    for (char *l = strtok_r(status, "\n", &save); l;
         l = strtok_r(NULL, "\n", &save), y += 26)
      texto(24, y, 0.58f, C2D_Color32(255, 255, 255, 255), l);
    C3D_FrameEnd(0);
  }
  if (g_ndsp) ndspExit();
  C2D_TextBufDelete(buf);
  C2D_Fini(); C3D_Fini(); gfxExit();
  return 0;
}
