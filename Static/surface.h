#define DESC(p) ((p)+260)
static unsigned surface(unsigned src){
 unsigned s=object("Surface"),d=DESC(s);
 memset(M+d,0,108);if(src)memcpy(M+d,M+src,108);
 unsigned w=rd32(d+12),h=rd32(d+8);
 if(!(rd32(d+4)&6)||!w||!h){w=640;h=480;}
 if(w>4096||h>4096)x86_fatal("bad surface size");
 if(!(rd32(d+4)&4096)||!rd32(d+84)){
 wr32(d+72,32);wr32(d+76,64);wr32(d+84,16);wr32(d+88,0xf800);wr32(d+92,0x7e0);wr32(d+96,31);wr32(d+100,0);}
 wr32(d,108);wr32(d+4,rd32(d+4)|0x180e);wr32(d+12,w);wr32(d+8,h);
 unsigned pitch=((w*rd32(d+84)+31)/32)*4;
 wr32(d+16,pitch);wr32(d+36,0);return s;
}
// The cursor and menu artwork are DirectDraw blits after EndScene.
static void blit(unsigned dest,unsigned src,unsigned rect,unsigned flags){
 unsigned d=DESC(src),base=rd32(d+36),w=rd32(d+12),h=rd32(d+8),bytes=rd32(d+84)/8;
 if(!draws||!base||!w||!h||(bytes!=2&&bytes!=4))return;
 int target[]={0,0,WIDTH,HEIGHT},source[]={0,0,w,h};
 if(dest)memcpy(target,M+dest,16);
 pointer_blit(target,flags);
 if(rect)memcpy(source,M+rect,16);
 if(target[2]<=target[0]||target[3]<=target[1])return;
 int tw=target[2]-target[0],th=target[3]-target[1];
 for(int y=target[1]<0?0:target[1];y<target[3]&&y<HEIGHT;y++){
 int sy=source[1]+(y-target[1])*(source[3]-source[1])/th;
 if((unsigned)sy>=h)continue;
 for(int x=target[0]<0?0:target[0];x<target[2]&&x<WIDTH;x++){
 int sx=source[0]+(x-target[0])*(source[2]-source[0])/tw;
 if((unsigned)sx>=w)continue;
 unsigned ptr=base+sy*rd32(d+16)+sx*bytes,col=bytes==2?rd16(ptr):rd32(ptr);
 if((flags&0x8000)&&col>=rd32(d+64)&&col<=rd32(d+68))continue;
 for(int k=0;k<3;k++)rgb[y][x][k]=channel(col,rd32(d+88+k*4));
 }
 }
}
