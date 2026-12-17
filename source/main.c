/* Akuji The Demon 3DS - versao redesenhada fiel EMBUTIDA no .cia.
   Jogo completo em pt-BR sem arquivos de dados no SD: instalou,
   jogou. Motor proprio (motor.c) desenha 400x240 nativo: tela de
   cima cheia, sem barras, pixel nitido; tela de baixo
   status/comandos pt-BR.
   Musica e sons sintetizados no aparelho. Old/New 3DS, 2DS, 64MB. */
#include <3ds.h>
#include <citro2d.h>
#include <citro3d.h>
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
/* sobe o framebuffer 400x240 p/ textura 512x256 (tiles 8x8 Morton) */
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

/* ---------- audio embutido: musica e sons sintetizados ---------- */
static int g_ndsp = 0;
static ndspWaveBuf g_musica_wb, g_som_wb[8];
static void *g_musica_buf = NULL, *g_som_buf[8];
static int dsp_disponivel(void) {
  FILE *f = fopen("sdmc:/3ds/dspfirm.cdc", "rb");
  if (!f) return 0;
  fclose(f); return 1;
}
static void audio_iniciar(void) {
  if (!dsp_disponivel() || ndspInit() != 0) return;
  ndspSetOutputMode(NDSP_OUTPUT_STEREO);
  g_ndsp = 1;
}
/* 3 temas originais em loop (notas MIDI), clima de labirinto */
static const int TEMAS[3][32] = {
 {57,60,64,60, 55,59,62,59, 53,57,60,57, 52,55,59,55,
  57,60,64,67, 64,60,59,55, 53,57,62,59, 57,0,57,0},
 {62,65,69,65, 60,64,67,64, 58,62,65,62, 57,60,64,60,
  62,65,69,72, 69,65,64,60, 58,62,67,64, 62,0,62,0},
 {50,53,57,53, 48,52,55,52, 46,50,53,50, 45,48,52,48,
  50,53,57,60, 57,53,52,48, 46,50,55,52, 50,0,50,0}};
static void tocar_musica(int faixa) {
  if (!g_ndsp || faixa < 0 || faixa > 2) return;
  int amostras = 22050 * 8;
  int16_t *pcm = linearAlloc(amostras * 2);
  if (!pcm) return;
  for (int s = 0; s < amostras; s++) {
    double t = s / 22050.0;
    int passo = (int)(t * 4) % 32;
    int nota = TEMAS[faixa][passo];
    int baixo = TEMAS[faixa][passo & ~3] - 12;
    double v = 0;
    if (nota) {
      double f = 440.0 * pow(2.0, (nota - 69) / 12.0);
      double env = 1.0 - fmod(t * 4, 1.0) * 0.6;
      v += sin(2 * M_PI * f * t) * 0.30 * env;
      v += sin(2 * M_PI * f * 2 * t) * 0.08 * env;
    }
    if (baixo > 20) {
      double f = 440.0 * pow(2.0, (baixo - 69) / 12.0);
      v += sin(2 * M_PI * f * t) * 0.22;
    }
    if (v > 0.9) v = 0.9; if (v < -0.9) v = -0.9;
    pcm[s] = (int16_t)(v * 32767);
  }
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
static void tocar_som(int id) {
  if (!g_ndsp || id < 0) return;
  static const double FREQ[] = {880,520,300,180,990,1320,140,110,220};
  double f0 = FREQ[id % 9];
  int amostras = 22050 / 4;
  int16_t *pcm = linearAlloc(amostras * 2);
  if (!pcm) return;
  for (int s = 0; s < amostras; s++) {
    double t = s / 22050.0;
    double f = f0 * (id == 1 || id == 4 || id == 5 ? 1.0 + t * 1.5 : 1.0 - t * 0.8);
    double env = 1.0 - t * 4;
    double v = sin(2 * M_PI * f * t) * 0.45 * env;
    pcm[s] = (int16_t)(v * 32767);
  }
  static int canal = 1;
  canal = 1 + (canal % 7);
  ndspChnReset(canal);
  if (g_som_buf[canal]) linearFree(g_som_buf[canal]);
  g_som_buf[canal] = pcm;
  float mix[12] = {0.8f, 0.8f};
  ndspChnSetInterp(canal, NDSP_INTERP_LINEAR);
  ndspChnSetRate(canal, 22050.0f);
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
  C3D_TexSetFilter(&fbTex, GPU_NEAREST, GPU_NEAREST); /* pixel nitido */
  fbSub.width = FB_W; fbSub.height = FB_H;
  fbSub.left = 0; fbSub.top = 1.0f;
  fbSub.right = FB_W / 512.0f; fbSub.bottom = 1.0f - FB_H / 256.0f;
  fbImg.tex = &fbTex; fbImg.subtex = &fbSub;

  motor_iniciar(NULL); /* embutido: sem dados no SD */
  audio_iniciar();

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
    if (musica >= 0) tocar_musica(musica);
    int som;
    while ((som = motor_som_pedido()) >= 0) tocar_som(som);

    subir_fb();
    C3D_FrameBegin(C3D_FRAME_SYNCDRAW);
    C2D_TargetClear(topT, C2D_Color32(20, 14, 40, 255));
    C2D_SceneBegin(topT);
    C2D_DrawImageAt(fbImg, 0, 0, 0.5f, NULL, 1.0f, 1.0f); /* 400x240 cheio */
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
