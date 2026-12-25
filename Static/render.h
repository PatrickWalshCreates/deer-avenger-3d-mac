#include <simd/simd.h>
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
static float diffuse[4];
static unsigned state[256],draws,triangles,frames,pixels;
static float depth[HEIGHT][WIDTH];
static unsigned char rgb[HEIGHT][WIDTH][3];
static void clear_frame(void){
 memset(rgb,0,sizeof rgb);
 for(int y=0;y<HEIGHT;y++)for(int x=0;x<WIDTH;x++)depth[y][x]=1.001;
}
static uint32_t shown[HEIGHT][WIDTH]; // the last presented frame
static void present(void){
 if(!draws)return;
 for(int y=0;y<HEIGHT;y++)for(int x=0;x<WIDTH;x++){
 unsigned char*p=rgb[y][x];shown[y][x]=p[0]|(p[1]<<8)|(p[2]<<16)|0xff000000u;
 }
 static uint64_t previous;
 const char *cap=getenv("DA3_FPS");
 if(cap&&atoi(cap)>0){
 uint64_t interval=1000000000ull/atoi(cap),now=host_ticks_ns();
 if(previous&&now-previous<interval)host_sleep_ns(interval-(now-previous));
 previous=host_ticks_ns();
 }
 host_present_rgba(&shown[0][0],WIDTH,HEIGHT,WIDTH,4.f/3);
 ++frames;pointer_frame();
 if(getenv("INPUT_TRACE")&&frames%10==0){extern void win32_cursor(int*,int*,uint32_t*);int x,y;unsigned b;win32_cursor(&x,&y,&b);fprintf(stderr,"[mouse] frame %u xy=%d,%d buttons=%x CK=%x\n",frames,x,y,b,rd32(0x100ed6d4));}
 if(getenv("INPUT_TRACE")&&frames%10==0)fprintf(stderr,"[input] %u W=%d up=%d events=%u code=%x value=%x stateW=%u stateUp=%u\n",frames,host_key_down(87),host_key_down(38),rd32(0x100ed7a0),rd32(0x100ed700),rd32(0x100ed704),M[0x100ed1d4+17],M[0x100ed1d4+200]);
 if(frames<=3||frames%60==0)fprintf(stderr,"[frame %u] %u draws %u triangles %u pixels viewport %ux%u\n",frames,draws,triangles,pixels,viewport[3],viewport[4]);
 if(host_headless()&&frames>=atoi(getenv("FRAMES")?getenv("FRAMES"):"10")){
 FILE*f=fopen("work/static/frame.ppm","wb");if(!f)x86_fatal("frame output");
 fprintf(f,"P6\n%d %d\n255\n",WIDTH,HEIGHT);fwrite(rgb,1,sizeof rgb,f);fclose(f);
 fprintf(stderr,"[snapshot] frame=%u draws=%u triangles=%u pixels=%u\n",frames,draws,triangles,pixels);exit(pixels?0:2);}
 draws=triangles=pixels=0;clear_frame();
}
typedef struct {simd_float4 p;float u,v;} Vertex;
static Vertex vertex(unsigned addr,unsigned type){
 simd_float4 p;
 if(type==3)memcpy(&p,M+addr,16);else p=project(addr);
 return (Vertex){p,rdf32(addr+24),rdf32(addr+28)};
}
static unsigned channel(unsigned pixel,unsigned mask){
 if(!mask)return 255;
 unsigned shift=__builtin_ctz(mask);
 return ((pixel&mask)>>shift)*255/(mask>>shift);
}
static void triangle(Vertex a,Vertex b,Vertex c){
 triangles++;
 if(a.p.w<=0||b.p.w<=0||c.p.w<=0)return;
 simd_float4 ab=b.p-a.p,ac=c.p-a.p;
 float area=ab.x*ac.y-ac.x*ab.y;
 if(!isfinite(area)||fabsf(area)<1e-5f)return;
 int left=fmaxf(0,fminf(WIDTH,fminf(a.p.x,fminf(b.p.x,c.p.x))));
 int top=fmaxf(0,fminf(HEIGHT,fminf(a.p.y,fminf(b.p.y,c.p.y))));
 float right=fminf(WIDTH,fmaxf(a.p.x,fmaxf(b.p.x,c.p.x)));
 float bottom=fminf(HEIGHT,fmaxf(a.p.y,fmaxf(b.p.y,c.p.y)));
 unsigned d=state[1]+260,tex=state[1]?rd32(d+36):0;
 for(int y=top;y<bottom;y++)for(int x=left;x<right;x++){
 float dx=x+.5f-a.p.x,dy=y+.5f-a.p.y;
 float j=(dx*ac.y-dy*ac.x)/area,k=(dy*ab.x-dx*ab.y)/area,i=1-j-k;
 if(i<0||j<0||k<0)continue;
 float z=a.p.z+ab.z*j+ac.z*k;
 if(z<0||z>1||(state[7]&&z>depth[y][x]))continue;
 unsigned char*dst=rgb[y][x];
 if(tex){
 float w=i*a.p.w+j*b.p.w+k*c.p.w;
 float u=(a.u*i+b.u*j+c.u*k)/w,v=(a.v*i+b.v*j+c.v*k)/w;
 if(!isfinite(u)||!isfinite(v))continue;
 unsigned tx=(u-floorf(u))*rd32(d+12),ty=(v-floorf(v))*rd32(d+8);
 unsigned bytes=rd32(d+84)/8,ptr=tex+ty*rd32(d+16)+tx*bytes;
 unsigned col=bytes==4?rd32(ptr):rd16(ptr),alpha=channel(col,rd32(d+100));
 if(state[41]&&col>=rd32(d+64)&&col<=rd32(d+68))continue;
 if(alpha<128)continue;
 for(int ch=0;ch<3;ch++)dst[ch]=channel(col,rd32(d+88+4*ch));
 }else{float a=state[27]?diffuse[3]:1;if(a<=0)continue;for(int ch=0;ch<3;ch++)dst[ch]=(1-a)*dst[ch]+a*255*diffuse[ch];}
 if(state[7]&&state[14])depth[y][x]=z;pixels++;
 }
}
static void geometry(X86*c,int indexed){
 if(!draws)clear_frame();
 draws++;
 unsigned count=indexed?ARG(6):ARG(4),indices=indexed?ARG(5):0;
 if(B<4||B>6)return;
 for(unsigned i=2;i<count;i+=B==4?3:1){
 Vertex v[3];
 for(int j=0;j<3;j++){
 unsigned idx=B==6&&!j?0:i-2+j;
 if(indexed)idx=rd16(indices+2*idx);
 if(idx>=ARG(4))x86_fatal("invalid vertex");
 v[j]=vertex(ARG(3)+idx*32,C);
 }
 Vertex poly[4];int size=0;
 for(int a=0;a<3;a++){
 Vertex from=v[a],to=v[(a+1)%3];
 if(C==3||from.p.z>=0)poly[size++]=from;
 if(C!=3&&(from.p.z>=0)!=(to.p.z>=0)){
 float t=from.p.z/(from.p.z-to.p.z);
 poly[size++]=(Vertex){from.p+(to.p-from.p)*t,from.u+t*(to.u-from.u),from.v+t*(to.v-from.v)};
 }
 }
 for(int j=0;j<size;j++){
 if(C!=3)poly[j].p=screen(poly[j].p);
 simd_float4 s=poly[j].p;
 for(int k=0;k<3;k++){float limit=k==0?WIDTH:k==1?HEIGHT:1.f;float value=fminf(limit,fmaxf(0,s[k]));
 bounds[2*k]=fminf(bounds[2*k],value);bounds[2*k+1]=fmaxf(bounds[2*k+1],value);}
 poly[j].u*=poly[j].p.w;poly[j].v*=poly[j].p.w;
 }
 for(int j=2;j<size;j++)triangle(poly[0],poly[j-1],poly[j]);
 }
}
