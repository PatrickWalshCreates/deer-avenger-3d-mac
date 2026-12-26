// A crash used to close the window without a word. In the app, a fatal signal now replaces
// this process with the launcher, which explains what happened and offers the log.
#include <signal.h>
#include <execinfo.h>
#define LAUNCHER_ID "deeravenger3dmac.launcher"
static char crash_launcher[4096];
static void crash_handler(int sig){
 signal(sig,SIG_DFL);
 alarm(5); // give up rather than hang if the backtrace deadlocks
 static const char note[]="\n[crash] fatal signal, host backtrace:\n";
 write(2,note,sizeof note-1);
 void*frames_[64];backtrace_symbols_fd(frames_,backtrace(frames_,64),2);
 alarm(0);
 sigset_t all;sigfillset(&all);pthread_sigmask(SIG_UNBLOCK,&all,NULL);
 execl(crash_launcher,crash_launcher,"--crashed",(char*)NULL);
 // macOS runs a new download from a temporary place, which is gone once the launcher has closed.
 execl("/usr/bin/open","open","-b",LAUNCHER_ID,"--args","--crashed",(char*)NULL);
 raise(sig);
}
// Signal stacks belong to one thread, so the game thread calls this too. Without one, a
// stack overflow could not be reported.
static void crash_stack(void){
 stack_t s={.ss_size=65536};s.ss_sp=malloc(s.ss_size);
 if(s.ss_sp)sigaltstack(&s,NULL);
}
static void crash_install(const char*launcher){
 if(strlcpy(crash_launcher,launcher,sizeof crash_launcher)>=sizeof crash_launcher)return;
 crash_stack();
 struct sigaction a={.sa_handler=crash_handler,.sa_flags=SA_ONSTACK};sigemptyset(&a.sa_mask);
 int signals[]={SIGABRT,SIGSEGV,SIGBUS,SIGILL,SIGFPE,SIGTRAP};
 for(unsigned i=0;i<sizeof signals/sizeof *signals;i++)sigaction(signals[i],&a,NULL);
}
