// CKWaveSound calls are routed to macOS when the legacy A3D provider is absent.
extern unsigned sound_command(unsigned object,const char *path,int op,float value,int loop,int silent);
static unsigned wave(X86*c,int op,float v){
 unsigned obj=c->r[ECX],name=rd32(obj+0x4c);
 char path[1200]="";
 if(op==1||op==2){
 if(!name||!win32_host_path(gstr(name),path,sizeof path))return 0;
 if(getenv("SOUND_TRACE"))fprintf(stderr,"[wave] %u play %x %s loop=%d\n",frames,obj,gstr(name),!!(rd32(obj+0x48)&8));
 }
 return sound_command(obj,path,op,v,!!(rd32(obj+0x48)&8),host_headless()||(getenv("NFSPC_MUTE")&&atoi(getenv("NFSPC_MUTE"))));
}
void f_10065000(X86*c){wave(c,1,rdf32(c->r[ESP]+4));W(1,0);}
void f_10064680(X86*c){wave(c,2,0);W(4,0);}
void f_100649e0(X86*c){wave(c,3,0);W(0,0);}
void f_10064a80(X86*c){wave(c,4,0);W(0,0);}
void f_10065250(X86*c){wave(c,5,rdf32(c->r[ESP]+4));W(1,0);}
// SetLoopMode. The original calls the sound's DirectSound-style buffer whenever IsPlaying says
// yes. Our sounds have no buffer, so changing the season twice quickly crashed the game.
void f_10064eb0(X86*c){
 unsigned flags=c->r[ECX]+0x48;
 wr32(flags,A?rd32(flags)|8:rd32(flags)&~8u);
 wave(c,11,0);W(1,0);
}
void f_100653a0(X86*c){W(0,wave(c,6,0));}
void f_100653c0(X86*c){W(0,wave(c,7,0));}
void f_100659b0(X86*c){wave(c,8,rdf32(c->r[ESP]+4));W(1,0);}
void f_10065a00(X86*c){wave(c,9,rdf32(c->r[ESP]+4));W(1,0);}
void f_10064fb0(X86*c){wave(c,10,rdf32(c->r[ESP]+4));W(1,0);}
extern void f_100a1d90(X86*);
static void clear_audio(X86*c){sound_command(0,NULL,0,0,0,1);f_100a1d90(c);}
