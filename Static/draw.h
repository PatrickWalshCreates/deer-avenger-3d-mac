#include "render.h"
// Headless DirectDraw/Direct3D discovery for tracing Virtools startup.
static void com(X86*c);
static unsigned object(const char*kind){
 static struct {const char* name;unsigned table;} cache[32];
 static unsigned used;
 unsigned p=x86_alloc(OBJECT_SIZE,4);wr32(p+OBJECT_VERSION,0);
 for(unsigned i=0;i<used;i++)if(!strcmp(kind,cache[i].name)){wr32(p,cache[i].table);return p;}
 if(used>=32)x86_fatal("vtable capacity");
 unsigned table=x86_alloc(256,4);wr32(p,table);cache[used].name=kind;cache[used++].table=table;
 for(int i=0;i<64;i++){
 char label[64];snprintf(label,sizeof label,"%s/%d",kind,i);
 wr32(table+i*4,x86_thunk(com,strdup(label)));
 }
 return p;
}
#include "surface.h"
#include "cheats.h"
#include "gdi.h"
static void create_draw(X86*c){wr32(B,object("Draw"));W(3,0);}
static void com(X86*c){
 const char*n=x86_current_thunk;
 if(!strncmp(n,"Draw2/",6)){if(!strcmp(n,"Draw2/21"))W(6,0);static char mapped[24];snprintf(mapped,sizeof mapped,"Draw/%s",n+6);n=mapped;}
 unsigned slot=atoi(strchr(n,'/')+1);
 if(slot==1)W(1,2);
 if(slot==2)W(1,0);
 if(slot==0){
 unsigned id=rd32(B);fprintf(stderr,"[IID] %08x\n",id);
 if(id==0xb3a6f3e0){wr32(C,object("Draw2"));W(3,0);}
 if(id==0x93281502){wr32(C,A);W(3,0);}
 if(id==0xda044e00){wr32(C,A);W(3,0);}
 if(id==0x6aae1ec1){wr32(C,object("D3D"));W(3,0);}
 wr32(C,0);W(3,0x80004002);
 }
 F("Draw/11"){if(B)wr32(B+4,1);W(3,0);}
 F("D3D/7"){wr32(C+4,0x84e63de0);W(3,0);}
 F("Draw/20")W(3,0);
 F("Draw/8"){
 unsigned p=x86_alloc(108,4),a[]={p,ARG(3)},cb=ARG(4);
 for(int bits=16;bits<=32;bits+=16)for(int width=640;width<=1024;width=width==640?800:1024+224*(width==1024)){
 memset(M+p,0,108);wr32(p,108);wr32(p+4,0x100e);wr32(p+8,width*3/4);wr32(p+12,width);wr32(p+16,width*bits/8);
 wr32(p+72,32);wr32(p+76,64);wr32(p+84,bits);
 wr32(p+88,bits==16?0xf800:0xff0000);wr32(p+92,bits==16?0x7e0:0xff00);wr32(p+96,bits==16?31:255);
 if(!x86_callback(c,cb,2,a))goto done;
 }
 done:x86_free(p);W(5,0);}
 F("Draw/12"){wr32(B+4,0x100e);wr32(B+8,768);wr32(B+12,1024);wr32(B+16,4096);wr32(B+72,32);wr32(B+76,64);wr32(B+84,32);wr32(B+88,0xff0000);wr32(B+92,0xff00);wr32(B+96,255);W(2,0);}
 F("Draw/21")W(4,0);
 F("Draw/19")W(1,0);
 F("Draw/6"){wr32(C,surface(B));W(4,0);}
 F("Surface/12"){wr32(C,surface(DESC(A)));W(3,0);}
 F("Surface/22"){memcpy(M+B,M+DESC(A),108);W(2,0);}
 F("D3D/8"){wr32(ARG(3),object("Device"));W(4,0);}
 F("Device/3"){
 if(B){unsigned size=rd32(B);memset(M+B,0,size);wr32(B,size);wr32(B+4,0x7ff);wr32(B+8,2);wr32(B+12,0x101f0);
 wr32(B+172,0xd00);wr32(B+176,0x400);wr32(B+184,65535);
 if(size>=204){wr32(B+188,1);wr32(B+192,1);wr32(B+196,2048);wr32(B+200,2048);}}
 W(3,0);}
 F("Device/9"){
 unsigned p=x86_alloc(108,4),a[]={p,C},cb=B;
 unsigned masks[][4]={{0xf800,0x7e0,31,0},{0x7c00,0x3e0,31,0x8000},{0xf00,0xf0,15,0xf000},{0xff0000,0xff00,255,0xff000000}};
 for(int i=0;i<4;i++){
 memset(M+p,0,108);wr32(p,108);wr32(p+4,0x1000);wr32(p+72,32);wr32(p+76,i?65:64);wr32(p+84,i==3?32:16);memcpy(M+p+88,masks[i],16);
 if(!x86_callback(c,cb,2,a))break;}
 x86_free(p);W(3,0);}
 F("Surface/25"){unsigned d=DESC(A);if(!rd32(d+36))wr32(d+36,x86_alloc(rd32(d+8)*rd32(d+16),16));wr32(A+OBJECT_VERSION,rd32(A+OBJECT_VERSION)+1);memcpy(M+C,M+d,108);W(5,0);}
 F("Surface/32"){wr32(A+OBJECT_VERSION,rd32(A+OBJECT_VERSION)+1);W(2,0);}
 F("Surface/3"){if(C>=0x21000000){wr32(C,A);W(3,0);}W(2,0);}
 F("Surface/24")W(1,0);
 F("Surface/27")W(1,0);
 F("Surface/28")W(2,0);
 F("Draw/4"){wr32(C,object("Clipper"));W(4,0);}
 F("Clipper/8")W(3,0);
 F("Draw/23"){if(C)wr32(C,128<<20);if(ARG(3))wr32(ARG(3),96<<20);W(4,0);}
 F("Surface/5"){if(C)blit(B,C,ARG(3),ARG(4));W(6,0);}
 F("Surface/11"){present();cheats_frame(c);W(3,0);}
 F("Surface/21"){wr32(B,32);wr32(B+4,64);wr32(B+12,16);wr32(B+16,0xf800);wr32(B+20,0x7e0);wr32(B+24,31);W(2,0);}
 F("D3D/6"){wr32(B,object("Viewport"));W(3,0);}
 F("D3D/5"){wr32(B,object("Material"));W(3,0);}
 F("Device/6")W(2,0);
 F("Device/7")W(2,0);
 F("Device/13")W(2,0);
 F("Device/23"){if(B<256)state[B]=C;W(3,0);}
 F("Viewport/17"){memcpy(viewport,M+B,44);W(2,0);}
 F("Viewport/6"){transform_vertices(B,C,ARG(4));W(5,0);}
 F("Viewport/5")W(2,0);
 F("Material/3"){memcpy(M+DESC(A),M+B,80);W(2,0);}
 F("Material/5"){wr32(C,A);W(3,0);}
 F("Device/26"){if(B<=3)memcpy(transforms+B,M+C,64);W(3,0);}
 F("Device/27"){if(B<1||B>3)W(3,0x80070057);memcpy(M+C,transforms+B,64);W(3,0);}
 F("Device/28"){if(B<1||B>3)W(3,0x80070057);simd_float4x4 t;memcpy(&t,M+C,64);transforms[B]=simd_mul(t,transforms[B]);W(3,0);}
 F("Device/22"){if(B>=256)W(3,0x80070057);wr32(C,state[B]);W(3,0);}
 F("Device/25"){if(B==1)material=C;if(B==2)ambient_light=C;W(3,0);}
 F("Device/10")W(1,0);
 F("Device/11")W(1,0);
 F("Viewport/9")W(2,0);
 F("Viewport/12"){clear_frame(ARG(3),B,C);W(4,0);}
 F("D3D/4"){wr32(B,object("Light"));W(3,0);}
 F("Light/4"){unsigned size=rd32(B);memset(M+DESC(A),0,80);memcpy(M+DESC(A),M+B,size<80?size:80);W(2,0);}
 F("Viewport/13"){add_light(B);W(2,0);}
 F("Device/32"){wr32(B+4,0);memcpy(M+B+8,bounds,24);W(2,0);}
 F("Device/31"){memcpy(bounds,M+B+8,24);W(2,0);}
 F("Surface/17"){wr32(B,rd32(DESC(A)+104)&PRIMARY_SURFACE?SCREEN_DC:0x5200);W(2,0);}
 F("Surface/26"){if(B==SCREEN_DC)release_screen();W(2,0);}
 F("Viewport/8"){background=B;W(2,0);}
 F("Device/29"){geometry(c,0);W(6,0);}
 F("Device/30"){geometry(c,1);W(8,0);}
 F("Device/5"){if(rd32(B)>=24)wr32(B+4,triangles);W(2,0);}
 F("Viewport/15"){unsigned next=next_light(B,ARG(3));wr32(C,next);W(4,next?0:0x887600ff);}
 F("Viewport/14"){delete_light(B);W(2,0);}
 F("Surface/29"){if((B&8)&&C)memcpy(M+DESC(A)+64,M+C,8);W(3,0);}
 F("Surface/30")W(3,0);
 x86_fatal("unimplemented %s",n);
}
