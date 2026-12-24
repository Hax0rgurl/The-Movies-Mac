#import <AVFoundation/AVFoundation.h>
#import <AVKit/AVKit.h>
// Only the input/playback subset of the QuickTime 7 API. No OS changes.
static __thread NSURL *qtFiles[64];
static __thread int qtError;
#include "movie_timing.inc"
static int qtOpenURL(NSURL *url, short *out){
 if(!url||!out||![url checkResourceIsReachableAndReturnError:nil])return -43;
 for(short i=1;i<64;i++)if(!qtFiles[i]){qtFiles[i]=[url retain];*out=i;return 0;}
 return -42;
}
static int qtOpen(const uint8_t *spec,short *out,int perm){
 if(!spec||spec[6]>63||perm>1)return -50;
 int16_t vol;uint32_t parent;memcpy(&vol,spec,2);memcpy(&parent,spec+2,4);
 NSString *leaf=[[[NSString alloc]initWithBytes:spec+7 length:spec[6] encoding:NSMacOSRomanStringEncoding] autorelease];
 if(!leaf||[leaf containsString:@"/"])return -50;
 NSString *path=[NSString stringWithFormat:@"/.vol/%u/%u/%@",(unsigned)(uint16_t)vol,parent,leaf];
 if(![NSFileManager.defaultManager fileExistsAtPath:path]){
  NSString *candidate=[@"/Volumes/MoviesData/data/intro" stringByAppendingPathComponent:leaf];
  FSRef ref;FSCatalogInfo info;
  if(FSPathMakeRef((UInt8*)candidate.fileSystemRepresentation,&ref,NULL)||FSGetCatalogInfo(&ref,kFSCatInfoVolume|kFSCatInfoParentDirID,&info,NULL,NULL,NULL)||info.volume!=vol||info.parentDirID!=parent)return -43;
  path=candidate;
 }
 return qtOpenURL([NSURL fileURLWithPath:path],out);
}
static int qtClose(short i){if(i<1||i>=64||!qtFiles[i])return -51;[qtFiles[i] release];qtFiles[i]=nil;return 0;}
static int qtNew(g32 *out,short i,short *idOut,unsigned char *name,short flags,unsigned char *changed){
 if(!out||i<1||i>=64||!qtFiles[i])return -50;
 AVURLAsset *asset=[AVURLAsset URLAssetWithURL:qtFiles[i] options:nil];
 if(!asset.playable||!CMTIME_IS_NUMERIC(asset.duration))return qtError=-2048;
 AVPlayer *p=[[AVPlayer alloc]initWithPlayerItem:[AVPlayerItem playerItemWithAsset:asset]];
 if(!p)return -108;
 @autoreleasepool {if(!index_movie(p)){[p release];return qtError=-2048;}}
 *out=hobj_wrap(p);if(changed)*changed=0;if(idOut)*idOut=0;if(name)*name=0;
 return qtError=0;
}
static void qtDispose(AVPlayer *p){[p pause];objc_setAssociatedObject(p,&movieStateKey,nil,OBJC_ASSOCIATION_RETAIN_NONATOMIC);[p release];}
static int qtScale(AVPlayer *p){return p.currentItem.asset.duration.timescale;}
static int qtDuration(AVPlayer *p){return (int)p.currentItem.asset.duration.value;}
static int qtTime(AVPlayer *p,int *record){
 int n=play_position(p);
 if(record){record[0]=n<0?-1:0;record[1]=n;record[2]=qtScale(p);record[3]=0;}
 return n;
}
static void qtSeek(AVPlayer *p,int n){
 MVPlayback32 *s=playback(p);if(!s)return;
 s->base=n=MAX(0,MIN(n,s->duration));s->anchor=CACurrentMediaTime();s->last=-1;
 [p seekToTime:CMTimeMake(n,qtScale(p)) toleranceBefore:kCMTimeZero toleranceAfter:kCMTimeZero];}
// AVPlayer self-schedules. Notify the guest when playback first needs service.
static __thread g32 qtSoon,qtRef;
static __thread int qtScaleHint;
static int qtInstallSoon(g32 fn,int scale,g32 flags,g32 ref){
 if(fn&&scale<=0)return -50;
 qtSoon=fn;qtScaleHint=scale;qtRef=ref;return 0;
}
static void qtStart(AVPlayer *p){
 MVPlayback32 *s=playback(p);if(!s)return;
 if(!s->rate){
  for(MVTrack32 *x in s->tracks)apply_track(x);
  s->anchor=CACurrentMediaTime();s->rate=1;[p play];
 }
 if(p&&qtSoon&&qtScaleHint>0)gcall(qtSoon,3,0,0,qtRef);}
