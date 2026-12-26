// The F1 menu, and the walking speed set there.
//
// The kit draws the menu and keeps its settings, but its rows are written for racing games. It makes
// the table of rows inside host_run and reads it at once. SDL_Init comes soon after that, still before
// the window and the game: there the table gets this game's rows and wording, and is read again.
#include "overlay_options.h"
#include <stdatomic.h>
extern int overlay_is_open(void);
extern void overlay_settings_load(void);
extern void sound_volume(float);

static _Atomic int always_run=1;           // menu -> game thread
static _Atomic int volume_choice=10,muted; // 0..10

// The hunts have a walk and a run for every direction, with their own footsteps and head bob.
// Two blocks in the scene switch between them when Shift goes down or up, and they are the only
// readers of Shift. With always_run they see the left Shift key held while neither one is.
// (A hunt starts at a run. In the original, the first Shift pressed and released ends that.)
enum {LEFT_SHIFT=0x2a,RIGHT_SHIFT=0x36,CK_KEYS=0x2c};
static int key_state(unsigned input,unsigned key){
 const unsigned char*keys=M+input+CK_KEYS;
 if(!atomic_load(&always_run)||(key!=LEFT_SHIFT&&key!=RIGHT_SHIFT))return keys[key];
 return key==LEFT_SHIFT&&!keys[LEFT_SHIFT]&&!keys[RIGHT_SHIFT];
}
extern void f_100528b0(X86*);
static void is_key_down(X86*c){
 if(A!=LEFT_SHIFT&&A!=RIGHT_SHIFT){f_100528b0(c);return;}
 unsigned input=c->r[ECX];
 if(B)wr32(B,rd32(input+0x12c+4*A));
 W(2,key_state(input,A)==1);
}
static void is_key_up(X86*c){W(1,A<256&&!key_state(c->r[ECX],A));}

// The engine's clock without the time spent in the menu. One long step after a pause can break a
// scene: when it hit Bambo raising a gun, the scope and the right mouse button were gone for good.
// The videos have another clock and keep playing behind the menu.
// It also starts at 1 second. The engine keeps milliseconds in a float, and Windows and macOS count from when the computer
// was switched on: after nine days a float has steps of 64 ms, and everybody moved 15 times a second at any frame rate.
static uint64_t paused_ns;
static void engine_clock(X86*c){
 unsigned at=A,frequency=x86_alloc(8,8);
 unsigned ok=x86_callback(c,win32_import("kernel32.dll!QueryPerformanceCounter"),1,&at);
 x86_callback(c,win32_import("kernel32.dll!QueryPerformanceFrequency"),1,&frequency);
 uint64_t now,rate;memcpy(&now,M+at,8);memcpy(&rate,M+frequency,8);x86_free(frequency);
 static uint64_t start;if(!start)start=now-rate;
 now-=start+(uint64_t)((double)paused_ns*rate/1e9);memcpy(M+at,&now,8);
 W(1,ok);
}

// Nothing in the game moves while the menu is open. The picture is shown again and again, because
// the kit draws the menu over each one.
static void menu_pause(void){
 if(!overlay_is_open()||host_headless())return;
 uint64_t since=host_ticks_ns();
 while(overlay_is_open()){sound_command(0,NULL,12,0,0,0);host_present_rgba(&shown[0][0],WIDTH,HEIGHT,WIDTH,4.f/3);host_sleep_ns(8000000);}
 paused_ns+=host_ticks_ns()-since;
}
// "Would you like to quit?" waits here without frames of its own.
static void peek_message(X86*c){
 unsigned a[]={A,B,C,ARG(3),ARG(4)};menu_pause();
 W(5,x86_callback(c,win32_import("user32.dll!PeekMessageA"),5,a));
}
static void menu_imports(void){
 for(Import*i=imports;i->slot;i++){
  if(i->target==0x100528b0)wr32(i->slot,x86_thunk(is_key_down,"DA3!IsKeyDown"));
  if(i->target==0x100528e0)wr32(i->slot,x86_thunk(is_key_up,"DA3!IsKeyUp"));
  if(!strcmp(i->name,"kernel32.dll!QueryPerformanceCounter"))wr32(i->slot,x86_thunk(engine_clock,"DA3!EngineClock"));
  if(i->target==0x10053f40)wr32(i->slot,x86_thunk(send_single,"DA3!SendMessageSingle"));
  if(i->target==0x10053fc0)wr32(i->slot,x86_thunk(send_broadcast,"DA3!SendMessageBroadcast"));
  if(i->slot==0x412144)wr32(i->slot,x86_thunk(fill_table,"DA3!FillTable"));
  if(i->slot==0x412154)wr32(i->slot,x86_thunk(fill_bazooka,"DA3!FillBazooka"));
  if(i->slot==0x412310)wr32(i->slot,x86_thunk(peek_message,"DA3!PeekMessage"));
 }
}

