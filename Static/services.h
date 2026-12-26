#include "../x86/x87.h"
#include <ctype.h>
#include <time.h>
static unsigned iob,fdivFlag,seed=1;
static void setup(void){iob=x86_alloc(32*20,16);fdivFlag=x86_alloc(4,4);}
#define A ARG(0)
#define B ARG(1)
#define C ARG(2)
#define S(i) gstr(ARG(i))
#define R(v) do{uint32_t val=(uint32_t)(v); RET_CDECL(c,val);return;}while(0)
#define F(s) if(!strcmp(n,s))
#include "format.h"
#include "files.h"
static void crt(X86*c){
 const char*n=strchr(x86_current_thunk,'!')+1;
 if(strstr(n,"_set_se_translator")){static _Thread_local unsigned translator;unsigned old=translator;translator=A;R(old);}
 F("sscanf"){const char*s=S(0),*f=S(1);int k=0;while(*f){if(isspace(*f)){f++;while(isspace(*s))s++;continue;}if(*f!=37){if(*f++!=*s++)break;continue;}f++;char*end;unsigned a=ARG(2+k);if(*f==102){double v=strtod(s,&end);wrf32(a,v);}else if(strchr("diux",*f)){long long v=strtoll(s,&end,*f==120?16:10);wr32(a,v);}else x86_fatal("sscanf %s",S(1));if(end==s)break;k++;s=end;f++;}R(k);}
 F("sprintf")R(format_args(c,S(0),8192,1));
 // The game's standard streams go to the log. Files opened by files.h are read-only.
 F("fprintf"){char buf[8192];int len=format_args(c,buf,sizeof buf,1);if(A>=iob&&A<iob+32*20)fputs(buf,stderr);else len=-1;R(len);}
 F("fwrite"){if(ARG(3)>=iob&&ARG(3)<iob+32*20)R(fwrite(M+A,B,C,stderr));R(0);}
 F("printf"){char buf[8192];int len=format_args(c,buf,sizeof buf,0);fputs(buf,stderr);R(len);}
 if(strstr(n,"_Winit@std@@")||strstr(n,"_Lockit@std@@"))R(c->r[ECX]);
 F("??0Init@ios_base@std@@QAE@XZ")R(c->r[ECX]);
 F("??1Init@ios_base@std@@QAE@XZ")R(0);
 F("??1type_info@@UAE@XZ")R(0);
 F("malloc")R(x86_alloc(A,16));
 F("??2@YAPAXI@Z")R(x86_alloc(A,16));
 F("calloc"){uint64_t sz=(uint64_t)A*B;if(sz>0x7fffffff)R(0);unsigned p=x86_alloc(sz,16);memset(M+p,0,sz);R(p);}
 if(!strcmp(n,"free")||!strcmp(n,"??3@YAXPAX@Z")){if(A)x86_free(A);R(0);}
 F("_initterm"){unsigned a=A,b=B;for(;a<b;a+=4)if(rd32(a))x86_callback(c,rd32(a),0,NULL);R(0);}
 F("__dllonexit"){unsigned first=rd32(B),last=rd32(C),sz=last-first;
 if(!first||sz+4>x86_alloc_size(first)){unsigned p=x86_alloc(sz+128,16);if(sz)memcpy(M+p,M+first,sz);if(first)x86_free(first);first=p;wr32(B,p);}
 wr32(first+sz,A);wr32(C,first+sz+4);R(A);}
 F("_onexit")R(A);
 F("_ftol"){int64_t x=trunc(fpop(c));c->r[EDX]=x>>32;R(x);}
 F("_CIacos"){ST(0)=acos(ST(0));R(0);}
 F("_CIasin"){ST(0)=asin(ST(0));R(0);}
 F("_CIpow"){double y=fpop(c);ST(0)=pow(ST(0),y);R(0);}
 F("_CIfmod"){double y=fpop(c);ST(0)=fmod(ST(0),y);R(0);}
 F("floor"){fpush(c,floor(rdf64(c->r[ESP]+4)));R(0);}
 F("rand"){seed=seed*214013+2531011;R((seed>>16)&32767);}
 F("srand"){seed=A;R(0);}
 F("time"){unsigned t=time(NULL);if(A)wr32(A,t);R(t);}
 F("_stricmp")R(strcasecmp(S(0),S(1)));
 F("_strnicmp")R(strncasecmp(S(0),S(1),C));
 F("strncmp")R(strncmp(S(0),S(1),C));
 F("strncpy"){strncpy(S(0),S(1),C);R(A);}
 F("memmove"){memmove(M+A,M+B,C);R(A);}
 F("strcspn")R(strcspn(S(0),S(1)));
 F("_strdup")R(gstrdup(S(0)));
 F("atoi")R(atoi(S(0)));
 F("strtod"){char*end=NULL;double value=strtod(S(0),&end);if(B)wr32(B,(uint8_t*)end-M);fpush(c,value);R(0);}
 F("div"){div_t result=div((int)A,(int)B);c->r[EDX]=result.rem;R(result.quot);}
 F("exit")exit((int)A);
 F("atof"){fpush(c,atof(S(0)));R(0);}
 F("isdigit")R(isdigit(A));
 F("isspace")R(isspace(A));
 if(!strcmp(n,"_strlwr")||!strcmp(n,"_strupr")){for(unsigned char*p=M+A;*p;p++)*p=n[4]=='l'?tolower(*p):toupper(*p);R(A);}
 if(!strcmp(n,"strchr")||!strcmp(n,"strrchr")||!strcmp(n,"strstr")){
 char*p=!strcmp(n,"strchr")?strchr(S(0),B):!strcmp(n,"strrchr")?strrchr(S(0),B):strstr(S(0),S(1));R(p?(uint8_t*)p-M:0);}
 files(c,n);
}
#include "platform.h"
#include "string60.h"
static unsigned resolve(const char*n){
 if(strstr(n,"?$basic_string@D")){if(strstr(n,"?npos@")){unsigned v=x86_alloc(4,4);wr32(v,-1);return v;}if(strstr(n,"?_Nullstr@"))return gstrdup("");return x86_thunk(string60,n);}
 if(!strncmp(n,"msvcp60.dll!??0Init@",20)||!strncmp(n,"msvcp60.dll!??1Init@",20))return x86_thunk(crt,n);
 if(strstr(n,"_Winit@std@@")||strstr(n,"_Lockit@std@@"))return x86_thunk(crt,n);
 F("msvcrt.dll!_iob")return iob;
 F("msvcrt.dll!_adjust_fdiv")return fdivFlag;
 if(!strncmp(n,"msvcrt.dll!",11))return x86_thunk(crt,n);
 unsigned override=platform(n);if(override)return override;
 return win32_import(n);
}
