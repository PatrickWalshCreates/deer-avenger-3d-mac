// Triangle rasterizer for the Direct3D 5 states this game uses. Textures are converted to 32 bits
// once, when their surface has been locked since; texels hit by the color key get alpha 0.
#include "neon.h"
enum {OBJECT_VERSION=368,OBJECT_SIZE=384};
enum {RS_TEXTURE=1,RS_ZENABLE=7,RS_SHADE=9,RS_ZWRITE=14,RS_MAG=17,RS_SRCBLEND=19,RS_DSTBLEND=20,RS_MAPBLEND=21,RS_CULL=22,RS_ZFUNC=23,RS_BLEND=27,RS_SPECULAR=29,RS_KEY=41};
typedef struct {unsigned surface,version,key,low,high,w,h,used;uint32_t*texel;} Texture;
static Texture*textures;static unsigned texture_count;
static unsigned channel(unsigned pixel,unsigned mask){
 if(!mask)return 255;
 unsigned shift=__builtin_ctz(mask);
 return ((pixel&mask)>>shift)*255/(mask>>shift);
}
static void finish_triangles(void); // bands.h
static const Texture*texture(unsigned surface){
 unsigned d=DESC(surface),base=rd32(d+36),w=rd32(d+12),h=rd32(d+8),bytes=rd32(d+84)/8,key=state[RS_KEY]!=0,low=rd32(d+64),high=rd32(d+68);
 if(!base||!w||!h||(bytes!=2&&bytes!=4))return NULL;
 static unsigned last;Texture*t=NULL;
 if(last<texture_count&&textures[last].surface==surface&&textures[last].key==key)t=&textures[last];
 for(unsigned i=0;!t&&i<texture_count;i++)if(textures[i].surface==surface&&textures[i].key==key)t=&textures[i];
 for(unsigned i=0;!t&&i<texture_count;i++)if(frames-textures[i].used>600){finish_triangles();free(textures[i].texel);textures[i]=(Texture){0};t=&textures[i];}
 if(!t){
  textures=realloc(textures,(texture_count+1)*sizeof*textures);if(!textures)x86_fatal("out of memory");
  t=&textures[texture_count++];*t=(Texture){0};
 }
 last=t-textures;t->used=frames;
 if(t->texel&&t->surface==surface&&t->version==rd32(surface+OBJECT_VERSION)&&t->w==w&&t->h==h&&(!key||(t->low==low&&t->high==high)))return t;
 if(t->texel)finish_triangles();
 free(t->texel);*t=(Texture){surface,rd32(surface+OBJECT_VERSION),key,low,high,w,h,frames,malloc(w*h*4)};
 if(!t->texel)x86_fatal("out of memory");
 unsigned mask[4];for(int i=0;i<4;i++)mask[i]=rd32(d+88+4*i);
 for(unsigned y=0;y<h;y++)for(unsigned x=0;x<w;x++){
  unsigned p=base+y*rd32(d+16)+x*bytes,v=bytes==4?rd32(p):rd16(p);
  t->texel[y*w+x]=key&&v>=low&&v<=high?0:channel(v,mask[0])|channel(v,mask[1])<<8|channel(v,mask[2])<<16|channel(v,mask[3])<<24;
 }
 return t;
}
// Attributes are divided by the vertex's w until a pixel is drawn.
typedef struct {simd_float4 p,uv,color,specular;} Vertex;
static simd_float4 factor(unsigned mode,simd_float4 src,simd_float4 dst){
 switch(mode){
 case 1:return 0;case 3:return src;case 4:return 1-src;case 5:case 12:return (simd_float4)src.w;case 6:case 13:return (simd_float4)(1-src.w);
 case 8:return 0;case 9:return dst;case 10:return 1-dst;default:return 1;
 }
}
static inline int depth_passes(unsigned mode,float z,float old){
 switch(mode){case 1:return 0;case 2:return z<old;case 3:return z==old;case 5:return z>old;case 6:return z!=old;case 7:return z>=old;case 8:return 1;default:return z<=old;}
}
// A triangle with what it needs of the state at its draw call, to be filled later.
typedef struct {
 Vertex a;simd_float4 uv1,uv2,color1,color2,spec1,spec2;Texture texture;
 float jx,jy,kx,ky,abz,acz;int top,bottom,textured,ztest,zwrite,blend,shiny,smooth,decal,pow2;unsigned zfunc,src,dst;
} Triangle;
static int set_up(Triangle*r,Vertex a,Vertex b,Vertex c,const Texture*t){
 if(a.p.w<=0||b.p.w<=0||c.p.w<=0)return 0;
 simd_float4 ab=b.p-a.p,ac=c.p-a.p;
 float area=ab.x*ac.y-ac.x*ab.y;
 if(!isfinite(area)||fabsf(area)<1e-5f)return 0;
 if((state[RS_CULL]==2&&area>0)||(state[RS_CULL]==3&&area<0))return 0;
 int top=fmaxf(0,ceilf(fminf(a.p.y,fminf(b.p.y,c.p.y))-.5f)),bottom=fminf(HEIGHT-1,floorf(fmaxf(a.p.y,fmaxf(b.p.y,c.p.y))-.5f));
 // j and k are the weights of b and c; both are linear in x and y.
 float jx=ac.y/area,jy=-ac.x/area,kx=-ab.y/area,ky=ab.x/area;
 simd_float4 uv1=b.uv-a.uv,uv2=c.uv-a.uv,color1=b.color-a.color,color2=c.color-a.color,spec1=b.specular-a.specular,spec2=c.specular-a.specular;
 int ztest=state[RS_ZENABLE]!=0,zwrite=ztest&&state[RS_ZWRITE],blend=state[RS_BLEND]!=0,shiny=state[RS_SPECULAR]!=0,smooth=state[RS_MAG]==2,decal=state[RS_MAPBLEND]==1||state[RS_MAPBLEND]==7;
 unsigned zfunc=state[RS_ZFUNC],src=state[RS_SRCBLEND],dst=state[RS_DSTBLEND];
 int pow2=t&&!(t->w&(t->w-1))&&!(t->h&(t->h-1));
 if(top>bottom)return 0;
 *r=(Triangle){a,uv1,uv2,color1,color2,spec1,spec2,t?*t:(Texture){0},jx,jy,kx,ky,ab.z,ac.z,top,bottom,t!=NULL,ztest,zwrite,blend,shiny,smooth,decal,pow2,zfunc,src,dst};
 return 1;
}
// Rows from..to of it. Returns the number of pixels drawn.
static unsigned fill(const Triangle*r,int first,int last){
 const Vertex a=r->a;const Texture*t=r->textured?&r->texture:NULL;
 const simd_float4 uv1=r->uv1,uv2=r->uv2,color1=r->color1,color2=r->color2,spec1=r->spec1,spec2=r->spec2;
 const float jx=r->jx,jy=r->jy,kx=r->kx,ky=r->ky,abz=r->abz,acz=r->acz;
 const int ztest=r->ztest,zwrite=r->zwrite,blend=r->blend,shiny=r->shiny,smooth=r->smooth,decal=r->decal,pow2=r->pow2;
 const unsigned zfunc=r->zfunc,src=r->src,dst=r->dst;unsigned drawn=0;
 if(first<r->top)first=r->top;
 if(last>r->bottom)last=r->bottom;
 for(int y=first;y<=last;y++){
  float dy=y+.5f-a.p.y,j0=dy*jy+(.5f-a.p.x)*jx,k0=dy*ky+(.5f-a.p.x)*kx,from=0,to=WIDTH-1;
  float edge[3][2]={{j0,jx},{k0,kx},{1-j0-k0,-jx-kx}};
  for(int e=0;e<3;e++){
   float f=edge[e][0],s=edge[e][1];
   if(s>0)from=fmaxf(from,ceilf(-f/s-1e-4f));
   else if(s<0)to=fminf(to,floorf(-f/s+1e-4f));
   else if(f<0)to=-1;
  }
  for(int x=from;x<=to;x++){
   float j=j0+x*jx,k=k0+x*kx,z=a.p.z+abz*j+acz*k;
   if(z<0||z>1||(ztest&&!depth_passes(zfunc,z,depth[y][x])))continue;
   simd_float4 uv=a.uv+uv1*j+uv2*k;float w=1/uv.w;
   simd_float4 color=(a.color+color1*j+color2*k)*w;
   uint32x4_t texel=vdupq_n_u32(255);
   if(t){
    float u=uv.x*w,v=uv.y*w;
    if(!isfinite(u)||!isfinite(v)||fabsf(u)>1e6f||fabsf(v)>1e6f)continue;
    u=(u-floorf(u))*t->w;v=(v-floorf(v))*t->h;
    uint32_t one;
    if(smooth){
     u+=t->w-.5f;v+=t->h-.5f;
     unsigned x0=u,y0=v,fx=(u-x0)*256,fy=(v-y0)*256,x1=x0+1,y1=y0+1;
     if(pow2){x0&=t->w-1;x1&=t->w-1;y0&=t->h-1;y1&=t->h-1;}else{x0%=t->w;x1%=t->w;y0%=t->h;y1%=t->h;}
     const uint32_t*r0=t->texel+y0*t->w,*r1=t->texel+y1*t->w;
     uint16x8_t up=vmovl_u8(vcreate_u8(r0[x0]|(uint64_t)r0[x1]<<32)),down=vmovl_u8(vcreate_u8(r1[x0]|(uint64_t)r1[x1]<<32));
     uint16x8_t rows=vshrq_n_u16(vmlaq_n_u16(vmulq_n_u16(up,256-fy),down,fy),8);
     uint16x4_t mix=vshr_n_u16(vmla_n_u16(vmul_n_u16(vget_low_u16(rows),256-fx),vget_high_u16(rows),fx),8);
     unsigned cover=vget_lane_u16(mix,3);
     if(t->key){ // leave the key color out of the average
      if(cover<128)continue;
      texel=vmovl_u16(mix);if(cover<254)texel=vminq_u32(vshrq_n_u32(vmulq_n_u32(texel,65280/cover),8),vdupq_n_u32(255));
     }else texel=vmovl_u16(mix);
    }else{
     unsigned x0=u,y0=v;if(x0>=t->w)x0=t->w-1;if(y0>=t->h)y0=t->h-1;
     one=t->texel[y0*t->w+x0];if(!(one>>24))continue;
     texel=vmovl_u16(vget_low_u16(vmovl_u8(vcreate_u8(one))));
    }
   }
   float32x4_t out=vcvtq_f32_u32(texel);
   if(!t||!decal)out=vmulq_f32(out,color);
   if(shiny){simd_float4 s=(a.specular+spec1*j+spec2*k)*w;s.w=0;out=vmlaq_n_f32(out,s,255);}
   unsigned char*p=rgb[y][x];
   if(blend){
    simd_float4 in=simd_clamp((simd_float4)out/255,0.f,1.f),old={p[0]/255.f,p[1]/255.f,p[2]/255.f,1};
    out=(in*factor(src,in,old)+old*factor(src==12?6:src==13?5:dst,in,old))*255;
   }
   uint8x8_t bytes=color_bytes(out);
   p[0]=vget_lane_u8(bytes,0);p[1]=vget_lane_u8(bytes,1);p[2]=vget_lane_u8(bytes,2);
   if(zwrite)depth[y][x]=z;
   drawn++;
  }
 }
 return drawn;
}
