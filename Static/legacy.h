// Windows devices this port does not have: MIDI synth, CD audio, AVI playback, ACM codecs.
// Each call reports the documented "not available" result, so the game takes its own
// fallback instead of stopping on a missing import. Argument counts matter: these are
// stdcall, so a wrong count corrupts the guest stack. Static/calls-test.sh checks them.
static const struct Legacy {const char *name;int args;unsigned result;} legacy_calls[]={
 // MMSYSERR_NODRIVER for opening, MMSYSERR_INVALHANDLE for anything using a stream
 {"winmm.dll!midiStreamOpen",6,6},
 {"winmm.dll!midiStreamClose",1,5},
 {"winmm.dll!midiStreamOut",3,5},
 {"winmm.dll!midiStreamPause",1,5},
 {"winmm.dll!midiStreamPosition",3,5},
 {"winmm.dll!midiStreamProperty",3,5},
 {"winmm.dll!midiStreamRestart",1,5},
 {"winmm.dll!midiStreamStop",1,5},
 {"winmm.dll!midiOutPrepareHeader",3,5},
 {"winmm.dll!midiOutUnprepareHeader",3,5},
 {"winmm.dll!midiOutReset",1,5},
 // mmioOpenA returns no handle. The rest report MMSYSERR_INVALHANDLE, or -1 for reads and seeks.
 {"winmm.dll!mmioOpenA",3,0},
 {"winmm.dll!mmioClose",2,5},
 {"winmm.dll!mmioDescend",4,5},
 {"winmm.dll!mmioAscend",3,5},
 {"winmm.dll!mmioRead",3,0xffffffff},
 {"winmm.dll!mmioSeek",3,0xffffffff},
 {"winmm.dll!mmioAdvance",3,5},
 {"winmm.dll!mmioGetInfo",3,5},
 {"winmm.dll!mmioSetInfo",3,5},
 // CD audio: MCIERR_INVALID_DEVICE_ID
 {"winmm.dll!mciSendCommandA",4,257},
 {"winmm.dll!mciGetDeviceIDA",1,0},
 // ACM: ACMERR_NOTPOSSIBLE for opening, MMSYSERR_INVALHANDLE afterwards
 {"msacm32.dll!acmStreamOpen",8,512},
 {"msacm32.dll!acmStreamClose",2,5},
 {"msacm32.dll!acmStreamConvert",3,5},
 {"msacm32.dll!acmStreamPrepareHeader",3,5},
 {"msacm32.dll!acmStreamUnprepareHeader",3,5},
 {"msacm32.dll!acmStreamSize",4,5},
 // AVI: AVIERR_FILEOPEN
 {"avifil32.dll!AVIFileInit",0,0},
 {"avifil32.dll!AVIFileExit",0,0},
 {"avifil32.dll!AVIStreamOpenFromFileA",6,0x8004406f},
 {"avifil32.dll!AVIStreamGetFrameOpen",2,0},
 {"avifil32.dll!AVIStreamGetFrame",2,0},
 {"avifil32.dll!AVIStreamGetFrameClose",1,0},
 {"avifil32.dll!AVIStreamLength",1,0xffffffff},
 {"avifil32.dll!AVIStreamStart",1,0xffffffff},
 {"avifil32.dll!AVIStreamRelease",1,0},
 // CO_E_CLASSSTRING: the WMA reader cannot find its codec
 {"ole32.dll!CLSIDFromString",2,0x800401f3},
};
static void legacy(X86*c){
 static unsigned char logged[sizeof legacy_calls/sizeof *legacy_calls];
 for(unsigned i=0;i<sizeof legacy_calls/sizeof *legacy_calls;i++)if(!strcmp(x86_current_thunk,legacy_calls[i].name)){
  if(!logged[i]){logged[i]=1;fprintf(stderr,"[not available] %s\n",x86_current_thunk);}
  RET(c,legacy_calls[i].args,legacy_calls[i].result);return;
 }
 x86_fatal("legacy call %s",x86_current_thunk);
}
static int is_legacy(const char*n){
 for(unsigned i=0;i<sizeof legacy_calls/sizeof *legacy_calls;i++)if(!strcmp(n,legacy_calls[i].name))return 1;
 return 0;
}
