// The game's sounds on Windows: every WAV is decoded once, mixed here and played through SDL. audio.m does the same
// with AVFoundation on macOS; the commands are the same.
#include <math.h>
#include <stdatomic.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// From SDL3's headers, which are not in the kit.
typedef struct {int format,channels,freq;} SDL_AudioSpec;
typedef struct SDL_AudioStream SDL_AudioStream;
typedef struct SDL_Mutex SDL_Mutex;
enum {SDL_AUDIO_F32=0x8120};
#define SDL_AUDIO_DEFAULT_PLAYBACK 0xffffffffu
extern bool SDL_LoadWAV(const char*,SDL_AudioSpec*,uint8_t**,uint32_t*);
extern bool SDL_ConvertAudioSamples(const SDL_AudioSpec*,const uint8_t*,int,const SDL_AudioSpec*,uint8_t**,int*);
extern SDL_AudioStream*SDL_OpenAudioDeviceStream(uint32_t,const SDL_AudioSpec*,void(*)(void*,SDL_AudioStream*,int,int),void*);
extern bool SDL_ResumeAudioStreamDevice(SDL_AudioStream*),SDL_PutAudioStreamData(SDL_AudioStream*,const void*,int);
extern SDL_Mutex*SDL_CreateMutex(void);
extern void SDL_LockMutex(SDL_Mutex*),SDL_UnlockMutex(SDL_Mutex*),SDL_free(void*);
extern const char*SDL_GetError(void);
extern uint64_t SDL_GetTicksNS(void);

enum {RATE=44100,EFFECTS=32,KEPT=48u<<20};      // KEPT: bytes of decoded sound to hold on to
typedef struct Sound {struct Sound*next;char*path;float*samples;uint32_t frames;int users;uint64_t used;} Sound; // stereo
typedef struct {Sound*sound;double at;float gain,pan,rate;bool on,loop;} Player;
typedef struct Voice {struct Voice*next;unsigned object;Player player;bool paused,loop;double end;} Voice;

static _Atomic float master=1; // the F1 menu's volume; it may change on another thread
void sound_volume(float v){master=v;}
static SDL_Mutex*lock;              // the lists below are the game thread's; the mixer reads the players
static Sound*sounds;static Voice*voices;
static Player effects[EFFECTS];static unsigned next_effect;

static void drop(Player*p){if(p->sound)p->sound->users--;p->sound=NULL;p->on=false;}
static void trim(void){
 for(;;){
  uint64_t bytes=0;Sound**oldest=NULL;
  for(Sound**s=&sounds;*s;s=&(*s)->next){bytes+=(*s)->frames*8ull;if(!(*s)->users&&(!oldest||(*s)->used<(*oldest)->used))oldest=s;}
  if(bytes<=KEPT||!oldest)return;
  Sound*gone=*oldest;*oldest=gone->next;SDL_free(gone->samples);free(gone->path);free(gone);
 }
}
static Sound*load(const char*path){
 static uint64_t turn;
 for(Sound*s=sounds;s;s=s->next)if(!strcmp(s->path,path)){s->used=++turn;return s;}
 SDL_AudioSpec from,to={SDL_AUDIO_F32,2,RATE};uint8_t*raw=NULL,*made=NULL;uint32_t size=0;int length=0;
 bool ok=SDL_LoadWAV(path,&from,&raw,&size)&&SDL_ConvertAudioSamples(&from,raw,size,&to,&made,&length);
 SDL_free(raw);
 if(!ok){fprintf(stderr,"[sound error] %s %s\n",path,SDL_GetError());return NULL;}
 Sound*s=calloc(1,sizeof*s);*s=(Sound){sounds,strdup(path),(float*)made,length/8,0,++turn};
 return sounds=s;
}

