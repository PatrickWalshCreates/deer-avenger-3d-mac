#import <AVFoundation/AVFoundation.h>
@interface DA3Voice:NSObject
@property(strong) AVAudioPlayer *player;
@property float gain,pan,rate;
@property BOOL paused,loop;
@property double end;
@end
@implementation DA3Voice
-(instancetype)init{if((self=[super init])){_gain=1;_rate=1;}return self;}
@end

static _Atomic float master=1; // the F1 menu's volume; it may change on another thread
void sound_volume(float v){master=v;}

unsigned sound_command(unsigned object,const char *path,int op,float v,int loop,int silent){
 @autoreleasepool {
 static NSMutableDictionary<NSNumber*,DA3Voice*> *voices;
 static NSMutableArray<AVAudioPlayer*> *effects;
 static NSMapTable<AVAudioPlayer*,NSNumber*> *gains;
 if(!voices){voices=[NSMutableDictionary new];effects=[NSMutableArray new];gains=[NSMapTable weakToStrongObjectsMapTable];}
 if(op==12){
 static float set=1;float want=master;
 if(want==set)return 0;
 set=want;
 for(DA3Voice *voice in voices.allValues)voice.player.volume=voice.gain*want;
 for(AVAudioPlayer *p in effects)p.volume=[gains objectForKey:p].floatValue*want;
 return 0;
 }
 if(!op){
 for(DA3Voice *voice in voices.allValues)[voice.player stop];
 for(AVAudioPlayer *p in effects)[p stop];
 [voices removeAllObjects];[effects removeAllObjects];return 0;
 }
 NSNumber *key=@(object);
 DA3Voice *voice=voices[key];
 if(!voice){voice=[DA3Voice new];voices[key]=voice;}
 double now=NSProcessInfo.processInfo.systemUptime;
 if(!isfinite(v))v=0;
 switch(op){
 case 1:case 2:{
 NSURL *url=[NSURL fileURLWithPath:[NSString stringWithUTF8String:path]];
 NSError *error=nil;
 AVAudioPlayer *p=[[AVAudioPlayer alloc] initWithContentsOfURL:url error:&error];
 if(!p){fprintf(stderr,"[sound error] %s %s\n",path,error.localizedDescription.UTF8String);break;}
 p.volume=voice.gain*master;p.pan=voice.pan;p.enableRate=YES;p.rate=voice.rate;
 p.numberOfLoops=op==1&&loop?-1:0;
 if(op==1){
 [voice.player stop];voice.player=p;voice.paused=NO;voice.loop=loop;
 voice.end=now+p.duration/voice.rate;
 }else if(!silent){
 for(NSInteger i=(NSInteger)effects.count-1;i>=0;i--)if(!effects[i].playing)[effects removeObjectAtIndex:i];
 if(effects.count>=32){[effects.firstObject stop];[effects removeObjectAtIndex:0];}
 [effects addObject:p];[gains setObject:@(voice.gain) forKey:p];
 }
 if(!silent&&![p play])fprintf(stderr,"[sound error] cannot play %s\n",path);
 break;
 }
 case 3:voice.paused=YES;[voice.player pause];break;
 case 4:voice.paused=NO;if(!silent)[voice.player play];break;
 case 5:[voice.player stop];voice.player=nil;voice.paused=NO;break;
 case 11:
 // Turning looping off lets the current pass finish.
 if(voice.loop&&!loop&&voice.player){
 double length=voice.player.duration/voice.rate;
 if(length>0&&now>voice.end)voice.end+=ceil((now-voice.end)/length)*length;
 }
 voice.loop=loop;voice.player.numberOfLoops=loop?-1:0;break;
 case 6:return voice.player&&!voice.paused&&(silent?(voice.loop||now<voice.end):voice.player.playing);
 case 7:return voice.paused;
 case 8:voice.gain=fminf(1,fmaxf(0,v));voice.player.volume=voice.gain*master;break;
 case 9:voice.pan=fminf(1,fmaxf(-1,v));voice.player.pan=voice.pan;break;
 case 10:voice.rate=fminf(2,fmaxf(.5f,v));voice.player.rate=voice.rate;break;
 }
 return 0;
 }
}
