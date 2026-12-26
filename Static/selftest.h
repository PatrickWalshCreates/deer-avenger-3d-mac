// Run by Static/calls-test.sh. Calls each Windows import below the way translated code does
// and checks the result and the stack pointer.
static int selftest_failures;
static unsigned test_call(X86*c,const char*name,int n,const unsigned*args){
 unsigned fn=resolve(name),before=c->r[ESP];
 for(int i=n-1;i>=0;i--){c->r[ESP]-=4;wr32(c->r[ESP],args[i]);}
 c->r[ESP]-=4;wr32(c->r[ESP],0xdeadbeef);
 x86_call_indirect(c,fn);
 int cdecl_=!strncmp(name,"msvcrt",6);
 if(c->r[ESP]!=before-(cdecl_?4*n:0)){fprintf(stderr,"[selftest] FAIL stack after %s: off by %d\n",name,(int)(c->r[ESP]-before));selftest_failures++;}
 c->r[ESP]=before;return c->r[EAX];
}
// A thiscall method of a translated class, by address.
static unsigned test_method(X86*c,unsigned fn,int n,const unsigned*args){
 unsigned before=c->r[ESP];
 for(int i=n-1;i>=0;i--){c->r[ESP]-=4;wr32(c->r[ESP],args[i]);}
 c->r[ESP]-=4;wr32(c->r[ESP],0xdeadbeef);x86_call_indirect(c,fn);
 if(c->r[ESP]!=before){fprintf(stderr,"[selftest] FAIL stack after %x\n",fn);selftest_failures++;c->r[ESP]=before;}
 return c->r[EAX];
}
#define CALL(name,...) test_call(c,name,sizeof((unsigned[]){__VA_ARGS__})/4,(unsigned[]){__VA_ARGS__})
#define CHECK(x) do{if(!(x)){fprintf(stderr,"[selftest] FAIL %s\n",#x);selftest_failures++;}}while(0)
static unsigned test_message[4];
static void test_wndproc(X86*c){for(int i=0;i<4;i++)test_message[i]=ARG(i);W(4,B==0x4d2?777:1);}
static void test_text(X86*c){
 unsigned info=x86_alloc(56,4),bits=x86_alloc(4,4),rect=x86_alloc(16,4),hello=gstrdup("Range : 42"),face=gstrdup("Arial"),dc,dib,font,old;
 memset(M+info,0,56);wr32(info,40);wr32(info+4,100);wr32(info+8,-30u);wr32(info+12,1|(32<<16));
 dib=CALL("gdi32.dll!CreateDIBSection",0,info,0,bits,0,0);dc=CALL("gdi32.dll!CreateCompatibleDC",0);CALL("gdi32.dll!SelectObject",dc,dib);
 CHECK(CALL("gdi32.dll!GetDeviceCaps",dc,90)==96);
 font=CALL("gdi32.dll!CreateFontA",-11,0,0,0,400,0,0,0,1,0,0,0,0,face);
 old=CALL("gdi32.dll!SelectObject",dc,font);
 CALL("gdi32.dll!SetTextColor",dc,0x0000ff);CALL("gdi32.dll!SetBkColor",dc,0); // red on black
 int box[4]={10,5,90,25};memcpy(M+rect,box,16);
 unsigned height=CALL("user32.dll!DrawTextA",dc,hello,-1,rect,1);
 CHECK(height>=11&&height<=16);
 int red=0,other=0,outside=0;
 for(int y=0;y<30;y++)for(int x=0;x<100;x++){
  unsigned v=rd32(rd32(bits)+4*(y*100+x))&0xffffff;
  if(!v)continue;
  if(v&0xffff)other++;else red++;
  if(x<10||x>=90||y<5||y>=25)outside++;
 }
 CHECK(red>60&&red<600);CHECK(!other);CHECK(!outside);
 CHECK(CALL("user32.dll!DrawTextA",dc,hello,-1,rect,0x400)==height);
 CHECK(rd32(rect)==10&&rd32(rect+8)>50&&rd32(rect+8)<90);
 CHECK(CALL("gdi32.dll!SelectObject",dc,old)==font);
 CHECK(dc_target(dc)==dib); // changing the font keeps the bitmap
 CALL("gdi32.dll!DeleteObject",font);CALL("gdi32.dll!DeleteDC",dc);CALL("gdi32.dll!DeleteObject",dib);
}
static void test_lighting(void){
 #define NEAR(a,b) (fabsf((a)-(b))<.004f)
 unsigned light=x86_alloc(OBJECT_SIZE,4),surface=x86_alloc(OBJECT_SIZE,4),saved=light_count,saved_material=material,saved_ambient=ambient_light;
 unsigned l=DESC(light),m=DESC(surface);memset(M+l,0,80);memset(M+m,0,80);
 float white[4]={1,1,1,1},dull[4]={.4f,.4f,.4f,1};
 memcpy(M+m+4,white,16);memcpy(M+m+20,dull,16);
 simd_float4x4 view=transforms[2];transforms[2]=matrix_identity_float4x4;
 simd_float4 color,shine;simd_float3 up={0,1,0},origin=0;
 light_count=0;material=surface;ambient_light=0x808080;add_light(light);add_light(light);CHECK(light_count==1);
 wr32(l,80);wr32(l+4,LIGHT_POINT);memcpy(M+l+8,white,16);wr32(l+76,LIGHT_ACTIVE);
 wrf32(l+28,5);wrf32(l+48,10);wrf32(l+60,1); // 5 above, range 10, fades linearly: half as bright
 prepare_lighting();light_vertex(origin,up,&color,&shine);CHECK(NEAR(color.x,.4f*128/255+.5f)&&color.w==1);
 light_vertex(origin,-up,&color,&shine);CHECK(NEAR(color.x,.4f*128/255)); // faces away
 wrf32(l+48,4);prepare_lighting();light_vertex(origin,up,&color,&shine);CHECK(NEAR(color.x,.4f*128/255)); // out of range
 wrf32(l+48,10);wr32(l+4,LIGHT_SPOT);wrf32(l+40,-1);wrf32(l+52,1);wrf32(l+68,.5f);wrf32(l+72,1);
 prepare_lighting();light_vertex(origin,up,&color,&shine);CHECK(NEAR(color.x,.4f*128/255+.5f)); // in the cone
 light_vertex((simd_float3){4,0,0},up,&color,&shine);CHECK(NEAR(color.x,.4f*128/255));          // beside it
 wr32(l+76,0);prepare_lighting();light_vertex(origin,up,&color,&shine);CHECK(NEAR(color.x,.4f*128/255)); // switched off
 delete_light(light);CHECK(!light_count);
 light_count=saved;material=saved_material;ambient_light=saved_ambient;transforms[2]=view;
}
// Shift in menu.h, on a stand-in for CK2's input manager.
static void test_walking(X86*c){
 unsigned input=x86_alloc(0x600,16),down=x86_thunk(is_key_down,"test!IsKeyDown"),up=x86_thunk(is_key_up,"test!IsKeyUp");
 memset(M+input,0,0x600);
#define KEY(fn,n,key) (c->r[ECX]=input,test_method(c,fn,n,(unsigned[]){key,0}))
 for(int fast=0;fast<2;fast++)for(int held=0;held<3;held++){
  atomic_store(&always_run,fast);M[input+CK_KEYS+LEFT_SHIFT]=held==1;M[input+CK_KEYS+RIGHT_SHIFT]=held==2;
  int run=KEY(down,2,LEFT_SHIFT)||KEY(down,2,RIGHT_SHIFT);
  CHECK(run==(fast?!held:held>0));
  CHECK(run==!(KEY(up,1,LEFT_SHIFT)&&KEY(up,1,RIGHT_SHIFT)));
 }
 M[input+CK_KEYS+0x39]=1;CHECK(KEY(down,2,0x39)==1);CHECK(!KEY(up,1,0x39));CHECK(!KEY(down,2,0x2e));CHECK(KEY(up,1,0x2e)==1);
 CHECK(!KEY(down,2,300));CHECK(!KEY(up,1,300));
#undef KEY
 atomic_store(&always_run,1);x86_free(input);
}
// Neither an hour in the menu nor the computer's time since it was switched on may show on the engine's clock.
static void test_clock(X86*c){
 unsigned at=x86_alloc(16,8),clock=x86_thunk(engine_clock,"test!EngineClock"),rate=at+8;uint64_t a,b,hz;
 CALL("kernel32.dll!QueryPerformanceFrequency",rate);memcpy(&hz,M+rate,8);
 CHECK(test_method(c,clock,1,&at));memcpy(&a,M+at,8);
 CHECK(a/hz<3600); // counts from the start of the game, however long the computer has been on
 paused_ns+=3600000000000ull;test_method(c,clock,1,&at);memcpy(&b,M+at,8);paused_ns-=3600000000000ull;
 CHECK(llabs((long long)(a-b)-(long long)(3600*hz))<(long long)hz/10);
 test_method(c,clock,1,&at);memcpy(&b,M+at,8);CHECK(b>=a&&b-a<hz/10);
 x86_free(at);
}
static int selftest(X86*c){
 unsigned r=x86_alloc(64,4),text=gstrdup("Bambo"),buf=x86_alloc(64,4);
 // A window procedure must run before SendMessageA returns, and its result must come back.
 unsigned cls=x86_alloc(40,4),name=gstrdup("SelfTest");
 wr32(cls+4,x86_thunk(test_wndproc,"test!WndProc"));wr32(cls+36,name);
 CALL("user32.dll!RegisterClassA",cls);
 unsigned w=CALL("user32.dll!CreateWindowExA",0,name,name,0,0,0,640,480,0,0,0,0);
 CHECK(w);
 CHECK(CALL("user32.dll!SendMessageA",win32_main_hwnd,0x4d2,11,22)==777);
 CHECK(test_message[0]==win32_main_hwnd&&test_message[1]==0x4d2&&test_message[2]==11&&test_message[3]==22);
 CHECK(CALL("user32.dll!SendMessageA",0,0x4db,1,2)==0);
 CHECK(CALL("user32.dll!GetWindowRect",win32_main_hwnd,r)==1);
 CHECK(rd32(r)==0&&rd32(r+4)==0&&rd32(r+8)==640&&rd32(r+12)==480);
 CHECK(CALL("user32.dll!GetWindowRect",0,r)==0);
 // Copy a 2x1 bitmap into a 4x2 one, twice as large, through two memory DCs.
 unsigned info=x86_alloc(56,4),bits=x86_alloc(4,4),dc1,dc2,small,large;memset(M+info,0,56);
 wr32(info,40);wr32(info+4,2);wr32(info+8,-1u);wr32(info+12,1|(32<<16));
 small=CALL("gdi32.dll!CreateDIBSection",0,info,0,bits,0,0);wr32(rd32(bits),0x112233);wr32(rd32(bits)+4,0x445566);
 wr32(info+4,4);wr32(info+8,2);large=CALL("gdi32.dll!CreateDIBSection",0,info,0,bits,0,0);
 dc1=CALL("gdi32.dll!CreateCompatibleDC",0);dc2=CALL("gdi32.dll!CreateCompatibleDC",0);
 unsigned old=CALL("gdi32.dll!SelectObject",dc1,small);CALL("gdi32.dll!SelectObject",dc2,large);
 CALL("gdi32.dll!SetStretchBltMode",dc2,3);CALL("gdi32.dll!StretchBlt",dc2,0,0,4,2,dc1,0,0,2,1,0xcc0020);
 CHECK(rd32(rd32(bits)+4)==0x112233&&rd32(rd32(bits)+8)==0x445566&&rd32(rd32(bits)+28)==0x445566);
 CHECK(CALL("gdi32.dll!SelectObject",dc1,old)==small);CALL("gdi32.dll!DeleteDC",dc1);CALL("gdi32.dll!DeleteDC",dc2);
 CALL("gdi32.dll!DeleteObject",small);CALL("gdi32.dll!DeleteObject",large);
 CHECK(CALL("user32.dll!MapVirtualKeyA",'A',0)==30);
 CHECK(CALL("user32.dll!MapVirtualKeyA",30,1)=='A');
 CHECK(CALL("user32.dll!MapVirtualKeyA",0x20,0)==57);
 CHECK(CALL("user32.dll!MapVirtualKeyA",0,0)==0);
 CHECK(CALL("user32.dll!SetWindowTextA",0x30123,text)==1);
 CHECK(CALL("user32.dll!GetWindowTextA",0x30123,buf,4)==3&&!strcmp(gstr(buf),"Bam"));
 CHECK(CALL("user32.dll!GetWindowTextA",0x30124,buf,64)==0&&!*gstr(buf));
 CHECK(CALL("gdi32.dll!GetSystemPaletteEntries",0x5200,0,256,0)==0);
 CHECK(CALL("msvcrt.dll!fwrite",text,1,5,iob+64)==5);
 CHECK(CALL("msvcrt.dll!fprintf",iob+64,gstrdup(" %s %d\n"),text,3)==9);
 for(unsigned i=0;i<sizeof legacy_calls/sizeof *legacy_calls;i++){
  unsigned none[8]={0};
  if(win32_import_implemented(legacy_calls[i].name))continue;
  CHECK(test_call(c,legacy_calls[i].name,legacy_calls[i].args,none)==legacy_calls[i].result);
 }
 // Changing the loop mode of a sound that is playing (the season-change crash).
 unsigned sound=x86_alloc(256,4),zero=0;wr32(sound+0x4c,gstrdup("data\\sounds\\Season_select.wav"));
 #define SOUND(fn,...) (c->r[ECX]=sound,test_method(c,fn,sizeof((unsigned[]){0,##__VA_ARGS__})/4-1,(unsigned[]){0,##__VA_ARGS__}+1))
 SOUND(0x10065000,zero);
 CHECK(SOUND(0x100653a0)==1);
 SOUND(0x10064eb0,1);CHECK(rd32(sound+0x48)==8);
 SOUND(0x10064eb0,0);CHECK(rd32(sound+0x48)==0);
 CHECK(SOUND(0x100653a0)==1);
 SOUND(0x10065250,zero);CHECK(SOUND(0x100653a0)==0);
 test_text(c);test_lighting();test_walking(c);test_clock(c);
 fprintf(stderr,"[selftest] %s\n",selftest_failures?"FAILED":"PASS");
 return selftest_failures!=0;
}
