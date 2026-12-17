/* Akuji The Demon 3DS - versao redesenhada fiel EMBUTIDA no .cia.
   Jogo completo em pt-BR, arte/mapas/textos proprios recriando a
   estrutura do classico. Sem arquivos de dados no SD: instalou,
   jogou. Framebuffer 400x240 (tela de cima cheia, sem barras):
   mundo 320x240 centrado e cenario estendido nas laterais.
   O mesmo motor
   roda no 3DS (main.c) e no teste de PC (tools/teste_host.c). */
#pragma once
#include <stdint.h>
#define FB_W 400
#define FB_H 240
typedef struct {
  int esq, dir, cima, baixo;
  int pulo, fogo, pausa, confirma, cancela, especial;
} Entrada;
int motor_iniciar(const char *dir); /* dir ignorado: embutido */
void motor_frame(Entrada in);
uint32_t *motor_fb(void);
const char *motor_erro(void);
const char *motor_status(void);
int motor_musica_pedido(void); /* tema 0..2 ou -1 */
int motor_som_pedido(void);    /* efeito 0..8 ou -1 */
const char *motor_dir_dados(void);
int motor_tem_dados(void);
void motor_debug(char *buf, int cap);
