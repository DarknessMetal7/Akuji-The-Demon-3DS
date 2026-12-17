/* Akuji The Demon 3DS - motor original, arte desenhada por codigo.
   Nenhum asset do jogo original e distribuido. Textos pt-BR sem acentos
   (fonte padrao do 3DS). Compativel Old/New 3DS, 2DS, 64MB, sem 3D. */
#include <3ds.h>
#include <citro2d.h>
#include <citro3d.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "bgm.h"

#define COR(r,g,b) C2D_Color32(r,g,b,255)
#define MUNDO_W 3400.0f
static C3D_RenderTarget *topT,*botT;
static C2D_TextBuf buf;
static int frame=0, estado=0; /*0 titulo 1 intro 2 jogo 3 pausa 4 fim 5 gameover 6 ajuda*/
static float px=60,py=170,vx=0,vy=0,cam=0; static int face=1,noChao=0,vida=6,vidaMax=6;
static int poderCorrer=0,poderFogo=0,poderPulo=0,caveiras=0,invuln=0,ataque=0,tiroCd=0;
static float checkX=60,checkY=170; static char msg[96]=""; static int msgT=0;
static int chefeVida=30,chefeAtivo=0,chefeMorto=0; static float bx=3120,by=150,bvx=0,bvy=0; static int bT=0;

typedef struct{float x,y,w,h;int tipo;} Plat; /*0 pedra 1 madeira 2 gelo 3 lava*/
static Plat plats[]={
 {0,208,520,32,0},{560,208,360,32,0},{980,208,520,32,0},{1560,208,520,32,0},
 {2140,208,460,32,0},{2660,208,740,32,0},
 {180,160,90,12,1},{330,118,90,12,1},{620,150,90,12,1},{760,104,90,12,1},
 {1040,150,90,12,1},{1200,104,90,12,1},{1360,150,90,12,1},{1640,150,90,12,1},
 {1800,104,90,12,1},{1960,150,90,12,1},{2220,140,90,12,1},{2380,92,90,12,1},
 {2540,140,90,12,1},{2740,150,90,12,1},{2900,104,90,12,1},
 {500,224,80,16,3},{900,224,100,16,3},{1480,224,100,16,3},{2060,224,100,16,3},{2580,224,100,16,3},
 {-20,0,20,240,0},{3400,0,20,240,0}};
#define NPLAT (sizeof(plats)/sizeof(plats[0]))
typedef struct{float x,y;int tipo,pego;} Item; /*0 caveira 1 correr 2 fogo 3 pulo 4 coracao*/
static Item itens[]={{360,92,0,0},{790,78,1,0},{1230,78,0,0},{1420,182,2,0},{1830,78,0,0},
 {2410,66,3,0},{2570,114,0,0},{2930,78,0,0},{1080,182,4,0},{2280,182,4,0},{650,182,0,0}};
#define NITEM (sizeof(itens)/sizeof(itens[0]))
typedef struct{float x,y,base;int tipo,vida,dir,t;} Inimigo;
static Inimigo inis[]={{420,190,420,0,2,1,0},{700,190,700,0,2,1,0},{1120,120,1120,1,1,1,0},
 {1300,190,1300,2,3,1,0},{1720,190,1720,0,2,1,0},{1900,110,1900,1,1,1,0},
 {2320,190,2320,2,3,1,0},{2800,190,2800,2,3,1,0}};
#define NINI (sizeof(inis)/sizeof(inis[0]))
typedef struct{float x,y,vx;int dono,vida;} Tiro;
static Tiro tiros[24];

static void texto(float x,float y,float s,u32 c,const char*t){
 C2D_Text tx; C2D_TextBufClear(buf); C2D_TextParse(&tx,buf,t); C2D_TextOptimize(&tx);
 C2D_DrawText(&tx,C2D_WithColor,x,y,0.9f,s,s,c);}
static void textoC(float cx,float y,float s,u32 c,const char*t){
 C2D_Text tx;float w,h; C2D_TextBufClear(buf); C2D_TextParse(&tx,buf,t); C2D_TextOptimize(&tx);
 C2D_TextGetDimensions(&tx,s,s,&w,&h); C2D_DrawText(&tx,C2D_WithColor,cx-w/2,y,0.9f,s,s,c);}
