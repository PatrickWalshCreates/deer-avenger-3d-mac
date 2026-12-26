// The few GDI calls behind the game's 2D screens: "Loading..." and "Would you like to quit?".
//
// DA3.exe draws these with BitBlt on the front buffer, from bitmaps in its own resources, while
// no 3D is being rendered. So they are drawn over the last presented frame and shown at once.
// The credits on the cabin TV are copied into a texture with StretchBlt, through bitmaps from
// CreateDIBSection. Text comes from the engine's text sprites: the frame rate (F key) and the
// messages of the weapons and hunts. It is drawn into the bitmap selected in the DC.
//
// A bitmap handle is the address of a BITMAP record (type, width, height, pitch, planes and bits,
// pixels) followed by two fields of ours: top-down, and a mark for the ones DeleteObject frees.
enum {SCREEN_DC=0x5210,MEMORY_DC=0x5300,OLD_BITMAP=0x5202,PRIMARY_SURFACE=0x200};
enum {ROP_COPY=0xcc0020,ROP_BLACK=0x42};
static unsigned dc_used[32],dc_bitmap[32];   // memory DCs and the bitmap selected in each
static struct {unsigned font,color,back,mode;} dc_text[32];
enum {FONT=0x5400,DEFAULT_FONT=0x5203,BRUSH=0x1000000,BLACK_BRUSH=0x5204,BK_OPAQUE=2};
static struct {int used;TextFont font;} fonts[64];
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
 for(int i=0;i<32;i++)if(!dc_used[i]){dc_used[i]=1;dc_bitmap[i]=OLD_BITMAP;dc_text[i]=(typeof(dc_text[i])){DEFAULT_FONT,0,0xffffff,BK_OPAQUE};return MEMORY_DC+i;}
 return 0;
}
static void delete_dc(unsigned dc){if(dc-MEMORY_DC<32)dc_used[dc-MEMORY_DC]=0;}
static unsigned select_object(unsigned dc,unsigned object){
 if(dc-MEMORY_DC<32&&(object==DEFAULT_FONT||object-FONT<64)){unsigned old=dc_text[dc-MEMORY_DC].font;dc_text[dc-MEMORY_DC].font=object;return old;}
 if((object&~0xffffffu)==BRUSH||object==BLACK_BRUSH)return BLACK_BRUSH;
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
 if(object-FONT<64){fonts[object-FONT].used=0;return;}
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
static unsigned create_font(int height,int weight,int italic,const char*face){
 for(int i=0;i<64;i++)if(!fonts[i].used){
  fonts[i].used=1;memset(&fonts[i].font,0,sizeof fonts[i].font); // compared as bytes in text.c
  fonts[i].font.height=height;fonts[i].font.weight=weight;fonts[i].font.italic=italic!=0;
  strlcpy(fonts[i].font.face,face,sizeof fonts[i].font.face);return FONT+i;
 }
 return DEFAULT_FONT;
}
static const TextFont*dc_font(unsigned dc){
 static const TextFont standard={-13,400,0,"Arial"};
 unsigned font=dc-MEMORY_DC<32?dc_text[dc-MEMORY_DC].font:DEFAULT_FONT;
 return font-FONT<64?&fonts[font-FONT].font:&standard;
}
// 0: color, 1: background color, 2: background mode. Returns the old value.
static unsigned set_text(unsigned dc,int what,unsigned value){
 if(dc-MEMORY_DC>=32)return 0;
 unsigned*p=what==0?&dc_text[dc-MEMORY_DC].color:what==1?&dc_text[dc-MEMORY_DC].back:&dc_text[dc-MEMORY_DC].mode,old=*p;
 *p=value;return old;
}
static unsigned swap_color(unsigned c){return (c>>16&255)|(c&0xff00)|((c&255)<<16);} // GDI has red lowest
static void fill_rect(unsigned dc,const int*r,unsigned color){
 unsigned bitmap=dc_target(dc);if(!bitmap||rd32(bitmap+16)>>16<16)return;
 int w=rd32(bitmap+4),h=rd32(bitmap+8);
 for(int y=r[1]<0?0:r[1];y<r[3]&&y<h;y++)for(int x=r[0]<0?0:r[0];x<r[2]&&x<w;x++)set_color(bitmap,x,y,color);
}
static TextSize measure(unsigned dc,const char*s,int len){return text_line(dc_font(dc),s,len,NULL,0,0);}
static void text_out(unsigned dc,int x,int y,const char*s,int len,const int*clip){
 unsigned bitmap=dc_target(dc);TextSize size=measure(dc,s,len);
 if(!bitmap||rd32(bitmap+16)>>16<16||size.width<=0||size.width>4096)return;
 unsigned color=swap_color(dc_text[dc-MEMORY_DC].color);
 if(dc_text[dc-MEMORY_DC].mode==BK_OPAQUE){
  int r[4]={x,y,x+size.width,y+size.height};
  if(clip)for(int i=0;i<2;i++){if(r[i]<clip[i])r[i]=clip[i];if(r[i+2]>clip[i+2])r[i+2]=clip[i+2];}
  fill_rect(dc,r,swap_color(dc_text[dc-MEMORY_DC].back));
 }
 unsigned char*cover=malloc((size_t)size.width*size.height);if(!cover)return;
 text_line(dc_font(dc),s,len,cover,size.width,size.height);
 for(int j=0;j<size.height;j++)for(int i=0;i<size.width;i++){
  unsigned c=cover[j*size.width+i];int px=x+i,py=y+j;
  if(!c||px<0||py<0||px>=(int)rd32(bitmap+4)||py>=(int)rd32(bitmap+8)||(clip&&(px<clip[0]||py<clip[1]||px>=clip[2]||py>=clip[3])))continue;
  unsigned old=get_color(bitmap,px,py),mix=0;
  for(int k=0;k<24;k+=8)mix|=(((color>>k&255)*c+(old>>k&255)*(255-c))/255)<<k;
  set_color(bitmap,px,py,mix);
 }
 free(cover);
}
enum {DT_CENTER=1,DT_RIGHT=2,DT_VCENTER=4,DT_BOTTOM=8,DT_WORDBREAK=16,DT_SINGLELINE=32,DT_NOCLIP=256,DT_CALCRECT=1024,DT_NOPREFIX=2048};
static int draw_text(unsigned dc,const char*s,int len,unsigned rect,unsigned flags){
 char text[1024];int n=0,r[4];memcpy(r,M+rect,16);
 if(len<0)len=strlen(s);
 for(int i=0;i<len&&s[i]&&n<1023;i++){ // & marks a shortcut; && is an &
  if(s[i]=='&'&&!(flags&DT_NOPREFIX)&&(i+1>=len||s[++i]!='&')){if(i<len&&s[i])text[n++]=s[i];continue;}
  if(s[i]!='\r')text[n++]=(flags&DT_SINGLELINE)&&s[i]=='\n'?' ':s[i];
 }
 int height=measure(dc,"",0).height,lines=0,widest=0,y=r[1];
 if(flags&DT_SINGLELINE&&!(flags&DT_CALCRECT)){if(flags&DT_VCENTER)y=(r[1]+r[3]-height)/2;else if(flags&DT_BOTTOM)y=r[3]-height;}
 for(int from=0;from<n;){
  int end=from;while(end<n&&text[end]!='\n')end++;
  int stop=end;
  if((flags&DT_WORDBREAK)&&!(flags&DT_SINGLELINE))while(measure(dc,text+from,stop-from).width>r[2]-r[0]){
   int space=stop-1;while(space>from&&text[space]!=' ')space--;
   if(space==from)break;
   stop=space;
  }
  int width=measure(dc,text+from,stop-from).width,x=flags&DT_CENTER?(r[0]+r[2]-width)/2:flags&DT_RIGHT?r[2]-width:r[0];
  if(!(flags&DT_CALCRECT))text_out(dc,x,y+lines*height,text+from,stop-from,flags&DT_NOCLIP?NULL:r);
  if(width>widest)widest=width;
  lines++;from=stop+(stop<n);
 }
 if(flags&DT_CALCRECT){wr32(rect+8,r[0]+widest);wr32(rect+12,r[1]+lines*height);}
 return lines*height;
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
