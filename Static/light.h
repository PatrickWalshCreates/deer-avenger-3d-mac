// Direct3D 5 vertex lighting. Lights and materials are kept as the game passes them, at DESC().
enum {LIGHT_POINT=1,LIGHT_SPOT=2,LIGHT_DIRECTIONAL=3,LIGHT_PARALLEL=4,LIGHT_ACTIVE=1,LIGHT_NO_SPECULAR=2};
#define MAX_LIGHTS 32
#define DESC(p) ((p)+260)
static unsigned lights[MAX_LIGHTS],light_count;   // the viewport's list
static unsigned material,background,ambient_light; // handles, and a packed color
static void add_light(unsigned light){
 for(unsigned i=0;i<light_count;i++)if(lights[i]==light)return;
 if(light&&light_count<MAX_LIGHTS)lights[light_count++]=light;
}
static void delete_light(unsigned light){
 for(unsigned i=0;i<light_count;i++)if(lights[i]==light){memmove(lights+i,lights+i+1,(--light_count-i)*sizeof*lights);return;}
}
static unsigned next_light(unsigned light,unsigned flags){
 if(!light_count)return 0;
 if(flags&2)return lights[0];
 if(flags&4)return lights[light_count-1];
 for(unsigned i=0;i+1<light_count;i++)if(lights[i]==light)return lights[i+1];
 return 0;
}
static simd_float3 vec3(unsigned p){return (simd_float3){rdf32(p),rdf32(p+4),rdf32(p+8)};}
static simd_float4 packed(unsigned v){return (simd_float4){(v>>16)&255,(v>>8)&255,v&255,v>>24}/255.f;}
typedef struct {unsigned type;simd_float3 color,position,direction;float range,falloff,att[3],inner,outer;int specular;} Light;
// What stays the same for all vertices of one draw call.
static struct {Light light[MAX_LIGHTS];unsigned count;simd_float3 constant,diffuse,specular,eye;float alpha,power;int lit;} lighting;
static void prepare_lighting(void){
 lighting.count=0;lighting.lit=material!=0;
 if(!material)return;
 unsigned m=DESC(material);
 lighting.diffuse=vec3(m+4);lighting.alpha=rdf32(m+16);lighting.specular=vec3(m+36);lighting.power=rdf32(m+68);
 lighting.constant=vec3(m+52)+vec3(m+20)*packed(ambient_light).xyz;
 lighting.eye=simd_inverse(transforms[2]).columns[3].xyz;
 for(unsigned i=0;i<light_count;i++){
  unsigned p=DESC(lights[i]);
  if(rd32(p)>=80&&!(rd32(p+76)&LIGHT_ACTIVE))continue;
  Light l={rd32(p+4),vec3(p+8),vec3(p+24),vec3(p+36),rdf32(p+48),rdf32(p+52),{rdf32(p+56),rdf32(p+60),rdf32(p+64)},
   cosf(rdf32(p+68)/2),cosf(rdf32(p+72)/2),rd32(p)<80||!(rd32(p+76)&LIGHT_NO_SPECULAR)};
  if(l.type<1||l.type>4)continue;
  float n=simd_length(l.direction);if(n>0)l.direction/=n;
  lighting.light[lighting.count++]=l;
 }
}
static void light_vertex(simd_float3 position,simd_float3 normal,simd_float4*color,simd_float4*specular){
 simd_float3 sum=lighting.constant,shine=0;
 float n=simd_length(normal);if(n>0)normal/=n;
 for(unsigned i=0;i<lighting.count;i++){
  const Light*l=&lighting.light[i];simd_float3 to=-l->direction;float strength=1;
  if(l->type!=LIGHT_DIRECTIONAL){
   simd_float3 d=l->position-position;float distance=simd_length(d);
   if(distance>l->range||l->range<=0)continue;
   // Before Direct3D 7 the attenuation is a polynomial of how far inside the range the vertex is,
   // not the reciprocal used later. It may exceed 1, and negative values darken.
   float t=(l->range-distance)/l->range;
   strength=l->att[0]+t*(l->att[1]+t*l->att[2]);
   if(l->type!=LIGHT_PARALLEL&&distance>0)to=d/distance;
   if(l->type==LIGHT_SPOT){
    float rho=-simd_dot(to,l->direction);
    if(rho<=l->outer)continue;
    if(rho<l->inner)strength*=powf((rho-l->outer)/(l->inner-l->outer),l->falloff);
   }
  }
  float facing=simd_dot(normal,to);
  if(facing<=0)continue;
  sum+=lighting.diffuse*l->color*(facing*strength);
  if(l->specular&&lighting.power>0){
   float h=simd_dot(normal,simd_normalize(to+simd_normalize(lighting.eye-position)));
   if(h>0)shine+=lighting.specular*l->color*(powf(h,lighting.power)*strength);
  }
 }
 *color=simd_make_float4(simd_clamp(sum,0.f,1.f),lighting.alpha);*specular=simd_make_float4(simd_clamp(shine,0.f,1.f),0);
}
