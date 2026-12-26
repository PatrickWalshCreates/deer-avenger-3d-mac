// The few vector and matrix operations used here, under the names of Apple's simd library.
#pragma once
#ifdef __APPLE__
#include <simd/simd.h>
#else
#include <math.h>
typedef float simd_float3 __attribute__((ext_vector_type(3)));
typedef float simd_float4 __attribute__((ext_vector_type(4)));
typedef struct {simd_float4 columns[4];} simd_float4x4;
#define VEC static inline __attribute__((overloadable,always_inline))
static const simd_float4x4 matrix_identity_float4x4={{{1,0,0,0},{0,1,0,0},{0,0,1,0},{0,0,0,1}}};
VEC simd_float4 simd_make_float4(simd_float3 v,float w){return (simd_float4){v.x,v.y,v.z,w};}
VEC simd_float3 simd_clamp(simd_float3 v,float low,float high){return __builtin_elementwise_min(__builtin_elementwise_max(v,(simd_float3)low),(simd_float3)high);}
VEC simd_float4 simd_clamp(simd_float4 v,float low,float high){return __builtin_elementwise_min(__builtin_elementwise_max(v,(simd_float4)low),(simd_float4)high);}
VEC float simd_dot(simd_float3 a,simd_float3 b){return a.x*b.x+a.y*b.y+a.z*b.z;}
VEC float simd_length(simd_float3 v){return sqrtf(simd_dot(v,v));}
VEC simd_float3 simd_normalize(simd_float3 v){return v/simd_length(v);}
VEC simd_float4 simd_mul(simd_float4x4 m,simd_float4 v){return m.columns[0]*v.x+m.columns[1]*v.y+m.columns[2]*v.z+m.columns[3]*v.w;}
VEC simd_float4x4 simd_mul(simd_float4x4 a,simd_float4x4 b){
 simd_float4x4 m;for(int i=0;i<4;i++)m.columns[i]=simd_mul(a,b.columns[i]);return m;
}
static inline simd_float4x4 simd_inverse(simd_float4x4 a){
 float m[16],r[16];for(int i=0;i<16;i++)m[i]=a.columns[i/4][i%4];
 for(int i=0;i<4;i++)for(int j=0;j<4;j++){ // the cofactor of row j, column i, for the transposed place
  float s[9];int n=0;
  for(int c=0;c<4;c++)for(int k=0;k<4;k++)if(c!=i&&k!=j)s[n++]=m[c*4+k];
  float det=s[0]*(s[4]*s[8]-s[5]*s[7])-s[1]*(s[3]*s[8]-s[5]*s[6])+s[2]*(s[3]*s[7]-s[4]*s[6]);
  r[j*4+i]=(i+j)&1?-det:det;
 }
 float det=m[0]*r[0]+m[4]*r[1]+m[8]*r[2]+m[12]*r[3];
 simd_float4x4 out;for(int i=0;i<16;i++)out.columns[i/4][i%4]=r[i]/det;
 return out;
}
#undef VEC
#endif
