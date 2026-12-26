// Transforms, frame buffer and draw calls of the software Direct3D device.
#include "vec.h"
#include "pointer.h"
static simd_float4x4 transforms[4];
static unsigned viewport[11];
static simd_float4 project(unsigned addr){
 simd_float4 v={rdf32(addr),rdf32(addr+4),rdf32(addr+8),1};
 for(int i=1;i<=3;i++)v=simd_mul(transforms[i],v);
 return v;
}
static simd_float4 screen(simd_float4 v){
 float q=1.f/v.w;
 return (simd_float4){viewport[1]+viewport[3]*(1+v.x*q)*.5f,viewport[2]+viewport[4]*(1-v.y*q)*.5f,v.z*q,q};
}
static void transform_vertices(unsigned count,unsigned d,unsigned off){
 unsigned in=rd32(d+4),out=rd32(d+12),h=rd32(d+20),all=63,any=0;
 for(int i=0;i<count;i++,in+=rd32(d+8),out+=rd32(d+16)){
 simd_float4 v=project(in);
 unsigned flags=(v.x<-v.w)|((v.x>v.w)<<1)|((v.y>v.w)<<2)|((v.y<-v.w)<<3)|((v.z<0)<<4)|((v.z>v.w)<<5);
 all&=flags;any|=flags;
 if(h){wr32(h+i*16,flags);memcpy(M+h+i*16+4,&v,12);}
 if(out){simd_float4 p=screen(v);memcpy(M+out,&p,16);}
 }
 wr32(d+24,any);wr32(d+28,all);if(off)wr32(off,all);
}
#define WIDTH 640
#define HEIGHT 480
static float bounds[6];
static unsigned state[256],draws,triangles,frames,pixels;
static int cleared; // since the last presented frame
static float depth[HEIGHT][WIDTH];
static unsigned char rgb[HEIGHT][WIDTH][3];
#include "light.h"
// Flags as in IDirect3DViewport2::Clear: 1 fills with the background material, 2 resets the depth.
static void finish_triangles(void); // bands.h
static void clear_frame(unsigned flags,unsigned count,unsigned rects){
 finish_triangles();
 simd_float3 color=background?simd_clamp(vec3(DESC(background)+4),0.f,1.f)*255:0;
 int r[4]={0,0,WIDTH,HEIGHT};if(count==1&&rects)memcpy(r,M+rects,16);
 for(int i=0;i<4;i++){int limit=i&1?HEIGHT:WIDTH;r[i]=r[i]<0?0:r[i]>limit?limit:r[i];}
 for(int y=r[1];y<r[3];y++)for(int x=r[0];x<r[2];x++){
  if(flags&1)for(int i=0;i<3;i++)rgb[y][x][i]=color[i];
  if(flags&2)depth[y][x]=1.001;
 }
 cleared=1;
}
static uint32_t shown[HEIGHT][WIDTH]; // the last presented frame
extern unsigned sound_command(unsigned,const char*,int,float,int,int);
static void menu_pause(void); // menu.h
// How many refreshes of the screen each frame lasts at this rate, or 0 if they don't fit. Then a timer has to do, and now
// and then a frame shows twice or not at all. The Mac's kit can't tell, but its screens refresh often enough to hide that.
static int screen_fits(int rate){
#ifdef _WIN32
 double hz=host_refresh_hz();int n=(int)(hz/rate+.5);
 if(n>0&&fabs(hz/n-rate)<rate*.05)return n;
#endif
 return 0;
}
static void present(void){
 if(!draws)return;
 finish_triangles();
 for(int y=0;y<HEIGHT;y++)for(int x=0;x<WIDTH;x++){
 unsigned char*p=rgb[y][x];shown[y][x]=p[0]|(p[1]<<8)|(p[2]<<16)|0xff000000u;
 }
 int cap=getenv("DA3_FPS")?atoi(getenv("DA3_FPS")):0,refreshes=cap>0?screen_fits(cap):0;
 if(cap>0&&!refreshes){
  // From one due time to the next, so sleeping a little too long doesn't add up.
  static uint64_t due;uint64_t interval=1000000000ull/cap,now=host_ticks_ns();
  if(now<due)host_sleep_ns(due-now);
  due=(now>due+interval?now:due)+interval;
 }
 host_present_rgba(&shown[0][0],WIDTH,HEIGHT,WIDTH,4.f/3);
#ifdef _WIN32
 if(refreshes)host_wait_refreshes(refreshes);
#endif
 ++frames;if(frames==400&&getenv("DA3_SELFTEST")&&!strcmp(getenv("DA3_SELFTEST"),"late crash"))*(volatile int*)8=0;
 pointer_frame();sound_command(0,NULL,12,0,0,0);menu_pause();
 if(getenv("INPUT_TRACE")&&frames%10==0){extern void win32_cursor(int*,int*,uint32_t*);int x,y;unsigned b;win32_cursor(&x,&y,&b);fprintf(stderr,"[mouse] frame %u xy=%d,%d buttons=%x CK=%x\n",frames,x,y,b,rd32(0x100ed6d4));}
 if(getenv("INPUT_TRACE")&&frames%10==0)fprintf(stderr,"[input] %u W=%d up=%d events=%u code=%x value=%x stateW=%u stateUp=%u\n",frames,host_key_down(87),host_key_down(38),rd32(0x100ed7a0),rd32(0x100ed700),rd32(0x100ed704),M[0x100ed1d4+17],M[0x100ed1d4+200]);
 if(frames<=3||frames%60==0)fprintf(stderr,"[frame %u] %u draws %u triangles %u pixels viewport %ux%u\n",frames,draws,triangles,pixels,viewport[3],viewport[4]);
 if(host_headless()&&frames>=atoi(getenv("FRAMES")?getenv("FRAMES"):"10")){
 FILE*f=fopen("work/static/frame.ppm","wb");if(!f)x86_fatal("frame output");
 fprintf(f,"P6\n%d %d\n255\n",WIDTH,HEIGHT);fwrite(rgb,1,sizeof rgb,f);fclose(f);
 fprintf(stderr,"[snapshot] frame=%u draws=%u triangles=%u pixels=%u\n",frames,draws,triangles,pixels);exit(pixels?0:2);}
 draws=triangles=pixels=0;clear_frame(3,0,0);cleared=0;
}
#include "raster.h"
#include "bands.h"
// Each vertex of a draw call is transformed and lit once, however many triangles share it.
static Vertex cooked[65536];
static unsigned char is_cooked[65536];
static const Vertex*cook(unsigned base,unsigned index,unsigned type){
 Vertex*v=&cooked[index];
 if(is_cooked[index])return v;
 is_cooked[index]=1;
 unsigned p=base+index*32;
 v->uv=(simd_float4){rdf32(p+24),rdf32(p+28),0,1};
 if(type==1&&lighting.lit){
  simd_float4 at={rdf32(p),rdf32(p+4),rdf32(p+8),1};simd_float3 n=vec3(p+12);
  light_vertex(simd_mul(transforms[1],at).xyz,simd_mul(transforms[1],simd_make_float4(n,0)).xyz,&v->color,&v->specular);
 }else if(type==1){v->color=1;v->specular=0;}
 else{v->color=packed(rd32(p+16));v->specular=packed(rd32(p+20));}
 if(type==3)memcpy(&v->p,M+p,16);else v->p=project(p);
 return v;
}
static Vertex between(Vertex a,Vertex b,float t){
 return (Vertex){a.p+(b.p-a.p)*t,a.uv+(b.uv-a.uv)*t,a.color+(b.color-a.color)*t,a.specular+(b.specular-a.specular)*t};
}
static void geometry(X86*c,int indexed){
 if(!draws&&!cleared)clear_frame(3,0,0);
 draws++;
 unsigned count=indexed?ARG(6):ARG(4),indices=indexed?ARG(5):0;
 if(B<4||B>6||C<1||C>3||ARG(4)>65536)return;
 const Texture*t=state[RS_TEXTURE]?texture(state[RS_TEXTURE]):NULL;
 memset(is_cooked,0,ARG(4));
 if(C==1)prepare_lighting();
 for(unsigned i=2;i<count;i+=B==4?3:1){
  Vertex v[3];
  for(int j=0;j<3;j++){
   unsigned idx=B==6&&!j?0:i-2+j;
   if(B==5&&(i&1)&&j)idx=i-2+3-j; // every other triangle of a strip is wound the other way
   if(indexed)idx=rd16(indices+2*idx);
   if(idx>=ARG(4))x86_fatal("invalid vertex");
   v[j]=*cook(ARG(3),idx,C);
  }
  if(state[RS_SHADE]==1)for(int j=1;j<3;j++){v[j].color=v[0].color;v[j].specular=v[0].specular;}
  Vertex poly[4];int size=0;
  for(int a=0;a<3;a++){
   Vertex from=v[a],to=v[(a+1)%3];
   if(C==3||from.p.z>=0)poly[size++]=from;
   if(C!=3&&(from.p.z>=0)!=(to.p.z>=0))poly[size++]=between(from,to,from.p.z/(from.p.z-to.p.z));
  }
  for(int j=0;j<size;j++){
   if(C!=3)poly[j].p=screen(poly[j].p);
   simd_float4 s=poly[j].p;
   for(int k=0;k<3;k++){float limit=k==0?WIDTH:k==1?HEIGHT:1.f;float value=fminf(limit,fmaxf(0,s[k]));
    bounds[2*k]=fminf(bounds[2*k],value);bounds[2*k+1]=fmaxf(bounds[2*k+1],value);}
   poly[j].uv*=s.w;poly[j].color*=s.w;poly[j].specular*=s.w;
  }
  for(int j=2;j<size;j++)triangle(poly[0],poly[j-1],poly[j],t);
 }
}