static void mix(Player*p,float*out,int frames,float volume){
 const Sound*s=p->sound;if(!p->on||!s||!s->frames)return;
 // As DirectSound pans: the far side gets quieter, the near side stays.
 float left=p->gain*volume*(p->pan>0?1-p->pan:1),right=p->gain*volume*(p->pan<0?1+p->pan:1);
 for(int i=0;i<frames;i++){
  uint32_t a=(uint32_t)p->at,b=a+1<s->frames?a+1:p->loop?0:a;float t=(float)(p->at-a);
  out[2*i]+=left*(s->samples[2*a]+(s->samples[2*b]-s->samples[2*a])*t);
  out[2*i+1]+=right*(s->samples[2*a+1]+(s->samples[2*b+1]-s->samples[2*a+1])*t);
  p->at+=p->rate;
  if(p->at>=s->frames){if(!p->loop){p->on=false;return;}p->at=fmod(p->at,s->frames);}
 }
}
static void fill(void*user,SDL_AudioStream*stream,int needed,int total){
 static float block[512*2];
 while(needed>0){
  int frames=needed/8+1;if(frames>512)frames=512;
  memset(block,0,sizeof block);
  SDL_LockMutex(lock);float volume=master;
  for(Voice*v=voices;v;v=v->next)if(!v->paused)mix(&v->player,block,frames,volume);
  for(int i=0;i<EFFECTS;i++)mix(&effects[i],block,frames,volume);
  SDL_UnlockMutex(lock);
  for(int i=0;i<frames*2;i++)block[i]=fminf(1,fmaxf(-1,block[i]));
  SDL_PutAudioStreamData(stream,block,frames*8);needed-=frames*8;
 }
}
static void open_device(void){
 static bool tried;if(tried)return;
 tried=true;
 SDL_AudioSpec spec={SDL_AUDIO_F32,2,RATE};
 SDL_AudioStream*stream=SDL_OpenAudioDeviceStream(SDL_AUDIO_DEFAULT_PLAYBACK,&spec,fill,NULL);
 if(!stream||!SDL_ResumeAudioStreamDevice(stream))fprintf(stderr,"[sound error] no sound device: %s\n",SDL_GetError());
}

static double length_of(const Voice*v){return v->player.sound?v->player.sound->frames/(double)RATE/v->player.rate:0;}
static unsigned command(unsigned object,const char*path,int op,float v,int loop,int silent){
 if(op==12)return 0; // the mixer reads the volume itself
 if(!op){
  while(voices){Voice*v=voices;voices=v->next;drop(&v->player);free(v);}
  for(int i=0;i<EFFECTS;i++)drop(&effects[i]);
  return 0;
 }
 Voice*voice=voices;while(voice&&voice->object!=object)voice=voice->next;
 if(!voice){voice=calloc(1,sizeof*voice);*voice=(Voice){.next=voices,.object=object,.player={.gain=1,.rate=1}};voices=voice;}
 Player*p=&voice->player;double now=SDL_GetTicksNS()/1e9;
 if(!isfinite(v))v=0;
 switch(op){
 case 1:case 2:{
  Sound*s=load(path);if(!s)break;
  s->users++;
  if(op==1){
   drop(p);p->sound=s;p->at=0;p->loop=voice->loop=loop;p->on=!silent;voice->paused=false;voice->end=SDL_GetTicksNS()/1e9+length_of(voice);
  }else if(!silent){ // one more over whatever plays
   int slot=-1;for(int i=0;i<EFFECTS;i++)if(!effects[i].on){slot=i;break;}
   if(slot<0)slot=next_effect++%EFFECTS;
   drop(&effects[slot]);effects[slot]=(Player){s,0,p->gain,p->pan,p->rate,true,false};
  }else s->users--;
  trim();break;
 }
 case 3:voice->paused=true;break;
 case 4:voice->paused=false;break;
 case 5:drop(p);voice->paused=false;break;
 case 11:
  // Turning looping off lets the current pass finish.
  if(voice->loop&&!loop&&p->sound){double length=length_of(voice);if(length>0&&now>voice->end)voice->end+=ceil((now-voice->end)/length)*length;}
  voice->loop=p->loop=loop;break;
 case 6:return p->sound&&!voice->paused&&(silent?(voice->loop||now<voice->end):p->on);
 case 7:return voice->paused;
 case 8:p->gain=fminf(1,fmaxf(0,v));break;
 case 9:p->pan=fminf(1,fmaxf(-1,v));break;
 case 10:p->rate=fminf(2,fmaxf(.5f,v));break;
 }
 return 0;
}
unsigned sound_command(unsigned object,const char*path,int op,float v,int loop,int silent){
 if(!lock)lock=SDL_CreateMutex();
 if(!silent&&(op==1||op==2))open_device();
 SDL_LockMutex(lock);unsigned result=command(object,path,op,v,loop,silent);SDL_UnlockMutex(lock);
 return result;
}
