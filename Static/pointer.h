// Mouse handling on top of the kit's host.
//
// The kit keeps one absolute position, clamped to the picture, and derives DirectInput's
// relative motion from it. Aiming reads only relative motion, so it stopped when the cursor
// reached an edge. It also shows the Mac cursor on every move, next to the game's own pointer.
//
// Here the Mac cursor stays hidden while the game has the keyboard focus. When the game stops
// drawing its pointer (aiming), the mouse is captured, and DirectInput gets the raw motion.
//
// The kit is a prebuilt library, so its SDL_PollEvent and SDL_ShowCursor calls are resolved to
// the functions below, which wrap the real ones in the SDL dylib. No SDL headers are installed:
// the event layouts follow SDL3's SDL_events.h, whose ABI is stable.
#include <dlfcn.h>
#include <math.h>
#include <stdatomic.h>
#include <stdbool.h>
enum {EV_MOTION=0x400,EV_BUTTON_DOWN,EV_BUTTON_UP,WINDOW_INPUT_FOCUS=0x200};
typedef union {
 uint32_t type;
 struct {uint32_t type,reserved;uint64_t time;uint32_t window,which,state;float x,y,dx,dy;} motion;
 struct {uint32_t type,reserved;uint64_t time;uint32_t window,which;uint8_t button,down,clicks,pad;float x,y;} button;
 uint8_t size[128];
} SdlEvent;
typedef struct SDL_Window SDL_Window;
extern SDL_Window **SDL_GetWindows(int*);
extern uint64_t SDL_GetWindowFlags(SDL_Window*);
extern bool SDL_SetWindowRelativeMouseMode(SDL_Window*,bool);
extern bool SDL_HideCursor(void);
extern void SDL_free(void*);
extern int overlay_is_open(void);

static _Atomic int pointer_aiming;            // game thread -> main thread
static _Atomic float motion_x,motion_y;       // main thread adds, game thread takes
static int pointer_drawn,pointer_missing;     // game thread

static void motion_add(_Atomic float*sum,float v){float old=atomic_load(sum);while(!atomic_compare_exchange_weak(sum,&old,old+v)){}}
// The game multiplies mouse motion by the frame time, so a higher frame rate made aiming slower:
// the same sweep turned 97 degrees at 14 fps and 17 at 85. Divide that out again, to give the
// speed of a 30 fps PC at any rate. The game reads whole numbers; the fraction is kept for the
// next read, so slow movement is not lost.
static void motion_read(int out[2]){
 static uint64_t previous;static float rest[2];
 uint64_t now=host_ticks_ns();float seconds=(now-previous)/1e9f;previous=now;
 float scale=(1/30.f)/fmaxf(1/240.f,fminf(1/10.f,seconds));
 rest[0]+=atomic_exchange(&motion_x,0)*scale;rest[1]+=atomic_exchange(&motion_y,0)*scale;
 if(seconds>.25f)rest[0]=rest[1]=0; // moved while paused or loading
 for(int i=0;i<2;i++){out[i]=(int)rest[i];rest[i]-=out[i];}
}

// The pointer is a color-keyed blit at the cursor position. The crosshair is one too, but it is
// always in the center of the picture.
static void pointer_blit(const int*target,unsigned flags){
 extern void win32_cursor(int*,int*,uint32_t*);
 int x,y;uint32_t buttons;win32_cursor(&x,&y,&buttons);
 if(target[0]+target[2]==640&&target[1]+target[3]==480)return;
 if((flags&0x8000)&&target[2]-target[0]<=64&&target[3]-target[1]<=64&&abs(target[0]-x)<=64&&abs(target[1]-y)<=64)pointer_drawn=1;
}
// Once a frame. A few frames without a pointer mean aiming; one frame with it ends that.
static void pointer_frame(void){
 pointer_missing=pointer_drawn?0:pointer_missing+1;pointer_drawn=0;
 int aiming=pointer_missing>=5;
 if(aiming!=atomic_load(&pointer_aiming)){
  atomic_store(&pointer_aiming,aiming);
  if(getenv("INPUT_TRACE"))fprintf(stderr,"[pointer] %s\n",aiming?"captured":"free");
 }
}

// The 2D screens stop the frames. Let go of the mouse meanwhile; aiming captures it again.
static void pointer_release(void){pointer_missing=0;atomic_store(&pointer_aiming,0);}

static bool mac_cursor_wanted=true;
bool SDL_ShowCursor(void){
 static bool (*real)(void);if(!real)real=(bool(*)(void))dlsym(RTLD_NEXT,"SDL_ShowCursor");
 return mac_cursor_wanted&&real?real():true;
}
static void pointer_update(void){
 static SDL_Window*window;static int captured=-1,visible=-1;
 if(!window){int n=0;SDL_Window**all=SDL_GetWindows(&n);if(all&&n)window=all[0];SDL_free(all);if(!window)return;}
 bool playing=(SDL_GetWindowFlags(window)&WINDOW_INPUT_FOCUS)&&!overlay_is_open();
 mac_cursor_wanted=!playing;
 if(visible!=mac_cursor_wanted){visible=mac_cursor_wanted;if(visible)SDL_ShowCursor();else SDL_HideCursor();}
 int want=playing&&atomic_load(&pointer_aiming);
 if(captured!=want){captured=want;SDL_SetWindowRelativeMouseMode(window,want);}
}
bool SDL_PollEvent(void*out){
 static bool (*real)(void*);if(!real)real=(bool(*)(void*))dlsym(RTLD_NEXT,"SDL_PollEvent");
 static float x,y;
 pointer_update();
 if(!real(out))return false;
 SdlEvent*e=out;
 if(!e||overlay_is_open())return true;
 bool aiming=atomic_load(&pointer_aiming);
 if(e->type==EV_MOTION){
  motion_add(&motion_x,e->motion.dx);motion_add(&motion_y,e->motion.dy);
  if(aiming){e->motion.x=x;e->motion.y=y;}else{x=e->motion.x;y=e->motion.y;}
 }else if(e->type==EV_BUTTON_DOWN||e->type==EV_BUTTON_UP){
  // Keep the pointer where it was, so it reappears there after aiming.
  if(aiming){e->button.x=x;e->button.y=y;}
 }
 return true;
}
