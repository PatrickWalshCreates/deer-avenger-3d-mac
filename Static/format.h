static int format_args(X86*c,char*out,int cap,int start){
 const char*f=S(start);int i=start+1,pos=0;
 while(*f && pos<cap-1){
  if(*f!='%'){out[pos++]=*f++;continue;}
  const char*from=f++;
  if(*f=='%'){out[pos++]=*f++;continue;}
  while(*f&&strchr("0123456789.+- #",*f))f++;
  int len=f-from;
  if(*f=='l'||*f=='h')f++;
  if(!*f||len>26)x86_fatal("format %s",from);
  char spec[32];memcpy(spec,from,len);spec[len]=*f++;spec[len+1]=0;
  int k;unsigned p=ARG(i);i++;
  switch(spec[len]){
   case 's':k=snprintf(out+pos,cap-pos,spec,p?gstr(p):"(null)");break;
   case 'i':case 'x':case 'X':case 'c':case 'd':case 'u':case 'o':k=snprintf(out+pos,cap-pos,spec,p);break;
   case 'g':case 'f':case 'e':case 'E':k=snprintf(out+pos,cap-pos,spec,rdf64(c->r[ESP]+4*i));i++;break;
   default:x86_fatal("unsupported format %s",spec);
  }
  if(k<0||k>=cap-pos)x86_fatal("format too long");
  pos+=k;
 }
 out[pos]=0;return pos;
}
