#include <3ds.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "bgm.h"
static void* audio=NULL;
static ndspWaveBuf wave;
static bool ok=false;
void bgm_init(void){
  FILE* f=fopen("romfs:/bgm.wav","rb");
  if(!f) return;
  fseek(f,0,SEEK_END); long size=ftell(f); fseek(f,0,SEEK_SET);
  if(size<=44){fclose(f);return;}
  unsigned char* raw=malloc(size);
  if(!raw||fread(raw,1,size,f)!=(size_t)size){free(raw);fclose(f);return;}
  fclose(f);
  unsigned rate=0; int channels=1; long off=-1; unsigned dsize=0;
  for(long i=12;i+8<size;){
    unsigned cs=raw[i+4]|(raw[i+5]<<8)|(raw[i+6]<<16)|((unsigned)raw[i+7]<<24);
    if(!memcmp(raw+i,"fmt ",4)){channels=raw[i+10]|(raw[i+11]<<8);rate=raw[i+12]|(raw[i+13]<<8)|(raw[i+14]<<16)|((unsigned)raw[i+15]<<24);}
    if(!memcmp(raw+i,"data",4)){off=i+8;dsize=cs;break;}
    i+=8+cs+(cs&1);
  }
  if(off<0||!rate||(channels!=1&&channels!=2)){free(raw);return;}
  if(off+dsize>(unsigned)size) dsize=size-off;
  audio=linearAlloc(dsize);
  if(!audio){free(raw);return;}
  memcpy(audio,raw+off,dsize); free(raw);
  if(R_FAILED(ndspInit())){linearFree(audio);audio=NULL;return;}
  ndspSetOutputMode(NDSP_OUTPUT_STEREO);
  ndspChnReset(0);
  ndspChnSetInterp(0,NDSP_INTERP_LINEAR);
  ndspChnSetRate(0,(float)rate);
  ndspChnSetFormat(0,channels==2?NDSP_FORMAT_STEREO_PCM16:NDSP_FORMAT_MONO_PCM16);
  float mix[12]={0}; mix[0]=mix[1]=0.7f;
  ndspChnSetMix(0,mix);
  memset(&wave,0,sizeof(wave));
  wave.data_vaddr=audio;
  wave.nsamples=dsize/(2*channels);
  wave.looping=true;
  DSP_FlushDataCache(audio,dsize);
  ndspChnWaveBufAdd(0,&wave);
  ok=true;
}
void bgm_exit(void){
  if(ok){ndspChnWaveBufClear(0);ndspExit();ok=false;}
  if(audio){linearFree(audio);audio=NULL;}
}
