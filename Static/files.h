#include <dirent.h>
#include <fnmatch.h>
static FILE*streams[128];static DIR*dirs[64];static char masks[64][256],folders[64][1200];
// Windows hands out guest memory a page at a time, when it is first touched. A read into it is no touch, and fails.
static size_t guest_read(uint32_t to,size_t size,size_t count,FILE*f){
#ifdef _WIN32
 for(uint64_t end=to+(uint64_t)size*count,p=to;p<end;p=(p|4095)+1)(void)*(volatile uint8_t*)(M+p);
#endif
 return fread(M+to,size,count,f);
}
static int findnext(unsigned i,unsigned p){
 struct dirent*e;
 while(i<64&&dirs[i]&&(e=readdir(dirs[i]))){
  if(fnmatch(masks[i],e->d_name,FNM_CASEFOLD))continue;
  char path[2400];struct stat about;snprintf(path,sizeof path,"%s/%s",folders[i],e->d_name);
  memset(M+p,0,280);wr32(p,!stat(path,&about)&&S_ISDIR(about.st_mode)?16:0);strlcpy(gstr(p+20),e->d_name,260);return 0;
 }
 return -1;
}
static void files(X86*c,const char*n){
 F("_getcwd"){strlcpy(S(0),win32_get_cwd(),B);R(A);}
 F("_splitpath"){
  const char*s=S(0),*file=s,*dot=NULL;
  if(B)*S(1)=0;
  if(s[0]&&s[1]==':'){if(B){memcpy(S(1),s,2);S(1)[2]=0;}s+=2;}
  file=s;for(const char*k=s;*k;k++)if(*k=='/'||*k=='\\')file=k+1;
  dot=strrchr(file,'.');if(!dot)dot=file+strlen(file);
  if(C)strlcpy(S(2),s,file-s+1);
  if(ARG(3))strlcpy(S(3),file,dot-file+1);
  if(ARG(4))strcpy(S(4),dot);
  R(0);
 }
 F("_makepath"){
  char tmp[1024]="";if(B&&*S(1))snprintf(tmp,sizeof tmp,"%c:",*S(1));
  if(C&&*S(2)){strlcat(tmp,S(2),sizeof tmp);if(!strchr("/\\",tmp[strlen(tmp)-1]))strlcat(tmp,"\\",sizeof tmp);}
  if(ARG(3))strlcat(tmp,S(3),sizeof tmp);
  if(ARG(4)&&*S(4)){if(*S(4)!='.')strlcat(tmp,".",sizeof tmp);strlcat(tmp,S(4),sizeof tmp);}
  strcpy(S(0),tmp);R(0);
 }
 F("_findfirst"){
  char dir[1024],path[1200];strlcpy(dir,S(0),sizeof dir);
  for(char*k=dir;*k;k++)if(*k=='/')*k='\\';
  char*mask=strrchr(dir,'\\');if(mask){*mask++=0;}else {mask=S(0);strcpy(dir,".");}
  if(!win32_host_path(dir,path,sizeof path))R(-1);
  for(unsigned i=1;i<64;i++)if(!dirs[i]){
   fprintf(stderr,"[find] %s -> %s\n",S(0),path);
   dirs[i]=opendir(path);if(!dirs[i])R(-1);
   strlcpy(folders[i],path,sizeof folders[i]);strlcpy(masks[i],!strcmp(mask,"*.*")?"*":mask,256);
   if(!findnext(i,B))R(i);
   closedir(dirs[i]);dirs[i]=NULL;R(-1);
  }R(-1);
 }
 F("_findnext")R(findnext(A,B));
 F("_findclose"){if(A<64&&dirs[A]){closedir(dirs[A]);dirs[A]=NULL;}R(0);}
 F("fopen"){
  fprintf(stderr,"[open] %s %s\n",S(0),S(1));
  char path[1200];if(!win32_host_path(S(0),path,sizeof path)||strpbrk(S(1),"wa+"))R(0);
  for(int i=1;i<128;i++)if(!streams[i]){streams[i]=fopen(path,"rb");R(streams[i]?i:0);}R(0);
 }
 F("fread")R(ARG(3)<128&&streams[ARG(3)]?guest_read(A,B,C,streams[ARG(3)]):0);
 F("ftell")R(A<128&&streams[A]?ftell(streams[A]):-1);
 F("fseek")R(A<128&&streams[A]?fseek(streams[A],(int)B,C):-1);
 F("fclose"){if(A<128&&streams[A]){fclose(streams[A]);streams[A]=NULL;}R(0);}
 x86_fatal("CRT %s at %08x",n,rd32(c->r[ESP]));
}