static void set_walking(int choice,int at_start){atomic_store(&always_run,choice==0);}
// The kit's own sound rows reach only the videos. The other sounds are played by audio.m.
static void (*kit_volume)(int,int),(*kit_mute)(int,int);
static void volume_changed(void){sound_volume(atomic_load(&muted)?0:atomic_load(&volume_choice)/10.f);}
static void set_volume(int choice,int at_start){if(kit_volume)kit_volume(choice,at_start);atomic_store(&volume_choice,choice);volume_changed();}
static void set_mute(int choice,int at_start){
 if(kit_mute)kit_mute(choice,at_start);
 const char*env=at_start?getenv("NFSPC_MUTE"):NULL; // the launcher's Sound switch
 atomic_store(&muted,env?atoi(env)!=0:choice);volume_changed();
}

static void cheat_guns(int choice,int at_start){atomic_store(cheats+CHEAT_GUNS,choice);}
static void cheat_health(int choice,int at_start){atomic_store(cheats+CHEAT_HEALTH,choice);}
static void cheat_kill(int choice,int at_start){atomic_store(cheats+CHEAT_KILL,choice);}
static void cheat_farts(int choice,int at_start){atomic_store(cheats+CHEAT_FARTS,choice);}
static const char*const off_on[]={"Off","On"},*const off_on_values[]={"0","1"};
#define CHEAT(label_,help_,where_,key_,apply_) {.page="Cheats",.label=label_,.help=help_,.where=where_,.choices=off_on,.n=2,.key=key_,.values=off_on_values,.apply=apply_}
static const OverlayOption cheat_rows[CHEATS]={
 CHEAT("Unlock All Guns","Every gun in the cabinet, the bow and the bazooka. The trophy wall fills up too, but only while this is on. Your saved trophies stay as they are.","The cabin: at once.","cheat_guns",cheat_guns),
 CHEAT("Bambo Can't Die","Hunters still shoot and still hit. Bambo just doesn't mind.","Hunts: at once.","cheat_health",cheat_health),
 CHEAT("One-Shot Kills","Any hit finishes the hunter, whatever the gun.","Hunts: at once.","cheat_kill",cheat_kill),
 CHEAT("Endless Farts","Nine of each kind, always. No berries needed.","Hunts: at once.","cheat_farts",cheat_farts),
};
// The kit gives the table one row for each line of the controls: these lines make room for the cheats.
#define CHEAT_ROW "Cheat"