static void ret(float x,float y,float w,float h,u32 c){C2D_DrawRectSolid(x,y,0.5f,w,h,c);}
static int colide(float x,float y,float w,float h,Plat*p){return x<p->x+p->w&&x+w>p->x&&y<p->y+p->h&&y+h>p->y;}
static void dizer(const char*t){snprintf(msg,sizeof msg,"%s",t);msgT=300;}
static void salvar(void){FILE*f=fopen("sdmc:/akuji3ds-save.txt","w");if(!f)return;
 fprintf(f,"%f %f %d %d %d %d %d\n",checkX,checkY,poderCorrer,poderFogo,poderPulo,caveiras,vidaMax);fclose(f);}
static void carregar(void){FILE*f=fopen("sdmc:/akuji3ds-save.txt","r");if(!f)return;
 if(fscanf(f,"%f %f %d %d %d %d %d",&checkX,&checkY,&poderCorrer,&poderFogo,&poderPulo,&caveiras,&vidaMax)==7){px=checkX;py=checkY;vida=vidaMax;}
 fclose(f);}
static void novoJogo(void){px=60;py=170;checkX=60;checkY=170;vida=vidaMax=6;poderCorrer=poderFogo=poderPulo=caveiras=0;
 chefeVida=30;chefeAtivo=chefeMorto=0;bx=3120;by=150;
 for(unsigned i=0;i<NITEM;i++)itens[i].pego=0;
 for(unsigned i=0;i<NINI;i++)inis[i].vida=inis[i].tipo==1?1:(inis[i].tipo==2?3:2);
 memset(tiros,0,sizeof tiros); salvar();}
static void dano(int n){if(invuln>0||estado!=2)return;vida-=n;invuln=90;vy=-4;
 if(vida<=0){estado=5;}}
static void atirar(float x,float y,float v,int dono){for(int i=0;i<24;i++)if(!tiros[i].vida){
 tiros[i].x=x;tiros[i].y=y;tiros[i].vx=v;tiros[i].dono=dono;tiros[i].vida=140;return;}}

