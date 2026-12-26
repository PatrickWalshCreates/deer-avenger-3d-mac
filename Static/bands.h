// Draws a frame's triangles on several cores. They are collected first; then every core takes bands of rows and draws all
// triangles in them, in the game's order, so the picture is the same as from one core. DA3_THREADS=1 uses only one.
#include <pthread.h>
#include <stdatomic.h>
#include <unistd.h>
enum {BAND=16,BANDS=(HEIGHT+BAND-1)/BAND,MOST_THREADS=8};
static Triangle*queue;static unsigned queued,queue_room;
static unsigned band_pixels[BANDS];
static atomic_uint next_band;
static pthread_mutex_t band_lock=PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t band_start=PTHREAD_COND_INITIALIZER,band_done=PTHREAD_COND_INITIALIZER;
static unsigned band_round,band_busy,band_threads;
static void draw_bands(void){
 for(unsigned b;(b=atomic_fetch_add(&next_band,1))<BANDS;){
  int from=b*BAND,to=from+BAND-1<HEIGHT-1?from+BAND-1:HEIGHT-1;unsigned n=0;
  for(unsigned i=0;i<queued;i++)if(queue[i].top<=to&&queue[i].bottom>=from)n+=fill(&queue[i],from,to);
  band_pixels[b]=n;
 }
}
static void*band_worker(void*unused){
 pthread_set_qos_class_self_np(QOS_CLASS_USER_INTERACTIVE,0);
 pthread_mutex_lock(&band_lock);
 for(unsigned seen=0;;){
  while(band_round==seen)pthread_cond_wait(&band_start,&band_lock);
  seen=band_round;pthread_mutex_unlock(&band_lock);
  draw_bands();
  pthread_mutex_lock(&band_lock);
  if(!--band_busy)pthread_cond_signal(&band_done);
 }
 return NULL;
}
static void start_bands(void){
 const char*set=getenv("DA3_THREADS");int n=set?atoi(set):port_cores()/2;
 band_threads=1;
 pthread_mutex_lock(&band_lock);
 for(;band_threads<(n<1?1:n>MOST_THREADS?MOST_THREADS:n);band_threads++){pthread_t t;if(pthread_create(&t,NULL,band_worker,NULL))break;pthread_detach(t);}
 pthread_mutex_unlock(&band_lock);
}
// Everything that reads or changes the picture, or frees a texture, comes here first.
static void finish_triangles(void){
 if(!queued)return;
 if(!band_threads)start_bands();
 atomic_store(&next_band,0);
 if(band_threads>1){
  pthread_mutex_lock(&band_lock);band_busy=band_threads-1;band_round++;pthread_cond_broadcast(&band_start);pthread_mutex_unlock(&band_lock);
  draw_bands();
  pthread_mutex_lock(&band_lock);while(band_busy)pthread_cond_wait(&band_done,&band_lock);pthread_mutex_unlock(&band_lock);
 }else draw_bands();
 for(int i=0;i<BANDS;i++)pixels+=band_pixels[i];
 queued=0;
}
static void triangle(Vertex a,Vertex b,Vertex c,const Texture*t){
 triangles++;
 if(queued==queue_room){
  finish_triangles();
  if(queue_room<16384){free(queue);queue_room=queue_room?queue_room*2:4096;queue=malloc(queue_room*sizeof*queue);if(!queue)x86_fatal("out of memory");}
 }
 if(set_up(&queue[queued],a,b,c,t))queued++;
}
