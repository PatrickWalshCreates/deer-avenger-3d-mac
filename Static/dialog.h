static void combo(X86*c){
 static struct Combo{unsigned count,index,data[128];} boxes[3];
 if(B<1000||B>1002)W(5,-1);
 struct Combo*box=boxes+B-1000;
 unsigned i=ARG(3),v=ARG(4);
 switch(C){
 case 13:W(5,strlcpy(gstr(v),getenv("DA3_PLAYER")?getenv("DA3_PLAYER"):"Bambo",i));
 case 0x14b:memset(box,0,sizeof *box);W(5,0);
 case 0x143:W(5,box->count<128?box->count++:-1);
 case 0x147:W(5,box->index);
 case 0x14e:W(5,i<box->count?(box->index=i):-1);
 case 0x150:W(5,i<box->count?box->data[i]:-1);
 case 0x151:if(i<box->count)box->data[i]=v;W(5,0);
 default:W(5,0);
 }
}