static void desenhaAkuji(float x,float y,int dir,int anim){
 float bob=(anim&&(frame/8)%2)?1:0; y+=bob;
 /* capa, corpo rosa, cabeca, chifres, olhos, pes - desenho original */
 C2D_DrawTriangle(x+6-dir*10,y+12,0.6f,x+6-dir*2,y+8,0.6f,x+6-dir*4,y+30,0.6f,COR(90,20,110));
 ret(x+2,y+14,12,14,COR(245,130,170)); ret(x,y+2,16,14,COR(255,165,195));
 C2D_DrawTriangle(x+1,y+3,0.65f,x+4,y-5,0.65f,x+6,y+3,0.65f,COR(255,230,180));
 C2D_DrawTriangle(x+10,y+3,0.65f,x+13,y-5,0.65f,x+15,y+3,0.65f,COR(255,230,180));
 ret(x+(dir>0?10:3),y+8,3,4,COR(30,10,40)); ret(x+(dir>0?5:8),y+8,2,3,COR(30,10,40));
 ret(x+1,y+28,6,4,COR(120,40,90)); ret(x+9,y+28,6,4,COR(120,40,90));
 if(ataque>0)ret(x+(dir>0?16:-8),y+14,9,4,COR(255,220,120));
}
static void desenhaInimigo(Inimigo*e,float sx){
 if(e->tipo==0){C2D_DrawCircleSolid(sx+10,e->y+10,0.6f,11,COR(90,200,120));ret(sx+5,e->y+6,3,4,COR(20,40,20));ret(sx+13,e->y+6,3,4,COR(20,40,20));}
 else if(e->tipo==1){ret(sx+5,e->y+4,12,10,COR(150,90,200));C2D_DrawTriangle(sx+5,e->y+8,0.6f,sx-8,e->y+2+((frame/6)%2)*4,0.6f,sx+5,e->y+14,0.6f,COR(110,60,160));
  C2D_DrawTriangle(sx+17,e->y+8,0.6f,sx+30,e->y+2+((frame/6)%2)*4,0.6f,sx+17,e->y+14,0.6f,COR(110,60,160));ret(sx+9,e->y+7,3,3,COR(255,80,80));}
 else{ret(sx+3,e->y,14,22,COR(230,225,200));ret(sx+5,e->y+5,4,5,COR(20,20,30));ret(sx+12,e->y+5,4,5,COR(20,20,30));ret(sx+2,e->y+22,16,4,COR(180,170,140));}
}
static void fundo(void){
 ret(0,0,400,240,COR(24,16,44));
 for(int i=0;i<40;i++){int x=(i*67-(int)(cam*0.2f))%420;if(x<0)x+=420;ret(x,18+(i*37)%90,2,2,COR(220,210,255));}
 C2D_DrawCircleSolid(352,42,0.3f,24,COR(245,235,190));C2D_DrawCircleSolid(342,36,0.31f,20,COR(24,16,44));
 for(int i=0;i<7;i++){float x=i*72-fmodf(cam*0.45f,72);C2D_DrawTriangle(x,208,0.35f,x+34,96+(i%3)*18,0.35f,x+68,208,0.35f,COR(42,30,70));}
}
static void desenhaJogo(void){
 fundo();
 for(unsigned i=0;i<NPLAT;i++){Plat*p=&plats[i];float x=p->x-cam;if(x+p->w<0||x>400)continue;
  u32 c=p->tipo==1?COR(130,84,48):p->tipo==3?COR(235,90,30):COR(74,64,96);
  ret(x,p->y,p->w,p->h,c);ret(x,p->y,p->w,5,p->tipo==3?COR(255,190,60):COR(130,120,160));
  for(float bx2=x+8;bx2<x+p->w-8;bx2+=28)ret(bx2,p->y+12,16,3,COR(50,42,72));}
 /* portoes de poder */
 if(!poderFogo){ret(1500-cam,150,14,58,COR(40,140,60));texto(1460-cam,132,0.42f,COR(180,255,180),"Vinhas! Fogo?");}
 if(caveiras<6){ret(3020-cam,120,14,88,COR(150,130,60));texto(2950-cam,100,0.42f,COR(255,230,150),"Porta: 6 caveiras");}
 /* estatuas checkpoint */
 float est[]={60,1040,1900,2700};for(int i=0;i<4;i++){float x=est[i]-cam;if(x>-30&&x<400){ret(x,178,18,30,COR(120,110,150));C2D_DrawCircleSolid(x+9,170,0.6f,9,COR(180,170,210));}}
 for(unsigned i=0;i<NITEM;i++){if(itens[i].pego)continue;float x=itens[i].x-cam,y=itens[i].y+sinf(frame*0.08f+i)*3;if(x<-30||x>400)continue;
  if(itens[i].tipo==0){C2D_DrawCircleSolid(x+8,y+8,0.7f,9,COR(245,240,220));ret(x+4,y+7,3,4,COR(30,20,40));ret(x+10,y+7,3,4,COR(30,20,40));}
  else if(itens[i].tipo==4){C2D_DrawCircleSolid(x+6,y+7,0.7f,6,COR(240,60,90));C2D_DrawCircleSolid(x+13,y+7,0.7f,6,COR(240,60,90));C2D_DrawTriangle(x,y+9,0.7f,x+19,y+9,0.7f,x+9,y+20,0.7f,COR(240,60,90));}
  else{C2D_DrawCircleSolid(x+9,y+10,0.7f,11,COR(255,210,70));texto(x+4,y+2,0.55f,COR(80,40,0),itens[i].tipo==1?"R":itens[i].tipo==2?"F":"P");}}
 for(unsigned i=0;i<NINI;i++)if(inis[i].vida>0){float x=inis[i].x-cam;if(x>-40&&x<400)desenhaInimigo(&inis[i],x);}
 if(chefeAtivo&&!chefeMorto){float x=bx-cam;ret(x,by,26,42,COR(220,225,240));ret(x+4,by-16,18,18,COR(245,205,170));
  ret(x+2,by-20,22,7,COR(255,210,70));ret(x+(bx<px?20:-14),by+12,16,5,COR(200,210,230));
  ret(90,18,220,10,COR(60,20,30));ret(92,20,216.0f*chefeVida/30,6,COR(240,60,80));textoC(200,30,0.45f,COR(255,255,255),"HEROI QUE ROUBOU SEUS PODERES");}
 for(int i=0;i<24;i++)if(tiros[i].vida)C2D_DrawCircleSolid(tiros[i].x-cam,tiros[i].y,0.8f,5,tiros[i].dono?COR(120,200,255):COR(255,140,40));
 if(!(invuln>0&&(frame/4)%2))desenhaAkuji(px-cam,py-14,face,fabsf(vx)>0.2f);
 /* HUD */
 for(int i=0;i<vidaMax;i++)C2D_DrawCircleSolid(16+i*18,16,0.9f,7,i<vida?COR(240,60,90):COR(80,50,70));
 char hud[80];snprintf(hud,sizeof hud,"Caveiras %d/6  %s%s%s",caveiras,poderCorrer?"CORRER ":"",poderFogo?"FOGO ":"",poderPulo?"PULO+":"");
 texto(8,28,0.5f,COR(255,255,255),hud);
 const char*zona=px<950?"Entrada do Labirinto":px<1550?"Biblioteca Sombria":px<2150?"Caverna das Vinhas":px<2750?"Torre da Lua":"Altar do Heroi";
 textoC(200,4,0.48f,COR(230,210,255),zona);
 if(msgT>0){ret(30,196,340,30,COR(20,14,36));textoC(200,203,0.52f,COR(255,240,190),msg);}
}
static void desenhaBaixo(void){
 ret(0,0,320,240,COR(28,20,52));textoC(160,10,0.65f,COR(255,210,240),"AKUJI THE DEMON");
 textoC(160,36,0.48f,COR(220,210,255),"Mapa do labirinto");
 ret(20,70,280,18,COR(60,48,92));ret(20,70,280*px/MUNDO_W,18,COR(245,130,170));
 texto(20,96,0.48f,COR(255,255,255),"Entrada   Biblioteca   Caverna   Torre   Altar");
 char s[100];snprintf(s,sizeof s,"Caveiras: %d/6   Vida: %d/%d",caveiras,vida,vidaMax);textoC(160,126,0.55f,COR(255,240,190),s);
 texto(24,152,0.5f,COR(255,255,255),"D-Pad/Circle: andar    A: pular");
 texto(24,174,0.5f,COR(255,255,255),"B: correr   X: garra   Y: fogo");
 texto(24,196,0.5f,COR(255,255,255),"START: pausa   SELECT: ajuda");
 textoC(160,220,0.42f,COR(190,170,220),"By DarknessMetal7");
}
static void logica(void){
 u32 down=hidKeysDown(),held=hidKeysHeld();circlePosition cp;hidCircleRead(&cp);
 if(estado==0){if(down&KEY_A){novoJogo();estado=1;}if(down&KEY_X){carregar();estado=2;}if(down&KEY_SELECT)estado=6;return;}
 if(estado==1){if(down&(KEY_A|KEY_START))estado=2;return;}
 if(estado==6){if(down&(KEY_B|KEY_SELECT|KEY_START))estado=0;return;}
 if(estado==3){if(down&KEY_START)estado=2;if(down&KEY_SELECT){salvar();estado=0;}return;}
 if(estado==4||estado==5){if(down&KEY_A){if(estado==5){px=checkX;py=checkY;vida=vidaMax;estado=2;}else estado=0;}return;}
 if(down&KEY_START){estado=3;return;}
 float vel=(held&KEY_B)&&poderCorrer?4.2f:2.2f;vx=0;
 if((held&KEY_LEFT)||cp.dx<-40){vx=-vel;face=-1;}
 if((held&KEY_RIGHT)||cp.dx>40){vx=vel;face=1;}
 if((down&KEY_A)&&noChao){vy=poderPulo?-11.5f:-8.8f;noChao=0;}
 if((down&KEY_X)&&ataque<=0){ataque=14;
   for(unsigned i=0;i<NINI;i++)if(inis[i].vida>0&&fabsf(inis[i].x-px)<42&&fabsf(inis[i].y-py)<42)inis[i].vida-=2;
   if(chefeAtivo&&fabsf(bx-px)<52&&fabsf(by-py)<60){chefeVida-=2;if(chefeVida<=0){chefeMorto=1;estado=4;}}}
 if((down&KEY_Y)&&poderFogo&&tiroCd<=0){atirar(px+8+face*14,py+8,face*6,0);tiroCd=18;}
 if(ataque>0)ataque--;if(tiroCd>0)tiroCd--;if(invuln>0)invuln--;if(msgT>0)msgT--;
 vy+=0.45f;if(vy>10)vy=10;
 px+=vx;for(unsigned i=0;i<NPLAT;i++)if(plats[i].tipo!=3&&colide(px,py,16,32,&plats[i]))px-=vx;
 if(!poderFogo&&px>1484&&px<1520&&py>120)px=1484;
 if(caveiras<6&&px>3004&&px<3040)px=3004;
 py+=vy;noChao=0;
 for(unsigned i=0;i<NPLAT;i++){Plat*p=&plats[i];if(colide(px,py,16,32,p)){
   if(p->tipo==3){dano(1);px=checkX;py=checkY;vx=vy=0;break;}
   if(vy>=0&&py+32-vy<=p->y+8){py=p->y-32;vy=0;noChao=1;}else if(vy<0){py=p->y+p->h;vy=0;}}}
 if(py>260){dano(1);px=checkX;py=checkY;vy=0;}
 float est[]={60,1040,1900,2700};for(int i=0;i<4;i++)if(fabsf(px-est[i])<24&&(checkX!=est[i])){checkX=est[i];checkY=176;salvar();dizer("Checkpoint salvo!");}
 for(unsigned i=0;i<NITEM;i++){Item*it=&itens[i];if(!it->pego&&fabsf(it->x-px)<28&&fabsf(it->y-py)<40){it->pego=1;
   if(it->tipo==0){caveiras++;dizer("Caveira recuperada!");}else if(it->tipo==1){poderCorrer=1;dizer("Poder: CORRER! Segure B.");}
   else if(it->tipo==2){poderFogo=1;dizer("Poder: FOGO! Aperte Y.");}else if(it->tipo==3){poderPulo=1;dizer("Poder: PULO ALTO!");}
   else{vida=vidaMax;dizer("Vida restaurada!");}salvar();}}
 for(unsigned i=0;i<NINI;i++){Inimigo*e=&inis[i];if(e->vida<=0)continue;e->t++;
   if(e->tipo==1){e->x=e->base+sinf(e->t*0.03f)*55;e->y=112+sinf(e->t*0.09f)*16;}
   else{e->x+=e->dir*(e->tipo==2?0.7f:0.55f);if(fabsf(e->x-e->base)>70)e->dir*=-1;}
   if(fabsf(e->x-px)<24&&fabsf(e->y-py)<34){if(vy>2&&py<e->y-8){e->vida--;vy=-6;}else dano(1);}}
 for(int i=0;i<24;i++){Tiro*t=&tiros[i];if(!t->vida)continue;t->x+=t->vx;t->vida--;
   if(!t->dono){for(unsigned j=0;j<NINI;j++)if(inis[j].vida>0&&fabsf(inis[j].x-t->x)<22&&fabsf(inis[j].y-t->y)<30){inis[j].vida-=2;t->vida=0;}
     if(chefeAtivo&&fabsf(bx-t->x)<30&&fabsf(by-t->y)<55){chefeVida-=2;t->vida=0;if(chefeVida<=0){chefeMorto=1;estado=4;}}}
   else if(fabsf(px-t->x)<20&&fabsf(py+14-t->y)<28){dano(1);t->vida=0;}}
 if(px>3060&&!chefeAtivo&&!chefeMorto){chefeAtivo=1;dizer("O heroi apareceu! Recupere sua honra!");}
 if(chefeAtivo&&!chefeMorto){bT++;bvx=(px<bx?-1.1f:1.1f);bx+=bvx;bvy+=0.4f;by+=bvy;
   if(by>=166){by=166;bvy=0;if(bT%150==0)bvy=-8;}
   if(bT%110==0)atirar(bx+10,by+16,px<bx?-4:4,1);
   if(fabsf(bx-px)<30&&fabsf(by-py)<48)dano(1);}
 cam=px-190;if(cam<0)cam=0;if(cam>MUNDO_W-400)cam=MUNDO_W-400;
}
int main(void){
 gfxInitDefault();C3D_Init(C3D_DEFAULT_CMDBUF_SIZE);C2D_Init(C2D_DEFAULT_MAX_OBJECTS);C2D_Prepare();
 topT=C2D_CreateScreenTarget(GFX_TOP,GFX_LEFT);botT=C2D_CreateScreenTarget(GFX_BOTTOM,GFX_LEFT);
 buf=C2D_TextBufNew(8192);romfsInit();bgm_init();
 while(aptMainLoop()){hidScanInput();frame++;logica();
  C3D_FrameBegin(C3D_FRAME_SYNCDRAW);
  C2D_TargetClear(topT,COR(24,16,44));C2D_SceneBegin(topT);
  if(estado==0){fundo();desenhaAkuji(192,86,1,1);
    textoC(200,24,0.95f,COR(255,170,205),"AKUJI");textoC(200,58,0.62f,COR(255,230,160),"THE DEMON 3DS");
    textoC(200,142,0.55f,COR(255,255,255),"A: Novo jogo");textoC(200,166,0.55f,COR(255,255,255),"X: Continuar   SELECT: Ajuda");
    textoC(200,202,0.48f,COR(220,200,255),"Aventura completa em portugues");}
  else if(estado==1){fundo();desenhaAkuji(80,150,1,1);
    textoC(200,30,0.7f,COR(255,210,240),"A historia");
    textoC(200,76,0.52f,COR(255,255,255),"Akuji era um demonio poderoso,");
    textoC(200,100,0.52f,COR(255,255,255),"mas um heroi roubou seus poderes");
    textoC(200,124,0.52f,COR(255,255,255),"e o prendeu neste labirinto.");
    textoC(200,156,0.52f,COR(255,240,190),"Recupere correr, fogo, pulo alto");
    textoC(200,180,0.52f,COR(255,240,190),"e as 6 caveiras. Depois, vinganca!");
    textoC(200,214,0.5f,COR(255,255,255),"Aperte A");}
  else if(estado==6){ret(0,0,400,240,COR(28,20,52));textoC(200,18,0.7f,COR(255,210,240),"Como jogar");
    texto(34,62,0.55f,COR(255,255,255),"Ande, pule e explore o labirinto.");
    texto(34,92,0.55f,COR(255,255,255),"X: garra. Y: fogo, apos o poder.");
    texto(34,122,0.55f,COR(255,255,255),"B: correr, apos o poder.");
    texto(34,152,0.55f,COR(255,255,255),"Pule nos inimigos ou use a garra.");
    texto(34,182,0.55f,COR(255,240,190),"Estatuas salvam seu progresso.");
    textoC(200,214,0.5f,COR(255,255,255),"B: voltar");}
  else{desenhaJogo();
    if(estado==3){ret(70,70,260,100,COR(24,18,48));textoC(200,88,0.7f,COR(255,255,255),"PAUSA");
      textoC(200,124,0.5f,COR(255,240,190),"START: continuar");textoC(200,148,0.5f,COR(255,255,255),"SELECT: salvar e sair");}
    if(estado==5){ret(0,0,400,240,COR(40,10,24));textoC(200,80,0.8f,COR(255,120,150),"AKUJI CAIU...");
      textoC(200,130,0.55f,COR(255,255,255),"A: voltar ao checkpoint");}
    if(estado==4){fundo();desenhaAkuji(192,110,1,1);textoC(200,30,0.75f,COR(255,230,150),"VITORIA!");
      textoC(200,66,0.55f,COR(255,255,255),"Akuji recuperou poderes e caveiras.");
      textoC(200,92,0.55f,COR(255,255,255),"O labirinto esta livre. Fim!");
      textoC(200,190,0.52f,COR(255,240,190),"A: titulo   Obrigado por jogar!");}}
  C2D_TargetClear(botT,COR(28,20,52));C2D_SceneBegin(botT);desenhaBaixo();
  C3D_FrameEnd(0);
 }
 bgm_exit();C2D_TextBufDelete(buf);C2D_Fini();C3D_Fini();gfxExit();return 0;
}
