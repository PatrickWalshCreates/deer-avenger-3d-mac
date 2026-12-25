// The installed kit interprets GUID_Key (55728220-D33C-11CF-BFC7-444553540000)
// as a four-byte axis. Omit this optional GUID on button descriptors so
// DirectInput uses DIDFT_BUTTON and reports one byte per scan code.
static unsigned original_create_device,original_set_format,original_get_state,mouse_device;
static void set_keyboard_format(X86*c){
 unsigned fmt=B,count=rd32(fmt+16),stride=rd32(fmt+4),objects=rd32(fmt+20);
 unsigned args[]={A,fmt};
 if(count==256&&stride==16&&rd32(fmt+12)==256){
 unsigned copy=x86_alloc(24+count*stride,4);
 memcpy(M+copy,M+fmt,24);memcpy(M+copy+24,M+objects,count*stride);wr32(copy+20,copy+24);
 for(unsigned i=0;i<count;i++){
 unsigned d=copy+24+i*stride,guid=rd32(d);
 if(guid&&rd32(guid)==0x55728220&&(rd32(d+8)&12))wr32(d,0);
 }
 args[1]=copy;unsigned hr=x86_callback(c,original_set_format,2,args);x86_free(copy);W(2,hr);
 }
 W(2,x86_callback(c,original_set_format,2,args));
}
// DIMOUSESTATE begins with the relative X and Y. Scripted headless input has no SDL motion,
// so those runs keep the kit's values.
static void get_device_state(X86*c){
 unsigned args[]={A,B,C},hr=x86_callback(c,original_get_state,3,args);
 if(!hr&&A==mouse_device&&B>=16&&!host_headless()){int motion[2];motion_read(motion);wr32(C,motion[0]);wr32(C+4,motion[1]);}
 W(3,hr);
}
static void create_device(X86*c){
 unsigned args[]={A,B,C,ARG(3)};
 unsigned hr=x86_callback(c,original_create_device,4,args);
 if(!hr&&rd32(B)==0x6f1d2b61&&!original_set_format){
 unsigned slot=rd32(rd32(C))+11*4;
 original_set_format=rd32(slot);wr32(slot,x86_thunk(set_keyboard_format,"DA3!SetDataFormat"));
 }
 if(!hr&&rd32(B)==0x6f1d2b60)mouse_device=rd32(C);
 if(!hr&&!original_get_state){
 unsigned slot=rd32(rd32(C))+9*4;
 original_get_state=rd32(slot);wr32(slot,x86_thunk(get_device_state,"DA3!GetDeviceState"));
 }
 W(4,hr);
}
static void direct_input(X86*c){
 unsigned args[]={A,B,C,ARG(3)};
 unsigned hr=x86_callback(c,win32_import("dinput.dll!DirectInputCreateA"),4,args);
 if(!hr&&!original_create_device){
 unsigned slot=rd32(rd32(C))+3*4;
 original_create_device=rd32(slot);wr32(slot,x86_thunk(create_device,"DA3!CreateDevice"));
 }
 W(4,hr);
}
