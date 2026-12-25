// Output side of the original Bink player. The disc's binkw32.dll does the decoding, timing and
// sound. It would open a DirectDraw surface or a window for the picture; these replacements give
// it a plain 32-bit buffer and show that in the game's window.
//
// BINKBUFFER starts with width, height, window width, window height, surface type, buffer, pitch.
enum {BINK_SURFACE_32=3,MAX_VIDEO=2048};
static int video_x,video_y;
// Esc skips a video, but DA3.exe's window procedure also takes it as the pause key and would ask
// "Would you like to quit?" right after. Keep the pause flag as it was before the video.
enum {PAUSE_FLAG=0x4170c0};
static unsigned paused_before;
void f_142055b0(X86*c){RET(c,2,0);}                              // BinkBufferSetDirectDraw(draw,primary)
void f_14205f70(X86*c){                                          // BinkBufferOpen(window,width,height,flags)
 unsigned w=B,h=C;if(!w||!h||w>MAX_VIDEO||h>MAX_VIDEO){RET(c,4,0);return;}
 unsigned p=x86_alloc(128,16),pixels=x86_alloc(w*h*4,16),fields[]={w,h,w,h,BINK_SURFACE_32,pixels,w*4};
 memset(M+p,0,128);memset(M+pixels,0,w*h*4);memcpy(M+p,fields,sizeof fields);
 paused_before=rd32(PAUSE_FLAG);
 video_x=(WIDTH-(int)w)/2;video_y=(HEIGHT-(int)h)/2;
 for(int i=0;i<WIDTH*HEIGHT;i++)shown[0][i]=0xff000000u;
 RET(c,4,p);
}
void f_14207040(X86*c){unsigned p=A;wr32(PAUSE_FLAG,paused_before);if(p){x86_free(rd32(p+20));x86_free(p);}RET(c,1,0);} // BinkBufferClose
void f_14205d80(X86*c){video_x=(int)B;video_y=(int)C;RET(c,3,1);} // BinkBufferSetOffset(buffer,x,y)
void f_14207100(X86*c){RET(c,1,1);}                              // BinkBufferLock
void f_14207230(X86*c){RET(c,1,1);}                              // BinkBufferUnlock
void f_142072a0(X86*c){                                          // BinkBufferBlit(buffer,rects,count)
 int w=rd32(A),h=rd32(A+4);unsigned pixels=rd32(A+20),pitch=rd32(A+24);
 for(int y=0;y<h;y++)for(int x=0;x<w;x++){
  int sx=x+video_x,sy=y+video_y;if((unsigned)sx>=WIDTH||(unsigned)sy>=HEIGHT)continue;
  unsigned char*p=M+pixels+y*pitch+x*4;shown[sy][sx]=p[2]|(p[1]<<8)|(p[0]<<16)|0xff000000u;
 }
 static unsigned count;count++;
 host_present_rgba(&shown[0][0],WIDTH,HEIGHT,WIDTH,4.f/3);
 if(host_headless()&&getenv("DA3_VIDEO")&&count%atoi(getenv("DA3_VIDEO"))==0)save_shown("video",count);
 RET(c,3,0);
}

// The scripted tests count presented frames, so headless runs skip the videos unless DA3_VIDEO=n,
// which also saves every nth picture as work/static/video-*.ppm.
static unsigned bink_open,bink_wait;
static void video_open(X86*c){
 unsigned args[]={A,B},p=0;
 if(!host_headless()||getenv("DA3_VIDEO"))p=x86_callback(c,bink_open,2,args);
 if(p)fprintf(stderr,"[video] %s %ux%u, %u frames\n",S(0),rd32(p),rd32(p+4),rd32(p+8));
 else fprintf(stderr,"[video skipped] %s\n",S(0));
 RET(c,2,p);
}
// The game polls this in a tight loop until the next picture is due.
static void video_wait(X86*c){
 unsigned bink=A,early=x86_callback(c,bink_wait,1,&bink);
 if(early){unsigned ms=1;x86_callback(c,win32_import("kernel32.dll!Sleep"),1,&ms);}
 RET(c,1,early);
}
static void video_setup(void){
 for(Import*i=imports;i->slot;i++){
  if(!strcmp(i->name,"binkw32.dll!_BinkOpen@8")){bink_open=i->target;wr32(i->slot,x86_thunk(video_open,"DA3!BinkOpen"));}
  if(!strcmp(i->name,"binkw32.dll!_BinkWait@4")){bink_wait=i->target;wr32(i->slot,x86_thunk(video_wait,"DA3!BinkWait"));}
 }
}
