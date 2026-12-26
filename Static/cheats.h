// The cheats of the F1 menu. They change the game's own variables while it runs, never the save:
// the trophies stay in TROPHIES, which is what the game writes to the player's file.
#include <stdarg.h>
#include <stdatomic.h>
enum {CHEAT_GUNS,CHEAT_HEALTH,CHEAT_KILL,CHEAT_FARTS,CHEATS};
static _Atomic int cheats[CHEATS]; // menu -> game thread
enum {TROPHIES=0x416a5c,SEASONS=4,HUNTERS=7,CK_ARRAY=52,CK_PARAMETER=45,CK_PICTURE=27,CK_ENTITY=33}; // 28 numbers of hunters shot

static unsigned ck_call(X86*c,unsigned fn,unsigned self,int n,...){
 unsigned args[4];va_list ap;va_start(ap,n);for(int i=0;i<n;i++)args[i]=va_arg(ap,unsigned);va_end(ap);
 c->r[ECX]=self;return x86_callback(c,fn,n,args);
}
static unsigned cheat_text,cheat_value; // guest memory
static void cheat_memory(void){if(!cheat_text){cheat_text=x86_alloc(64,4);cheat_value=x86_alloc(4,4);}}
static unsigned ck_find(X86*c,const char*name,unsigned kind){
 strcpy(gstr(cheat_text),name);return ck_call(c,0x100a4c50,0,3,cheat_text,kind,0);
}
static unsigned ck_find_kind(X86*c,const char*name,unsigned kind){ // or a more special kind
 strcpy(gstr(cheat_text),name);return ck_call(c,0x100a4c70,0,3,cheat_text,kind,0);
}
static int cell(X86*c,unsigned array,int row,int column){
 wr32(cheat_value,0);ck_call(c,0x10086c90,array,3,row,column,cheat_value);return rd32(cheat_value);
}
static int set_cell(X86*c,unsigned array,int row,int column,int value){ // 1: it was different
 if(cell(c,array,row,column)==value)return 0;
 ck_call(c,0x10086a30,array,4,row,column,value,4);return 1;
}
// Where a parameter keeps its number.
static unsigned number(unsigned parameter){return parameter&&rd32(parameter+0x18)>=4?rd32(parameter+0x1c):0;}
// The kinds of numbers that things in the scene carry, such as health.
static int attribute_type(X86*c,const char*name){
 strcpy(gstr(cheat_text),name);return ck_call(c,0x10044740,ck_call(c,0x100a4e40,0,0),1,cheat_text);
}

// The cabin shows a hunter's gun and head once his trophy is in this table, and the bazooka after two full
// seasons. It looks only while it loads, so a change after that has to show or hide them here.
static int full_seasons(void){
 int full=0;
 for(int s=0;s<SEASONS;s++){int n=0;for(int h=0;h<HUNTERS;h++)n+=rd32(TROPHIES+4*(s*HUNTERS+h))!=0;full+=n==HUNTERS;}
 return full;
}
static void show_all(X86*c,unsigned entity,int visible){ // with its parts, such as a scope
 ck_call(c,rd32(rd32(entity)+0x78),entity,1,visible); // CK3dEntity::Show
 int parts=ck_call(c,0x100037c0,entity,0);
 for(int i=0;i<parts;i++){unsigned part=ck_call(c,0x100037e0,entity,1,i);if(part)show_all(c,part,visible);}
}
static void show(X86*c,const char*name,int visible){
 unsigned found=ck_find_kind(c,name,CK_ENTITY);if(found)show_all(c,found,visible);
}
static void unlock_guns(X86*c,int all){
 static const char*const things[HUNTERS][2]={{"m16","Zeke"},{"357","Boozer"},{"shotgun2","Bubba"},{"bow","Earl"},{"shotgun1","Emma"},{"autorifle2","Snake"},{"rifle2","Ted"}};
 unsigned table=ck_find(c,"Score Table",CK_ARRAY);if(!table)return; // hunting
 for(int h=0;h<HUNTERS;h++){
  int earned=0,changed=0;
  for(int s=0;s<SEASONS;s++){
   int shot=rd32(TROPHIES+4*(s*HUNTERS+h));earned|=shot!=0;
   changed|=set_cell(c,table,s,h,all&&!shot?1:shot);
  }
  if(!changed)continue;
  char head[32];snprintf(head,sizeof head,"trophy_head_%s",things[h][1]);
  show(c,things[h][0],all||earned);show(c,head,all||earned);
 }
 unsigned bazooka=number(ck_find(c,"Got Bazooka",CK_PARAMETER));int has=all||full_seasons()>=2;
 if(bazooka&&(rd32(bazooka)!=0)!=has){wr32(bazooka,has);show(c,"bazooka",has);}
}
// The game fills the table in 004010b0, before the cabin looks at it.
static void fill_table(X86*c){
 unsigned a[]={A,B,C,ARG(3)};
 if(atomic_load(cheats+CHEAT_GUNS)&&rd32(c->r[ESP])==0x40113b&&!a[2])a[2]=1;
 W(4,x86_callback(c,0x10086a30,4,a));
}
static void fill_bazooka(X86*c){
 unsigned a[]={A,B};
 if(atomic_load(cheats+CHEAT_GUNS)&&rd32(c->r[ESP])==0x4011af)wr32(a[0],1);
 W(2,x86_callback(c,0x10037010,2,a));
}

