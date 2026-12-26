// The Windows side of port.h: small BSD functions, SDL's own entry points, and what happens when the game crashes.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <ctype.h>
#include <io.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

size_t port_strlcpy(char*to,const char*from,size_t size){
 size_t n=strlen(from);
 if(size){size_t k=n<size?n:size-1;memcpy(to,from,k);to[k]=0;}
 return n;
}
size_t port_strlcat(char*to,const char*from,size_t size){
 size_t n=strnlen(to,size);return n==size?n+strlen(from):n+port_strlcpy(to+n,from,size-n);
}
char*port_strcasestr(const char*s,const char*find){
 size_t n=strlen(find);
 for(;;s++){if(!_strnicmp(s,find,n))return (char*)s;if(!*s)return NULL;}
}
int port_cores(void){SYSTEM_INFO i;GetSystemInfo(&i);return i.dwNumberOfProcessors;}
_Noreturn void port_exit(int code){fflush(NULL);TerminateProcess(GetCurrentProcess(),code);for(;;)Sleep(INFINITE);}
static DWORD WINAPI ring(void*ms){
 Sleep((DWORD)(ULONG_PTR)ms);static const char note[]="\n[alarm] out of time\n";_write(2,note,sizeof note-1);
 TerminateProcess(GetCurrentProcess(),142);return 0;
}
unsigned port_alarm(unsigned seconds){if(seconds)CloseHandle(CreateThread(NULL,0,ring,(void*)(ULONG_PTR)(seconds*1000),0,NULL));return 0;}

void*port_sdl(const char*name){
 void*p=(void*)GetProcAddress(GetModuleHandleA("SDL3.dll"),name);
 if(!p){fprintf(stderr,"[port] fatal: SDL3.dll has no %s\n",name);abort();}
 return p;
}

// A crash used to close the window without a word. In a built game it now opens the launcher, which explains what
// happened and offers the log.
static char crash_launcher[4096];static int crash_reopen;
static void crash_note(const char*text){fputs(text,stderr);fflush(stderr);}
static void crash_line(const void*address){
 char line[MAX_PATH+64],path[MAX_PATH]="?";HMODULE module=NULL;
 GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,(const char*)address,&module);
 if(module)GetModuleFileNameA(module,path,sizeof path);
 const char*name=strrchr(path,'\\');
 snprintf(line,sizeof line,"%s+0x%llx\n",name?name+1:path,(unsigned long long)((const char*)address-(const char*)module));crash_note(line);
}
static _Noreturn void crashed(unsigned code,const void*at){
 static volatile LONG once;
 if(InterlockedExchange(&once,1))Sleep(INFINITE); // another thread is at it
 char line[80];snprintf(line,sizeof line,"\n[crash] fatal error %08x, host backtrace:\n",code);crash_note(line);
 if(at)crash_line(at);
 void*frames[64];int n=CaptureStackBackTrace(0,64,frames,NULL);
 for(int i=0;i<n;i++)crash_line(frames[i]);
 if(crash_reopen){
  const char*tries[]={crash_launcher,"%LOCALAPPDATA%\\Programs\\Deer Avenger 3D\\Deer Avenger 3D.exe"};
  for(int i=!*crash_launcher;i<2;i++){
   char path[4096],command[4200];if(!ExpandEnvironmentStringsA(tries[i],path,sizeof path))continue;
   snprintf(command,sizeof command,"\"%s\" --crashed",path);
   STARTUPINFOA start={.cb=sizeof start};PROCESS_INFORMATION made;
   AllowSetForegroundWindow(ASFW_ANY);
   if(CreateProcessA(path,command,NULL,NULL,FALSE,0,NULL,NULL,&start,&made))break;
  }
 }
 TerminateProcess(GetCurrentProcess(),code);for(;;)Sleep(INFINITE);
}
static LONG WINAPI unhandled(EXCEPTION_POINTERS*e){crashed(e->ExceptionRecord->ExceptionCode,e->ExceptionRecord->ExceptionAddress);}
static void aborted(int sig){crashed(3,NULL);}
// Room to report a stack overflow. It belongs to one thread, so the game thread calls this too.
void crash_stack(void){ULONG size=65536;SetThreadStackGuarantee(&size);}
// launcher: the program to open ("" for where it is normally installed), or NULL to only write the log.
void crash_install(const char*launcher){
 if(launcher){port_strlcpy(crash_launcher,launcher,sizeof crash_launcher);crash_reopen=1;}
 crash_stack();SetErrorMode(SEM_FAILCRITICALERRORS|SEM_NOGPFAULTERRORBOX);
 _set_abort_behavior(0,_WRITE_ABORT_MSG|_CALL_REPORTFAULT);
 SetUnhandledExceptionFilter(unhandled);signal(SIGABRT,aborted);
}
