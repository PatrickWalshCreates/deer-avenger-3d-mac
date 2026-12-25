// The MSVC copy routine has computed branches into the middle of instructions.
void f_00409490(X86*c){memmove(M+A,M+B,C);R(A);}
void f_004075a7(X86*c){R(format_args(c,S(0),16384,1));}
void f_00407110(X86*c){char line[2048];int len=format_args(c,line,sizeof line,0);fprintf(stderr,"[DA3] %s\n",line);R(len);}
extern void f_100596e0(X86*);
static void trace_pick(X86*c){
 unsigned x=A,y=B,from=rd32(c->r[ESP]);
 f_100596e0(c);
 unsigned obj=c->r[EAX];
 if(from==0x403ab0||frames%30==0)fprintf(stderr,"[pick] %x %u,%u -> %x %s\n",from,x,y,obj,obj&&rd32(obj+8)?gstr(rd32(obj+8)):"-");
}