// A bullet that finds Bambo sends "Player Hit", and he drops dead at once: his health goes from 100 to 0.
// The cheat gives that message a name nobody listens to.
static int message_type(X86*c,const char*name){
 strcpy(gstr(cheat_text),name);return ck_call(c,0x10054620,ck_call(c,0x100a4eb0,0,0),1,cheat_text);
}
static unsigned harmless(X86*c,unsigned type){
 if(!atomic_load(cheats+CHEAT_HEALTH))return type;
 cheat_memory();return (int)type==message_type(c,"Player Hit")?message_type(c,"Player Missed"):type;
}
static void send_single(X86*c){unsigned a[]={A,B,C};a[0]=harmless(c,a[0]);R(x86_callback(c,0x10053f40,3,a));}
static void send_broadcast(X86*c){unsigned a[]={A,B,C};a[0]=harmless(c,a[0]);R(x86_callback(c,0x10053fc0,3,a));}

// Berries fill this table, and show a picture for each kind in the bar.
static void fill_farts(X86*c){
 static const char*const pictures[]={"interfacetracking","interfacemagnet","interfaceatomic"};
 unsigned farts=ck_find(c,"Farts",CK_ARRAY),bar=farts?ck_find_kind(c,"interface1",CK_PICTURE):0;if(!farts)return;
 int visible=bar&&ck_call(c,0x10021600,bar,0);
 for(int i=0;i<3;i++){
  set_cell(c,farts,i,1,9);
  unsigned picture=ck_find_kind(c,pictures[i],CK_PICTURE);
  if(picture&&(ck_call(c,0x10021600,picture,0)!=0)!=visible)ck_call(c,0x100215e0,picture,1,visible); // CK2dEntity::Show
 }
}

// Once per picture, between two steps of the game.
static void cheats_frame(X86*c){
 static int guns_shown;static unsigned turn;
 int on[CHEATS],any=guns_shown;for(int i=0;i<CHEATS;i++)any|=on[i]=atomic_load(cheats+i);
 if(!any)return;
 X86 kept=*c;
 cheat_memory();
 if(on[CHEAT_KILL]&&rd32(0x416a58)==1){ // hunting
  unsigned id=rd32(0x416f3c),hunter=ck_call(c,0x100a4bc0,0,1,id);
  unsigned health=hunter?number(ck_call(c,0x10068c50,hunter,1,attribute_type(c,"Health"))):0;
  if(health&&(int)rd32(health)>1)wr32(health,1);
 }
 if(turn++%10==0||guns_shown!=on[CHEAT_GUNS]){
  if(on[CHEAT_GUNS]||guns_shown)unlock_guns(c,on[CHEAT_GUNS]);
  guns_shown=on[CHEAT_GUNS];
  if(on[CHEAT_FARTS])fill_farts(c);
 }
 *c=kept;
}
