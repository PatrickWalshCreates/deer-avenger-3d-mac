#include "win32.h"
#include "../glide/glide.h"
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/stat.h>
typedef struct {unsigned base,size; const char *file;unsigned entry,attached;} Module;
typedef struct {unsigned slot,target; const char *name;} Import;
#include "images.h"
#ifndef GAME_TITLE // the public launcher's build sets its own (see Launcher/build_game.py)
#define GAME_TITLE "Deer Avenger 3D Recompiled"
#endif
extern unsigned win32_image_base;
extern uint32_t win32_main_tib(uint32_t);
extern void win32_set_command_line(const char *);
uint32_t win32_module_handle(const char *s){
 const char *p=strrchr(s,'\\');s=p?p+1:s;
 for(Module*m=modules;m->file;m++)if(!strcasecmp(s,m->file)||(!strchr(s,'.')&&strlen(s)+4==strlen(m->file)&&!strncasecmp(s,m->file,strlen(s))))return m->base;
 return 0;
}
uint32_t win32_module_proc(uint32_t b,uint32_t n){
 unsigned e=rd32(b+rd32(b+60)+120);if(!e)return 0;e+=b;
 unsigned i=n-rd32(e+16);
 if(n>=65536){
  for(i=0;i<rd32(e+24);i++)if(!strcmp(gstr(n),gstr(b+rd32(b+rd32(e+32)+i*4))))break;
  if(i>=rd32(e+24))return 0;
  i=rd16(b+rd32(e+36)+i*2);
 }
 return i<rd32(e+20)?b+rd32(b+rd32(e+28)+i*4):0;
}
void win32_module_attach(X86*c,unsigned b){
 for(Module*m=modules+1;m->file;m++)if(m->base==b&&!m->attached&&m->entry){
  m->attached=1;unsigned args[]={b,1,0};
  fprintf(stderr,"[attach] %s %08x\n",m->file,m->entry);
  unsigned ok=x86_callback(c,m->entry,3,args);
  fprintf(stderr,"[attached] %s -> %u\n",m->file,ok);
  if(!ok)x86_fatal("DLL initialization failed");
 }
}
#include "../host/host.h"
#include <mach-o/dyld.h>
#include "services.h"
#include "hooks.h"
#include "audio.h"
#include "crash.h"
#include "video.h"
#include "menu.h"
#include "selftest.h"
static int game_main(void*arg){
 host_set_mode(640,480,16);crash_stack();
 x86_lock();X86*c=win32_main_ctx=x86_new_context();x86_fs_base=win32_main_tib(c->r[ESP]+64);
 const char *deps[]={"VxMath.dll","imgutils.dll","CK2.dll","binkw32.dll","SMACKW32.DLL",NULL};
 for(int i=0;deps[i];i++)win32_module_attach(c,win32_module_handle(deps[i]));
 const char*test=getenv("DA3_SELFTEST");
 if(test&&!strcmp(test,"calls"))_exit(selftest(c));
 if(test&&!strcmp(test,"crash"))x86_fatal("crash message test");
 fprintf(stderr,"[entry] %08x\n",x86_entry);
 unsigned rc=x86_callback(c,x86_entry,0,NULL);fprintf(stderr,"[returned] %u\n",rc);x86_unlock();return rc;
}

int main(void){
 char path[4096],resolved[4096];uint32_t len=sizeof path;
 if(_NSGetExecutablePath(path,&len)||!realpath(path,resolved))return 2;
 char *bundle=strstr(resolved,".app/Contents/MacOS/");
 const char *title=GAME_TITLE;
 char resources[4096]=".";
 if(bundle){
  if(!getenv("NFSPC_HEADLESS")){
   char launcher[4096];snprintf(launcher,sizeof launcher,"%.*s/DeerAvenger",(int)(strrchr(resolved,'/')-resolved),resolved);
   if(getenv("DA3_LAUNCHER"))strlcpy(launcher,getenv("DA3_LAUNCHER"),sizeof launcher); // the public launcher
   crash_install(launcher);
  }
  strcpy(bundle,".app/Contents/Resources");
  if(strlcpy(resources,resolved,sizeof resources)>=sizeof resources)return 2;
  if(host_init(title)!=0)return 2;
  if(strlcpy(win32_save_dir,host_dir("save"),1024)>=1024)return 2;
  if(snprintf(win32_game_dir,1024,"%s/disc",resources)>=1024)return 2;
 }else{
  if(!realpath("work/native-disc",win32_game_dir)||!realpath("work/static/save",win32_save_dir))return 2;
 }
 if(getenv("NFSPC_HEADLESS"))alarm(getenv("LONG_TEST")?300:75);
 x86_mem_init();
 if(x86_alloc(0x1000000,4096)!=0x20000000)x86_fatal("module range unavailable");
 win32_image_base=0x400000;
 win32_init_kernel32();win32_init_user32();win32_init_ddraw();win32_init_dsound();win32_init_winmm();win32_init_stubs();win32_init_more();win32_init_dinput();glide_init();
 for(Module*m=modules;m->file;m++){
  char path[4096];snprintf(path,sizeof path,"%s/%s/%s.img",resources,bundle?"images":"work/static",m->file);
  FILE*f=fopen(path,"rb");if(!f||fread(M+m->base,1,m->size,f)!=m->size)x86_fatal("bad module %s",m->file);fclose(f);
 }
 setup();
 for(Import*i=imports;i->slot;i++)wr32(i->slot,i->target?i->target:resolve(i->name));
 for(Import*i=imports;i->slot;i++)if(i->target==0x100a1d90)wr32(i->slot,x86_thunk(clear_audio,"DA3!Clear"));
 if(getenv("INPUT_TRACE"))for(Import*i=imports;i->slot;i++)if(i->target==0x100596e0)wr32(i->slot,x86_thunk(trace_pick,"DA3!Pick"));
 video_setup();menu_imports();
 win32_set_cwd("C:\\CDDATA");win32_set_command_line("DA3.exe");
 menu_setup();
 x86_trace_thunks=getenv("TRACE")!=NULL;
 return host_run(game_main,NULL,title);
}
