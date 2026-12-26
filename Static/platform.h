static void realloc_local(X86*c){
 unsigned old=A,len=B,size=x86_alloc_size(old);
 if(size>=len){RET(c,3,old);return;}
 unsigned p=x86_alloc(len,16);if(size){memcpy(M+p,M+old,size);x86_free(old);}
 if(C&64)memset(M+p+size,0,len-size);
 RET(c,3,p);
}
#include "windows.h"
#include "legacy.h"
static void load_library(X86*c){
 if(strcasestr(S(0),"Vx3D_GLR"))W(1,0);
 if(strcasestr(S(0),"oglrmd30"))W(1,0);
 unsigned path=A;W(1,x86_callback(c,win32_import("kernel32.dll!LoadLibraryA"),1,&path));
}
#include "draw.h"
static void proc_address(X86*c){
 for(Module*m=modules;m->file;m++)if(m->base==A&&A!=0x10000000)W(2,win32_module_proc(A,B));
 unsigned a[]={A,B};W(2,x86_callback(c,win32_import("kernel32.dll!GetProcAddress"),2,a));
}
#include "input.h"
static unsigned platform(const char*n){
 F("dinput.dll!DirectInputCreateA")return x86_thunk(direct_input,"DA3!DirectInputCreateA");
 F("advapi32.dll!RegCreateKeyExA")return x86_thunk(win,n);
 F("kernel32.dll!GetProcAddress")return x86_thunk(proc_address,"DA3!GetProcAddress");
 F("ddraw.dll!DirectDrawCreate")return x86_thunk(create_draw,"DA3!DirectDrawCreate");
 F("kernel32.dll!LoadLibraryA")return x86_thunk(load_library,"DA3!LoadLibraryA");
 F("kernel32.dll!GetModuleFileNameA")return x86_thunk(win,n);
 F("kernel32.dll!LocalReAlloc")return x86_thunk(realloc_local,n);
 // The kit answers these two with the wrong stack size, which silently loses the caller's registers.
 if(!strcmp(n,"gdi32.dll!StretchBlt")||!strcmp(n,"gdi32.dll!SetStretchBltMode"))return x86_thunk(win,n);
 if(!strcmp(n,"gdi32.dll!GetDeviceCaps"))return x86_thunk(win,n);
 if(is_legacy(n)&&!win32_import_implemented(n))return x86_thunk(legacy,n);
 if((!strncmp(n,"kernel32.",9)||!strncmp(n,"user32.",7)||!strncmp(n,"ole32.",6)||!strncmp(n,"gdi32.",6))&&!win32_import_implemented(n))return x86_thunk(win,n);
 return 0;
}