static void qtStop(AVPlayer *p){
 MVPlayback32 *s=playback(p);if(!s)return;
 s->base=play_position(p);s->rate=0;[p pause];
}
static void qtRewind(AVPlayer *p){qtSeek(p,0);}
static int qtDone(AVPlayer *p){return qtTime(p,NULL)>=qtDuration(p);}
static void qtRate(AVPlayer *p,int rate){
 MVPlayback32 *s=playback(p);if(!s)return;
 s->base=play_position(p);s->anchor=CACurrentMediaTime();s->rate=rate/65536.;p.rate=s->rate;
}
static void qtVolume(AVPlayer *p,int v){p.volume=(short)v/256.f;}
static int qtGetVolume(AVPlayer *p){return (int)(p.volume*256);}
static void qtBounds(AVPlayer *p,short *rect){
 AVAssetTrack *track=[[p.currentItem.asset tracksWithMediaType:AVMediaTypeVideo] firstObject];
 CGSize size=track.naturalSize;rect[0]=rect[1]=0;rect[2]=size.height;rect[3]=size.width;
}
static int qtLastError(void){return qtError;}
static void qtTask(AVPlayer *p,int ms){
 @autoreleasepool{if(p)draw_frame(p,play_position(p));}
}
static struct hfn moviesAPI[]={
 G("_GetMovieNextInterestingTime",next_time,"v:oiipiipp"),
 G("_GetMovieTrackCount",count_tracks,"i:o"),G("_GetMovieIndTrack",track_at,"o:oi"),
 G("_GetTrackMedia",track_media,"o:o"),G("_GetMediaHandlerDescription",media_info,"v:oppp"),
 G("_GetMediaSampleDescription",sample_info,"v:oip"),G("_SetTrackEnabled",enable_track,"v:ou"),
 G("_GetMovieTimeBase",time_base,"o:o"),G("_SetTimeBaseFlags",time_flags,"v:ou"),
 G("_SetMovieGWorld",set_movie_world,"v:ouu"),G("_SetMovieDrawingCompleteProc",draw_proc,"i:oiuu"),
 G("_OpenMovieFile",qtOpen,"i:ppi"),G("_CloseMovieFile",qtClose,"i:i"),G("_NewMovieFromFile",qtNew,"i:pippip"),
 G("_DisposeMovie",qtDispose,"v:o"),G("_GetMovieTimeScale",qtScale,"i:o"),G("_GetMovieDuration",qtDuration,"i:o"),
 G("_GetMovieTime",qtTime,"i:op"),G("_SetMovieTimeValue",qtSeek,"v:oi"),G("_GoToBeginningOfMovie",qtRewind,"v:o"),
 G("_StartMovie",qtStart,"v:o"),G("_StopMovie",qtStop,"v:o"),G("_IsMovieDone",qtDone,"i:o"),
 G("_SetMovieRate",qtRate,"v:oi"),G("_SetMovieVolume",qtVolume,"v:oi"),G("_GetMovieVolume",qtGetVolume,"i:o"),
 G("_GetMovieNaturalBoundsRect",qtBounds,"v:op"),G("_GetMoviesError",qtLastError,"i:"),G("_QTInstallNextTaskNeededSoonerCallback",qtInstallSoon,"i:uiuu"),G("_MoviesTask",qtTask,"v:oi")
};
// Offline integration through guest stubs and the original Macdoze callback.
// No game entry point or game initialization. No media is written out.
#define MOVCHECK(x) do{if(!(x)){fprintf(stderr,"video test line %d: %s (err %d)\n",__LINE__,#x,qtError);return 1;}}while(0)
#define MOVCALL(sym,n,...) ((g32)gcall(host_lookup("_" #sym),n,##__VA_ARGS__))
#define MOVWORD(g) (*(g32*)G2H(g))
int movies_test(int argc,char **argv){
 @autoreleasepool{
 if(start_media32())return 2;
 const char *fw=getenv("MOVIES_FRAMEWORKS");
 g32 callback=0,copyfn=0,doframe=0,waitfn=0;
 if(fw){
  macho_add_search_dir(fw);
  NSString *path=[[NSString stringWithUTF8String:fw] stringByAppendingPathComponent:@"Macdoze.framework/Versions/A/Macdoze"];
  NSString *zpath=[[NSString stringWithUTF8String:fw] stringByAppendingPathComponent:@"ZonicLib.framework/Versions/A/ZonicLib"];
  MOVCHECK(macho_load(zpath.fileSystemRepresentation));
  struct image *lib=macho_load(path.fileSystemRepresentation);
  MOVCHECK(lib);low_exe_placed(0);
  g32 convert=macho_sym(lib,"__ZN8CHWindow12ConvertPointER7CGPointPS_S2_");
  g32 find=macho_sym(lib,"__ZN8CHWindow19FindWindowFromPointERK7CGPointbmm");
  MOVCHECK(convert&&find);
  g32 window=gcalloc(1,512),point=gcalloc(1,8);
  MOVWORD(window+0xf8)=window;
  MOVWORD(window+0x100)=MOVWORD(window+0x104)=window+0x100;
  float *q=G2H(point),*box=G2H(window+0x4c);
  box[2]=800;box[3]=600;
  q[0]=886;q[1]=580;
  gcall(convert,3,point,0,window);
  MOVCHECK(q[0]>=box[2]&&!(g32)gcall(find,5,window,point,1,0xffffffff,0)); // unreported centering loses this click
  box[0]=box[1]=0;
  const float positions[][2]={{37,249},{314,216},{486,216},{530,474},{799,599}};
  for(int p=0;p<5;p++){
   q[0]=positions[p][0];q[1]=positions[p][1];
   gcall(convert,3,point,0,window);
   g32 target=(g32)gcall(find,5,window,point,1,0xffffffff,0);
   MOVCHECK(q[0]==positions[p][0]&&q[1]==positions[p][1]&&target==window);
  }
  fprintf(stderr,"Input32 Macdoze ConvertPoint and FindWindowFromPoint accepted both arrows, Game, confirmation and lower-right corner\n");
  gfree(window);gfree(point);
  g32 profile=gcalloc(1,1032);
  for(int i=0;i<2;i++){
   g32 name=macho_sym(lib,i?"_GetComputerNameA":"_GetUserNameA");
   MOVWORD(profile)=1024;MOVWORD(profile+4)=0;MOVWORD(profile+1028)=0xabcdef;
   MOVCHECK(name&&((int)gcall(name,2,profile+4,profile))&&MOVWORD(profile+4)&&MOVWORD(profile+1028)==0xabcdef);
  }
  gfree(profile);fprintf(stderr,"Profile32 i386 user and machine names passed\n");
  extern int test_focus32(g32,g32);
  MOVCHECK(!test_focus32(macho_local_sym(lib,"__Z18ApplicationHandlerP25OpaqueEventHandlerCallRefP14OpaqueEventRefPv"),macho_sym(lib,"_gAppStatus")));
  callback=macho_sym(lib,"__ZN7MacDoze13MovieDrawProcEPP9MovieTypel");
  copyfn=macho_sym(lib,"__ZN7MacDoze16BinkCopyToBufferEPNS_9BinkMovieEPvlmmmmbPNS_6HWND__E");
  doframe=macho_sym(lib,"__ZN7MacDoze11BinkDoFrameEPNS_9BinkMovieE");
  waitfn=macho_sym(lib,"__ZN7MacDoze8BinkWaitEPNS_9BinkMovieE");
  MOVCHECK(callback&&copyfn&&doframe&&waitfn);
 }
 for(int i=0;i<argc;i++)@autoreleasepool{
  short ref=0;g32 mem=gcalloc(1,256),obj;
  NSURL *url=[NSURL fileURLWithPath:[NSString stringWithUTF8String:argv[i]]];
  MOVCHECK(!qtOpenURL(url,&ref));
  MOVCHECK(!MOVCALL(NewMovieFromFile,6,mem,ref,0,0,0,0));
  obj=MOVWORD(mem);MOVCHECK(obj&&!MOVCALL(CloseMovieFile,1,ref));
  AVPlayer *p=hobj_unwrap(obj);MVPlayback32 *s=playback(p);
  g32 rect=mem+8,when=mem+16,dur=mem+20,kind=mem+24,guest=mem+64;
  MOVCALL(GetMovieNaturalBoundsRect,2,obj,rect);
  int16_t *r=G2H(rect);int w=r[3],h=r[2];MOVCHECK(w>0&&h>0);
  MOVWORD(guest)=w;MOVWORD(guest+4)=h;MOVWORD(guest+0x34)=obj;
  int n=0,prev=-1;MOVWORD(kind)='vide';
  do{
   MOVCALL(GetMovieNextInterestingTime,8,obj,n?1:0x4001,1,kind,MAX(prev,0),0,when,dur);
   int now=(int)MOVWORD(when);if(now<0)break;
   MOVCHECK(now>prev&&MOVWORD(dur)>0&&n<200000);
   prev=now;n++;
  }while(1);
  MOVCHECK(n>2&&n==s->count);
  MOVCALL(GetMovieNextInterestingTime,8,obj,1,1,kind,prev,-65536,when,dur);
  MOVCHECK((int)MOVWORD(when)==s->pts[n-2]);
  int tracks=MOVCALL(GetMovieTrackCount,1,obj);
  MOVCHECK(tracks>=1&&!MOVCALL(GetMovieIndTrack,2,obj,0));
  for(int j=1;j<=tracks;j++){
   g32 track=MOVCALL(GetMovieIndTrack,2,obj,j),media=MOVCALL(GetTrackMedia,1,track);
   MOVCHECK(media);MOVCALL(GetMediaHandlerDescription,4,media,kind,0,0);
   MOVCHECK(MOVWORD(kind)=='vide'||MOVWORD(kind)=='soun');
   g32 desc=MOVCALL(NewHandle,1,0);
   MOVCALL(GetMediaSampleDescription,3,media,1,desc);
   g32 d=MOVWORD(desc);MOVCHECK(MOVWORD(d)>=36&&MOVWORD(d+4));
   if(MOVWORD(kind)=='soun')MOVCHECK(*(uint16_t*)G2H(d+24)>0&&*(uint16_t*)G2H(d+34)>0);
   MOVCALL(DisposeHandle,1,desc);
   MOVCALL(SetTrackEnabled,2,track,0);MOVCHECK(!track_at(p,j)->enabled);
   MOVCALL(SetTrackEnabled,2,track,1);MOVCHECK(track_at(p,j)->enabled);
  }
  g32 base=MOVCALL(GetMovieTimeBase,1,obj);
  MOVCALL(SetTimeBaseFlags,2,base,1);
  MOVCALL(SetMovieTimeValue,2,obj,s->duration);
  MOVCHECK(!MOVCALL(IsMovieDone,1,obj)&&!MOVCALL(GetMovieTime,2,obj,0));
  MOVCALL(SetTimeBaseFlags,2,base,0);
  MOVCALL(SetMovieTimeValue,2,obj,s->duration);MOVCHECK(MOVCALL(IsMovieDone,1,obj));
  MOVCHECK(!MOVCALL(QTNewGWorld,6,guest+0x40,'BGRA',rect,0,0,4));
  g32 world=MOVWORD(guest+0x40),pm=MOVCALL(GetGWorldPixMap,1,world);
  MOVCHECK(MOVCALL(LockPixels,1,pm)&&MOVCALL(GetPixBounds,2,pm,mem+32)==mem+32&&!memcmp(r,G2H(mem+32),8));
  g32 pixels=MOVCALL(GetPixBaseAddr,1,pm);int stride=MOVCALL(GetPixRowBytes,1,pm);
  MOVCHECK(pixels&&stride>=4*w);
  MOVCALL(SetMovieGWorld,3,obj,world,0);
  MOVCHECK(!MOVCALL(SetMovieDrawingCompleteProc,4,obj,0,callback,guest));
  uint32_t checks[3]={0};
  for(int k=0;k<3;k++){
   int target=s->pts[(k*2+1)*n/6];
   MOVCALL(SetMovieTimeValue,2,obj,target);
   MOVWORD(guest+0x3c)=0;MOVCALL(MoviesTask,2,obj,0);
   MOVCHECK(!qtError&&(!callback||MOVWORD(guest+0x3c)==1));
   for(int y=0;y<h;y+=5)for(int x=0;x<w;x+=5)checks[k]=checks[k]*33+MOVWORD(pixels+stride*y+x*4);
   MOVCHECK(checks[k]);
  }
  MOVCHECK(checks[0]!=checks[1]||checks[1]!=checks[2]);
  MOVCALL(GoToBeginningOfMovie,1,obj);MOVCALL(MoviesTask,2,obj,0);MOVCHECK(!qtError&&s->last==0);
  for(int bpp=2;bpp<=4;bpp+=2){
   int row=w*bpp+16;g32 dst=gcalloc(1,row*h+16);memset(G2H(dst),0x5a,row*h+16);
   MOVCHECK((int32_t)MOVCALL(NewGWorldFromPtr,8,mem+40,bpp*8,rect,0,0,4,dst,1)==-50);
   if(copyfn){
    g32 result=(g32)gcall(copyfn,9,guest,dst,row,h,0,0,bpp==4?3:9,0,0);
    if(result)fprintf(stderr,"copy failed %u, %dx%d stride=%d depth=%d\n",result,w,h,row,8*bpp);
    MOVCHECK(!result);
   }else{
    MOVCHECK(!MOVCALL(NewGWorldFromPtr,8,mem+40,bpp*8,rect,0,0,4,dst,row));
    MOVCALL(BackColor,1,30);
    g32 srcmap=MOVCALL(GetPortBitMapForCopyBits,1,world),dstmap=MOVCALL(GetPortBitMapForCopyBits,1,MOVWORD(mem+40));
    MOVCALL(CopyBits,6,srcmap,dstmap,rect,rect,0,0);
    MOVCALL(DisposeGWorld,1,MOVWORD(mem+40));
   }
   for(int y=0;y<h;y++){
    MOVCHECK(MOVWORD(dst+y*row+w*bpp)==0x5a5a5a5a);
    if(bpp==4)MOVCHECK(!memcmp(G2H(dst+y*row),G2H(pixels+y*stride),4*w));
    else{uint32_t px=MOVWORD(pixels+y*stride);MOVCHECK(*(uint16_t*)G2H(dst+y*row)==(((px>>9)&0x7c00)|((px>>6)&0x3e0)|((px>>3)&31)));}
   }
   MOVCHECK(MOVWORD(dst+row*h)==0x5a5a5a5a);gfree(dst);
  }
  printf("%s %dx%d frames=%d tracks=%d timing, seek, loop, %s, 16/32-bit copy passed\n",url.lastPathComponent.UTF8String,w,h,n,tracks,callback?"Macdoze draw":"host draw");
  // Deterministic presentation clock, no sound or realtime delay. Exercise every
  // consecutive frame in order so a missing or stuck decoder fails the gate.
  MOVCALL(GoToBeginningOfMovie,1,obj);
  int changes=0;uint32_t lastHash=0;
  for(int f=0;f<n;f++){
   s->base=s->pts[f];MOVWORD(guest+0x3c)=0;
   MOVCALL(MoviesTask,2,obj,0);
   MOVCHECK(!qtError&&s->last==f&&(!callback||MOVWORD(guest+0x3c)==1));
   uint32_t hash=0;
   for(int y=0;y<h;y+=23)for(int x=0;x<w;x+=17)hash=hash*33+MOVWORD(pixels+stride*y+x*4);
   if(f&&hash!=lastHash)changes++;lastHash=hash;
  }
  MOVCHECK(changes>1);
  printf("All %d frame deliveries passed, %d sampled pixel changes\n",n,changes);
  if(doframe&&tracks==1){
   MOVCALL(GoToBeginningOfMovie,1,obj);
   MOVWORD(guest+0x28)=n;MOVWORD(guest+0x2c)=MAX(1,(int)round(n*s->scale/(double)s->duration));
   double begin=CACurrentMediaTime(),limit=begin+2+s->duration/(double)s->scale;
   int deliveries=0;
   do{
    @autoreleasepool{
     gcall(doframe,1,guest);
     if(MOVWORD(guest+0x3c))deliveries++;
     [[NSRunLoop currentRunLoop]runUntilDate:[NSDate dateWithTimeIntervalSinceNow:0.008]];
    }
    MOVCHECK(!qtError&&CACurrentMediaTime()<limit);
    // BinkWait returns zero for a frame that is ready as well as at end.
    gcall(waitfn,1,guest);
   }while(!MOVCALL(IsMovieDone,1,obj));
   gcall(waitfn,1,guest);
   MOVCHECK(deliveries>2&&MOVWORD(guest+12)==n);
   fprintf(stderr,"Original BinkDoFrame and BinkWait reached end in %.2fs (%d deliveries)\n",CACurrentMediaTime()-begin,deliveries);
  }
  MOVCALL(DisposeMovie,1,obj);MOVCALL(DisposeGWorld,1,world);MOVCHECK(!MOVCALL(LockPixels,1,pm));gfree(mem);
 }
 stop_media32();
 [[NSRunLoop currentRunLoop]runUntilDate:[NSDate dateWithTimeIntervalSinceNow:0.15]];
 fprintf(stderr,"Movie disposal and run loop drain passed\n");return 0;
 }
}
