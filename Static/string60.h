// VC6 basic_string<char> has an allocator byte, pointer, length and capacity.
// The byte preceding the buffer counts additional owners.
static void dropstr(unsigned p){
 if(!p)return;
 if(!M[p-1]||M[p-1]==255)x86_free(p-1);else --M[p-1];
}
static void string60(X86*c){
 const char*n=strchr(x86_current_thunk,'!')+1;
 unsigned t=c->r[ECX],p=rd32(t+4),len=rd32(t+8),cap=rd32(t+12);
 if(!strncmp(n,"?_Eos@",6)){if(A>cap)x86_fatal("string capacity");wr32(t+8,A);if(p)M[p+A]=0;W(1,0);}
 if(!strncmp(n,"?_Tidy@",7)||n[2]=='1'){
 if(n[2]=='1'||A)dropstr(p);
 memset(M+t+4,0,12);W(n[2]=='1'?0:1,0);}
 int ctor=!strncmp(n,"??0",3),split=!strncmp(n,"?_Split@",8),grow=!strncmp(n,"?_Grow@",7);
 unsigned src=p,size=len,args=0;
 if(ctor){p=0;args=strstr(n,"@PBD")?2:1;src=args==2?A:rd32(A+4);size=args==2?strlen(S(0)):rd32(A+8);}
 else if(grow){if(!A){if(B){dropstr(p);memset(M+t+4,0,12);}else{wr32(t+8,0);if(p)*gstr(p)=0;}W(2,0);}
 if(cap>=A&&p&&!M[p-1])W(2,1);
 args=2;}
 else if(!strncmp(n,"?assign@",8)){
 if(strstr(n,"@PBDI")){args=2;src=A;size=B;}
 else{args=3;src=rd32(A+4)+B;size=rd32(A+8);if(B>size)x86_fatal("string offset");size-=B;if(C<size)size=C;}}
 else if(!split)x86_fatal("string %s",n);
 cap=grow&&A>size?A:size;
 if(cap>0x10000000)x86_fatal("string allocation");
 unsigned q=x86_alloc(cap+2,16)+1;M[q-1]=0;if(size)memcpy(M+q,M+src,size);M[q+size]=0;
 dropstr(p);wr32(t+4,q);wr32(t+8,size);wr32(t+12,cap);W(args,grow?1:t);
}
