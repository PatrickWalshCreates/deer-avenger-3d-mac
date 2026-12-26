#include "text.h"
// gdi.h
static unsigned create_font(int height,int weight,int italic,const char*face),set_text(unsigned dc,int what,unsigned value),swap_color(unsigned c);
static void fill_rect(unsigned dc,const int*r,unsigned color),text_out(unsigned dc,int x,int y,const char*s,int len,const int*clip);
static TextSize measure(unsigned dc,const char*s,int len);
static int draw_text(unsigned dc,const char*s,int len,unsigned rect,unsigned flags);
static unsigned load_bitmap(unsigned module,unsigned id),create_dc(void),select_object(unsigned dc,unsigned object);
static unsigned create_dib(unsigned info,unsigned pixels_out);
static void delete_dc(unsigned dc),delete_object(unsigned object),stretch_blt(unsigned dc,int x,int y,int w,int h,unsigned from,int sx,int sy,int sw,int sh,unsigned rop);
static char*atoms[1024];static unsigned atomcount;
static void combo(X86*c);
// Set 1 scan codes for the virtual keys that have one (MapVirtualKeyA).
static unsigned map_key(unsigned code,unsigned type){
 static const unsigned char scan[256]={[8]=14,[9]=15,[13]=28,[16]=42,[17]=29,[18]=56,[19]=69,[20]=58,[27]=1,[32]=57,
  [33]=73,[34]=81,[35]=79,[36]=71,[37]=75,[38]=72,[39]=77,[40]=80,[45]=82,[46]=83,
  ['0']=11,['1']=2,3,4,5,6,7,8,9,10,
  ['A']=30,48,46,32,18,33,34,35,23,36,37,38,50,49,24,25,16,19,31,20,22,47,17,45,21,44,
  [96]=82,79,80,81,75,76,77,71,72,73,55,78,[109]=74,83,53,
  [112]=59,60,61,62,63,64,65,66,67,68,87,88,[144]=69,70,
  [186]=39,13,51,12,52,53,41,[219]=26,43,27,40};
 if(type==0)return code<256?scan[code]:0;
 if(type==1&&code)for(unsigned k=0;k<256;k++)if(scan[k]==code)return k;
 if(type==2)return code<128?code:0;
 return 0;
}
// Text of windows other than the game's own, such as the Controllers.dll entry box.
static struct {unsigned hwnd;char text[256];} titles[16];
static char*title(unsigned hwnd,int create){
 for(int i=0;i<16;i++)if(hwnd&&titles[i].hwnd==hwnd)return titles[i].text;
 if(create&&hwnd)for(int i=0;i<16;i++)if(!titles[i].hwnd){titles[i].hwnd=hwnd;return titles[i].text;}
 return NULL;
}
static void win(X86*c){
 const char*n=strchr(x86_current_thunk,'!')+1;
 #define W(count,result) do{unsigned value=(result);RET(c,count,value);return;}while(0)
 F("RegCreateKeyExA")W(9,5);
 F("DialogBoxParamA"){if(B!=101)W(5,2);unsigned cb=ARG(3),a[]={0x10020,0x110,0,ARG(4)};x86_callback(c,cb,4,a);a[1]=0x111;a[2]=1;x86_callback(c,cb,4,a);W(5,1);}
 F("GlobalReAlloc"){realloc_local(c);return;}
 if(!strcmp(n,"RegisterWindowMessageA")||!strcmp(n,"GlobalAddAtomA")||!strcmp(n,"GlobalFindAtomA")){
 if(A<65536)W(1,A);
 for(unsigned j=0;j<atomcount;j++)if(!strcasecmp(atoms[j],S(0)))W(1,0xc000+j);
 if(atomcount==1024||!strcmp(n,"GlobalFindAtomA"))W(1,0);
 atoms[atomcount++]=strdup(S(0));W(1,0xbfff+atomcount);}
 F("GlobalGetAtomNameA"){if(A-0xc000>=atomcount)W(3,0);W(3,strlcpy(S(1),atoms[A-0xc000],C));}
 F("GlobalDeleteAtom")W(1,0);
 F("GlobalSize")W(1,x86_alloc_size(A));
 F("GlobalFlags")W(1,0);
 F("GlobalHandle")W(1,A);
 F("LocalLock")W(1,A);
 F("LocalUnlock")W(1,0);
 F("lstrcpyA"){strcpy(S(0),S(1));W(2,A);}
 F("lstrcatA"){strcat(S(0),S(1));W(2,A);}
 F("lstrcmpiA")W(2,strcasecmp(S(0),S(1)));
 F("lstrcmpA")W(2,strcmp(S(0),S(1)));
 F("lstrlenA")W(1,A?strlen(S(0)):0);
 F("lstrcpynA"){strlcpy(S(0),S(1),C);W(3,A);}
 F("GetSystemDirectoryA"){const char*dir="C:\\WINDOWS\\SYSTEM";if(B<=strlen(dir))W(2,strlen(dir)+1);strcpy(S(0),dir);W(2,strlen(dir));}
 F("GetProfileIntA")W(3,C);
 F("IsWindow")W(1,A==win32_main_hwnd);
 F("InvalidateRect")W(3,1);
 F("GetSystemPaletteUse")W(1,1);
 F("GetTopWindow")W(1,0);
 F("GetWindow")W(2,0);
 F("IsWindowVisible")W(1,A==win32_main_hwnd);
 F("GetProcessVersion")W(1,0x40000);
 F("IsBadReadPtr")W(2,A<65536||B>UINT32_MAX-A);
 F("IsBadWritePtr")W(2,A<65536||B>UINT32_MAX-A);
 F("MulDiv")W(3,C?llround((int)A*(double)(int)B/(int)C):-1);
 F("CoInitialize")W(1,0);
 F("CoUninitialize")W(0,0);
 F("CoCreateInstance"){wr32(ARG(4),0);W(5,0x80040154);}
 F("GetDC")W(1,0x5200);
 F("GetSysColor")W(1,0xc0c0c0);
 F("GetSysColorBrush")W(1,A+1);
 F("GetMenuCheckMarkDimensions")W(0,0x000d000d);
 F("LoadAcceleratorsA")W(2,0);
 F("TranslateAcceleratorA")W(3,0);
 F("GetFocus")W(0,win32_main_hwnd);
 F("GetCapture")W(0,0);
 F("ClipCursor")W(1,1);
 F("CopyRect"){memcpy(M+A,M+B,16);W(2,1);}
 F("SetRect"){for(int i=0;i<4;i++)wr32(A+4*i,ARG(i+1));W(5,1);}
 F("PtInRect")W(3,(int)B>=(int)rd32(A)&&(int)B<(int)rd32(A+8)&&(int)C>=(int)rd32(A+4)&&(int)C<(int)rd32(A+12));
 F("RegisterClassExA"){unsigned ptr=A+4;W(1,x86_callback(c,win32_import("user32.dll!RegisterClassA"),1,&ptr));}
 F("GetModuleFileNameA"){for(Module*m=modules;m->file;m++)if(!A||m->base==A)W(3,snprintf(S(1),C,"C:\\CDDATA\\%s",m->file));W(3,0);}
 F("EnumDisplaySettingsA"){if(B&&B<0xfffffffe)W(3,0);wr32(C+40,0x1c0000);wr32(C+104,32);wr32(C+108,1024);wr32(C+112,768);W(3,1);}
 F("MoveWindow")W(6,1);
 // The host shows a borderless 640x480 picture at the origin, as GetClientRect reports.
 F("GetWindowRect"){if(!A||!B)W(2,0);wr32(B,0);wr32(B+4,0);wr32(B+8,640);wr32(B+12,480);W(2,1);}
 // CK2 mostly notifies the Virtools editor, which has no window here. Those return 0, as on Windows.
 F("SendMessageA"){
 if(!A||A!=win32_main_hwnd)W(4,0);
 unsigned msg=x86_alloc(28,4),fields[]={A,B,C,ARG(3),0,0,0};memcpy(M+msg,fields,28);
 unsigned result=x86_callback(c,win32_import("user32.dll!DispatchMessageA"),1,&msg);x86_free(msg);W(4,result);}
 F("MapVirtualKeyA")W(2,map_key(A,B));
 F("SetWindowTextA"){char*t=title(A,1);if(t)strlcpy(t,B?S(1):"",256);W(2,1);}
 F("GetWindowTextA"){char*t=title(A,0);if(!B||(int)C<=0)W(3,0);strlcpy(S(1),t?t:"",C);W(3,strlen(S(1)));}
 F("GetSystemPaletteEntries")W(4,0);
 F("EndDialog")W(2,1);
 F("GetDlgItem")W(2,0x30000+B);
 F("SetDlgItemTextA")W(3,1);
 F("GetDlgItemTextA")W(4,strlcpy(S(2),getenv("DA3_PLAYER")?getenv("DA3_PLAYER"):"Bambo",ARG(3)));
 F("CheckDlgButton")W(3,1);
 F("EnableWindow")W(2,1);
 F("SendDlgItemMessageA"){combo(c);return;}
 F("GetObjectA"){if(A<0x21000000||B<24)W(3,0);memcpy(M+C,M+A,24);W(3,24);}
 F("DeleteObject"){delete_object(A);W(1,A!=0);}
 F("LoadImageA")W(6,C?0:load_bitmap(A,B));
 static unsigned windowLongs[64];
 F("SetWindowLongA"){unsigned prev=windowLongs[B&63];windowLongs[B&63]=C;W(3,prev);}
 F("GetWindowLongA")W(2,windowLongs[B&63]);
 F("SetParent")W(2,0);
 F("GetParent")W(1,0);
 F("SetForegroundWindow")W(1,1);
 F("BringWindowToTop")W(1,1);
 F("BitBlt"){stretch_blt(A,B,C,ARG(3),ARG(4),ARG(5),ARG(6),ARG(7),ARG(3),ARG(4),ARG(8));W(9,1);}
 F("StretchBlt"){stretch_blt(A,B,C,ARG(3),ARG(4),ARG(5),ARG(6),ARG(7),ARG(8),ARG(9),ARG(10));W(11,1);}
 F("SetStretchBltMode")W(2,1);
 F("DeleteDC"){delete_dc(A);W(1,1);}
 F("SetBkMode")W(2,set_text(A,2,B));
 F("SetTextColor")W(2,set_text(A,0,B));
 F("TextOutA"){text_out(A,B,C,S(3),ARG(4),NULL);W(5,1);}
 F("CreateDIBSection")W(6,create_dib(B,ARG(3)));
 F("CreateCompatibleDC")W(1,create_dc());
 F("SelectObject")W(2,select_object(A,B));
 F("CreateFontA")W(14,create_font(A,ARG(4),ARG(5),ARG(13)?S(13):""));
 F("CreateFontIndirectA")W(1,create_font(rd32(A),rd32(A+16),M[A+20],gstr(A+28)));
 F("GetTextExtentPoint32A"){TextSize t=measure(A,S(1),C);wr32(ARG(3),t.width);wr32(ARG(3)+4,t.height);W(4,1);}
 F("SetBkColor")W(2,set_text(A,1,B));
 F("GetTextMetricsA"){TextSize t=measure(A,"x",1),wide=measure(A,"W",1);memset(M+B,0,56);wr32(B,t.height);wr32(B+4,t.ascent);wr32(B+8,t.height-t.ascent);wr32(B+20,t.width);wr32(B+24,wide.width);W(2,1);}
 F("CreateSolidBrush")W(1,0x1000000|(A&0xffffff));
 F("FillRect"){int r[4];memcpy(r,M+B,16);if(C>>24==1)fill_rect(A,r,swap_color(C));W(3,1);}
 F("PatBlt")W(6,1);
 F("DrawTextA")W(5,draw_text(A,S(1),C,ARG(3),ARG(4)));
 // Dots per inch: the engine sizes its fonts with it, and the kit answers 0.
 F("GetDeviceCaps"){if(B==88||B==90)W(2,96);unsigned a[]={A,B};W(2,x86_callback(c,win32_import("gdi32.dll!GetDeviceCaps"),2,a));}
 F("SetTextAlign")W(2,0);
 F("GetExitCodeThread"){unsigned args[]={A,0};unsigned status=x86_callback(c,win32_import("kernel32.dll!WaitForSingleObject"),2,args);wr32(B,status==258?259:0);W(2,status!=UINT32_MAX);}
 F("WindowFromPoint")W(2,win32_main_hwnd);
 F("IsChild")W(2,0);
 F("GetActiveWindow")W(0,win32_main_hwnd);
 F("GetForegroundWindow")W(0,win32_main_hwnd);
 F("MapWindowPoints")W(4,0);
 F("GetKeyState")W(1,0);
 F("GetKeyboardState"){memset(M+A,0,256);W(1,1);}
 x86_fatal("platform %s from %08x",n,rd32(c->r[ESP]));
}
#include "dialog.h"
