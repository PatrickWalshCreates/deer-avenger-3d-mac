// The ARM vector calls raster.h uses. On other processors, the same ones written for clang's vectors, with the same
// integer results, so that the picture does not depend on the processor.
#pragma once
#ifdef __ARM_NEON
#include <arm_neon.h>
#else
#include <emmintrin.h>
#include <stdint.h>
#include <string.h>
typedef uint8_t uint8x8_t __attribute__((ext_vector_type(8)));
typedef uint16_t uint16x4_t __attribute__((ext_vector_type(4)));
typedef uint16_t uint16x8_t __attribute__((ext_vector_type(8)));
typedef uint32_t uint32x4_t __attribute__((ext_vector_type(4)));
typedef float float32x4_t __attribute__((ext_vector_type(4)));
#define NEON static inline __attribute__((always_inline))
NEON uint8x8_t vcreate_u8(uint64_t v){uint8x8_t r;memcpy(&r,&v,8);return r;}
NEON uint16x8_t vmovl_u8(uint8x8_t v){return __builtin_convertvector(v,uint16x8_t);}
NEON uint32x4_t vmovl_u16(uint16x4_t v){return __builtin_convertvector(v,uint32x4_t);}
NEON uint16x4_t vget_low_u16(uint16x8_t v){return v.lo;}
NEON uint16x4_t vget_high_u16(uint16x8_t v){return v.hi;}
NEON uint16x8_t vmulq_n_u16(uint16x8_t v,uint16_t n){return v*(uint16x8_t)n;}
NEON uint16x8_t vmlaq_n_u16(uint16x8_t a,uint16x8_t v,uint16_t n){return a+v*(uint16x8_t)n;}
NEON uint16x4_t vmul_n_u16(uint16x4_t v,uint16_t n){return v*(uint16x4_t)n;}
NEON uint16x4_t vmla_n_u16(uint16x4_t a,uint16x4_t v,uint16_t n){return a+v*(uint16x4_t)n;}
NEON uint32x4_t vmulq_n_u32(uint32x4_t v,uint32_t n){return v*(uint32x4_t)n;}
#define vshrq_n_u16(v,n) ((v)>>(n))
#define vshr_n_u16(v,n) ((v)>>(n))
#define vshrq_n_u32(v,n) ((v)>>(n))
#define vget_lane_u16(v,n) ((v)[n])
#define vget_lane_u8(v,n) ((v)[n])
NEON uint32x4_t vdupq_n_u32(uint32_t n){return (uint32x4_t)n;}
NEON uint32x4_t vminq_u32(uint32x4_t a,uint32x4_t b){return a<b?a:b;}
NEON float32x4_t vcvtq_f32_u32(uint32x4_t v){return __builtin_convertvector(v,float32x4_t);}
NEON float32x4_t vmulq_f32(float32x4_t a,float32x4_t b){return a*b;}
NEON float32x4_t vmlaq_n_f32(float32x4_t a,float32x4_t v,float n){return a+v*n;}
// Rounds to the nearest whole number (halves to even) and limits it to 0..255.
NEON uint8x8_t color_bytes(float32x4_t v){
 __m128i i=_mm_cvtps_epi32(_mm_min_ps(_mm_max_ps((__m128)v,_mm_setzero_ps()),_mm_set1_ps(255)));
 i=_mm_packs_epi32(i,i);return vcreate_u8((uint64_t)_mm_cvtsi128_si64(_mm_packus_epi16(i,i)));
}
#endif
#ifdef __ARM_NEON
#define color_bytes(v) vqmovn_u16(vcombine_u16(vqmovn_u32(vcvtnq_u32_f32(v)),vdup_n_u16(0)))
#endif