static void menu_setup(void){
 static const char*const controls[][3]={
  {"Walk","Arrow keys","Left and Right turn in the cabin. In a hunt the mouse turns."},
  {"Change Pace","Shift, held","Hunts only. Walking Speed, at the top of this page, says which way it goes."},
  {"Aim / Fire","Mouse / click",""},
  {"Take Aim","Click the crosshair icon","In the bar at the bottom of a hunt."},
  {"Scope / Stop Aiming","Right-click","While aiming: first the scope, if the gun has one, then back to third person."},
  {"Call / Lure","C / L",""},
  {"Farts","1  /  2  /  3","Tracking, magnet and atomic."},
  {"Back to the Cabin","Delete","Press it again in the cabin to go on with the hunt."},
  {"Pause or Quit","Esc","Also skips a video."},
  {"Frame Rate","F","The game's own counter."},
  {CHEAT_ROW,"",""},{CHEAT_ROW,"",""},{CHEAT_ROW,"",""},{CHEAT_ROW,"",""},
 };
 static const char*const about[]={
#ifdef _WIN32 // the Windows kit's own lines have the credits
  "The original 32-bit game, translated to run on 64-bit Windows.",NULL};
#else
  "The original Windows game, translated to run on Apple Silicon. By PatrickWalshCreates.",
  "Built with the original NFS Classics for Apple Silicon project by Oleksandr Kostenko (sanyokkua),",
  "with inspiration from my father and guidance from a very helpful AI.",NULL};
#endif
 host_controls_info(controls,sizeof controls/sizeof*controls);host_set_about(about);
}
static void menu_rows(void){
 static const char*const paces[]={"Fast","Slow (original)"},*const pace_values[]={"fast","slow"};
 static const OverlayOption walking={.page="Controls",.label="Walking Speed",
  .help="Fast: Bambo runs, and holding Shift slows him down. Slow: he walks, and holding Shift makes him run, as in the original game.",
  .where="Hunts: at once.",.choices=paces,.n=2,.key="walking",.values=pace_values,.apply=set_walking};
 int n=0,first=-1,spare=-1;OverlayOption*rows=(OverlayOption*)overlay_game_options(&n);
 for(int i=0;i<n;i++){
  OverlayOption*o=rows+i;const char*key=o->key?o->key:"";
  if(first<0&&!strcmp(o->page,"Controls"))first=i;
  if(!strcmp(key,"rumble"))spare=i; // the game knows no gamepads
  if(!strcmp(key,"volume")){kit_volume=o->apply;o->apply=set_volume;}
  if(!strcmp(key,"mute")){kit_mute=o->apply;o->apply=set_mute;}
  if(!strcmp(key,"fps_counter"))o->help="Frames per second, in a bar beside or under the picture. The game has a counter of its own too: press F.";
  if(!strcmp(key,"bloom"))o->help="A soft glow around bright parts: sky, snow, lamps.";
  if(!strcmp(key,"debanding"))o->help="Smooths the steps in skies and dark gradients.";
  if(!strcmp(o->label,"Remaster Preset"))o->help="Improves the picture without changing its look: Sharpening, Bloom and Debanding at Low. Colors, vignette, grain and lens effects stay as they are.";
  if(!strncmp(o->label,"Key for ",8)){
   o->help="The key that acts as this one. The key it had goes to the one you took (they swap).";
   o->where="The whole game: at once.";
  }
 }
 if(first<0||spare<first)x86_fatal("settings menu rows");
 memmove(rows+first+1,rows+first,(spare-first)*sizeof*rows);rows[first]=walking;
 // The cheats get a page of their own, after the controls.
 int kept=0,end=0;
 for(int i=0;i<n;i++)if(strcmp(rows[i].label,CHEAT_ROW)){rows[kept++]=rows[i];if(!strcmp(rows[i].page,"Controls"))end=kept;}
 if(n-kept!=CHEATS)x86_fatal("cheat rows");
 memmove(rows+end+CHEATS,rows+end,(kept-end)*sizeof*rows);memcpy(rows+end,cheat_rows,sizeof cheat_rows);
}
bool SDL_Init(uint32_t flags){
 menu_rows();overlay_settings_load();
 const char*test=getenv("DA3_CHEATS"); // for tests: 1000 is the first cheat alone
 for(int i=0;test&&i<CHEATS&&test[i];i++)atomic_store(cheats+i,test[i]=='1');
 return ((bool(*)(uint32_t))SDL_REAL("SDL_Init"))(flags);
}
