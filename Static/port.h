// What differs between macOS and Windows outside the kit: the calls main.c and its headers use by their Mac or BSD
// names. win/system.c has the Windows side; that file alone includes windows.h, whose names clash with the kit's.
#pragma once
#ifdef _WIN32
#include <stddef.h>
#define _exit(code) port_exit(code)
#define strlcpy port_strlcpy
#define strlcat port_strlcat
#define strcasestr port_strcasestr
#define alarm port_alarm
extern _Noreturn void port_exit(int);                 // at once, without the C library's farewells
extern size_t port_strlcpy(char*,const char*,size_t),port_strlcat(char*,const char*,size_t);
extern char*port_strcasestr(const char*,const char*);
extern unsigned port_alarm(unsigned seconds);         // ends the process, as an unhandled SIGALRM does
extern void crash_install(const char*launcher),crash_stack(void);
extern void*port_sdl(const char*name);
extern int port_cores(void);
// pointer.h and menu.h define some SDL functions themselves, for the kit to call. This finds SDL's own.
#define SDL_REAL(name) port_sdl(name)
#else
#include <dlfcn.h>
#include <mach-o/dyld.h>
#include <unistd.h>
static int port_cores(void){return sysconf(_SC_NPROCESSORS_ONLN);}
#define SDL_REAL(name) dlsym(RTLD_NEXT,name)
#endif
