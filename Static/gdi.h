// The few GDI calls behind the game's 2D screens: "Loading..." and "Would you like to quit?".
//
// DA3.exe draws these with BitBlt on the front buffer, from bitmaps in its own resources, while
// no 3D is being rendered. So they are drawn over the last presented frame and shown at once.
// The credits on the cabin TV are copied into a texture with StretchBlt, through bitmaps from
// CreateDIBSection. Text drawing still does nothing.
//
// A bitmap handle is the address of a BITMAP record (type, width, height, pitch, planes and bits,
// pixels) followed by two fields of ours: top-down, and a mark for the ones DeleteObject frees.
enum {SCREEN_DC=0x5210,MEMORY_DC=0x5300,OLD_BITMAP=0x5202,PRIMARY_SURFACE=0x200};
enum {ROP_COPY=0xcc0020,ROP_BLACK=0x42};
static unsigned dc_used[32],dc_bitmap[32];   // memory DCs and the bitmap selected in each
static int screen_changed;

// Walks the resource tree: type, then name, then the first language.
static unsigned resource(unsigned base,unsigned type,unsigned id){
 unsigned root=base+rd32(base+rd32(base+60)+24+96+16),dir=root,ids[]={type,id};
 for(int level=0;level<3;level++){
  unsigned count=rd16(dir+12)+rd16(dir+14),entry=dir+16,i=0;
  if(level<2)while(i<count&&rd32(entry+8*i)!=ids[level])i++;
  if(i>=count)return 0;
  unsigned offset=rd32(entry+8*i+4);
  if((offset>>31)!=(level<2))return 0;
  dir=root+(offset&0x7fffffff);
 }
 return base+rd32(dir);
}
// Returns the same BITMAP record that CreateDIBSection makes. Kept, because the game reloads it each time.
static unsigned load_bitmap(unsigned module,unsigned id){
 static struct {unsigned id,bitmap;} cache[8];
 if(module!=0x400000||id>=65536)return 0;
 for(int i=0;i<8;i++){
  if(cache[i].id==id)return cache[i].bitmap;
  if(cache[i].id)continue;
  unsigned dib=resource(module,2,id);
  if(!dib||rd16(dib+14)!=24||rd32(dib+16)||(int)rd32(dib+8)<=0)return 0;
  unsigned w=rd32(dib+4),h=rd32(dib+8),bitmap[]={0,w,h,(w*3+3)&~3u,1|(24<<16),dib+rd32(dib),0,0};
  unsigned p=x86_alloc(32,16);memcpy(M+p,bitmap,32);
  cache[i].id=id;return cache[i].bitmap=p;
 }
 return 0;
}
static unsigned create_dc(void){
 for(int i=0;i<32;i++)if(!dc_used[i]){dc_used[i]=1;dc_bitmap[i]=OLD_BITMAP;return MEMORY_DC+i;}
 return 0;
}
static void delete_dc(unsigned dc){if(dc-MEMORY_DC<32)dc_used[dc-MEMORY_DC]=0;}
static unsigned select_object(unsigned dc,unsigned object){
 if(dc-MEMORY_DC>=32||(object!=OLD_BITMAP&&object<0x21000000))return OLD_BITMAP;
 unsigned old=dc_bitmap[dc-MEMORY_DC];dc_bitmap[dc-MEMORY_DC]=object;return old;
}
enum {DIB_MARK=0xd1b5ec71};
static unsigned create_dib(unsigned info,unsigned pixels_out){
 unsigned w=rd32(info+4),bits=rd16(info+14);int height=rd32(info+8);unsigned h=abs(height);
 if(w>8192||h>8192||bits>32||!h||!w)return 0;
 unsigned pitch=((w*bits+31)/32)*4,p=x86_alloc(pitch*h+32,16);
 unsigned rgb565=bits==16&&rd32(info+16)==3&&rd32(info+40)==0xf800;
 unsigned bitmap[]={0,w,h,pitch,1|(bits<<16),p+32,(height<0)|(rgb565<<1),DIB_MARK};
 memcpy(M+p,bitmap,32);if(pixels_out)wr32(pixels_out,p+32);
 return p;
}
static void delete_object(unsigned object){
 if(object<0x21000000||!(object<0xf0000000)||rd32(object+28)!=DIB_MARK)return;
 for(int i=0;i<32;i++)if(dc_used[i]&&dc_bitmap[i]==object)return; // GDI refuses this too
 wr32(object+28,0);x86_free(object);
}
static unsigned dc_target(unsigned dc){
 unsigned bitmap=dc-MEMORY_DC<32?dc_bitmap[dc-MEMORY_DC]:0;
 return bitmap>=0x20000000?bitmap:0;
}
static unsigned char*bitmap_pixel(unsigned bitmap,int x,int y){
 int h=rd32(bitmap+8);
 return M+rd32(bitmap+20)+((rd32(bitmap+24)&1)?y:h-1-y)*rd32(bitmap+12)+x*(rd32(bitmap+16)>>19);
}
// Colors are 0xRRGGBB, as in memory for 24 and 32 bits.
static unsigned get_color(unsigned bitmap,int x,int y){
 unsigned char*p=bitmap_pixel(bitmap,x,y);
 if(rd32(bitmap+16)>>16!=16)return p[0]|(p[1]<<8)|(p[2]<<16);
 unsigned v=p[0]|(p[1]<<8),b=v&31,g,r;
 if(rd32(bitmap+24)&2){g=(v>>5)&63;r=v>>11;g=(g<<2)|(g>>4);}else{g=(v>>5)&31;r=(v>>10)&31;g=(g<<3)|(g>>2);}
 return ((r<<3|r>>2)<<16)|(g<<8)|(b<<3|b>>2);
}
static void set_color(unsigned bitmap,int x,int y,unsigned color){
 unsigned char*p=bitmap_pixel(bitmap,x,y);unsigned bits=rd32(bitmap+16)>>16;
 if(bits==16){
  unsigned r=color>>19,g=(color>>8)&255,b=(color&255)>>3,v=(rd32(bitmap+24)&2)?(r<<11)|((g>>2)<<5)|b:(r<<10)|((g>>3)<<5)|b;
  p[0]=v;p[1]=v>>8;return;
 }
 p[0]=color;p[1]=color>>8;p[2]=color>>16;if(bits==32)p[3]=0;
}
static void stretch_blt(unsigned dc,int x,int y,int w,int h,unsigned from,int sx,int sy,int sw,int sh,unsigned rop){
 unsigned out=dc==SCREEN_DC?0:dc_target(dc),in=dc_target(from);
 if((dc!=SCREEN_DC&&!out)||(rop!=ROP_COPY&&rop!=ROP_BLACK)||w<=0||h<=0)return;
 if(rop==ROP_COPY&&(!in||rd32(in+16)>>16<16||sw<=0||sh<=0))return;
 if(out&&rd32(out+16)>>16<16)return;
 int limit_w=out?rd32(out+4):WIDTH,limit_h=out?rd32(out+8):HEIGHT;
 for(int j=0;j<h;j++)for(int i=0;i<w;i++){
  if((unsigned)(x+i)>=(unsigned)limit_w||(unsigned)(y+j)>=(unsigned)limit_h)continue;
  unsigned color=0;
  if(rop==ROP_COPY){
   int u=sx+(int)((long)i*sw/w),v=sy+(int)((long)j*sh/h);
   if((unsigned)u>=rd32(in+4)||(unsigned)v>=rd32(in+8))continue;
   color=get_color(in,u,v);
  }
  if(out)set_color(out,x+i,y+j,color);
  else shown[y+j][x+i]=0xff000000u|(color>>16)|(color&0xff00)|((color&255)<<16);
 }
 if(!out)screen_changed=1;
}
static void save_shown(const char*name,unsigned number){
 char path[64];snprintf(path,sizeof path,"work/static/%s-%u.ppm",name,number);
 FILE*f=fopen(path,"wb");if(!f)return;
 fprintf(f,"P6\n%d %d\n255\n",WIDTH,HEIGHT);
 for(int i=0;i<WIDTH*HEIGHT;i++)fwrite(&shown[0][i],1,3,f);
 fclose(f);
}
static void release_screen(void){
 static int count;
 if(!screen_changed)return;
 screen_changed=0;pointer_release();
 host_present_rgba(&shown[0][0],WIDTH,HEIGHT,WIDTH,4.f/3);
 fprintf(stderr,"[screen] %d after frame %u\n",++count,frames);
 if(host_headless())save_shown("screen",count);
}
