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
 fprintf(stderr,"[selftest] %s\n",selftest_failures?"FAILED":"PASS");
 return selftest_failures!=0;
}
