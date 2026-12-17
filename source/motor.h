#ifndef MOTOR_H
#define MOTOR_H

#include <stdint.h>

#define FB_W 320
#define FB_H 240

typedef struct {
  int esq, dir, cima, baixo;
  int pulo, confirma, cancela;
  int fogo, especial, pausa;
} Entrada;

int motor_iniciar(const char *dir_dados);
void motor_frame(Entrada e);
uint32_t *motor_fb(void);
const char *motor_erro(void);
const char *motor_dir_dados(void);
int motor_tem_dados(void);
int motor_musica_pedido(void);
int motor_som_pedido(void);
const char *motor_status(void);
void motor_debug(char *buf, int cap);

#endif
