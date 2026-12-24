#import <objc/runtime.h>
#import <QuartzCore/QuartzCore.h>
extern int video_frame32(g32,const uint8_t *,int,int,int);
@interface MVTrack32 : NSObject {
 @public AVAssetTrack *track; AVPlayerItem *item; BOOL enabled;
}
@end
@implementation MVTrack32
-(void)dealloc{[track release];[super dealloc];}
@end
@interface MVPlayback32 : NSObject {
 @public NSMutableArray *tracks; MVTrack32 *video;
 AVAssetReader *reader; AVAssetReaderTrackOutput *output;
 int *pts,*length; int count,scale,duration,cursor,last;
 g32 port,fn,ref,flags;
 double base,anchor,rate;
}
@end
@implementation MVPlayback32
-(void)dealloc{
 [reader cancelReading];[reader release];[tracks release];
 free(pts);free(length);[super dealloc];
}
@end
static char movieStateKey;
static MVPlayback32 *playback(AVPlayer *p){return objc_getAssociatedObject(p,&movieStateKey);}
static int frame_order(const void *a,const void *b){
 int x=*(const int*)a,y=*(const int*)b;return (x>y)-(x<y);
}
static int movie_tick(CMTime t,int scale){
 return CMTIME_IS_NUMERIC(t)?(int)CMTimeConvertScale(t,scale,kCMTimeRoundingMethod_RoundHalfAwayFromZero).value:-1;
}
// Read original compressed sample timestamps once. An inclusive first lookup
// followed by strict lookups is how BinkOpen counts the frames (twice).
static BOOL index_movie(AVPlayer *p){
 AVAsset *asset=p.currentItem.asset;
 MVPlayback32 *s=[[[MVPlayback32 alloc]init]autorelease];
 s->scale=asset.duration.timescale;s->duration=(int)asset.duration.value;
 s->tracks=[NSMutableArray new];s->last=-1;
 for(AVAssetTrack *t in asset.tracks){
  MVTrack32 *x=[[[MVTrack32 alloc]init]autorelease];x->track=[t retain];x->enabled=t.enabled;x->item=p.currentItem;
  [s->tracks addObject:x];
  if(!s->video&&[t.mediaType isEqual:AVMediaTypeVideo])s->video=x;
 }
 if(!s->video||s->scale<=0||s->duration<=0)return NO;
 AVAssetReader *rd=[AVAssetReader assetReaderWithAsset:asset error:NULL];
 AVAssetReaderTrackOutput *out=[AVAssetReaderTrackOutput assetReaderTrackOutputWithTrack:s->video->track outputSettings:nil];
 out.alwaysCopiesSampleData=NO;
 if(![rd canAddOutput:out])return NO;
 [rd addOutput:out];if(![rd startReading])return NO;
 int cap=256;s->pts=malloc(cap*sizeof(int));if(!s->pts)return NO;
 CMSampleBufferRef b;
 while((b=[out copyNextSampleBuffer])){
  int n=movie_tick(CMSampleBufferGetOutputPresentationTimeStamp(b),s->scale);
  CFRelease(b);
  if(n<0||n>=s->duration)continue;
  if(s->count==cap){
   if(cap>=1<<21)return NO;
   cap*=2;int *buf=realloc(s->pts,cap*sizeof(int));if(!buf)return NO;s->pts=buf;
  }
  s->pts[s->count++]=n;
 }
 if(!s->count||rd.status!=AVAssetReaderStatusCompleted)return NO;
 qsort(s->pts,s->count,sizeof(int),frame_order);
 int num=0;for(int i=0;i<s->count;i++)if(!num||s->pts[i]>s->pts[num-1])s->pts[num++]=s->pts[i];
 s->count=num;s->length=calloc(num,sizeof(int));if(!s->length)return NO;
 int end=movie_tick(CMTimeRangeGetEnd(s->video->track.timeRange),s->scale);
 for(int i=0;i<num;i++)s->length[i]=MAX(1,(i+1<num?s->pts[i+1]:MIN(s->duration,end))-s->pts[i]);
 objc_setAssociatedObject(p,&movieStateKey,s,OBJC_ASSOCIATION_RETAIN_NONATOMIC);
 LOG("QT32 indexed %d frames, %lu tracks, %d/%d\n",num,(unsigned long)s->tracks.count,s->duration,s->scale);
 return YES;
}
static int first_index(MVPlayback32 *s,int when,BOOL strict){
 int lo=0,hi=s->count;
 while(lo<hi){int mid=lo+(hi-lo)/2;
  if(s->pts[mid]<when||(strict&&s->pts[mid]==when))lo=mid+1;else hi=mid;
 }
 return lo;
}
static void next_time(AVPlayer *p,int flags,int count,const uint32_t *types,int from,int rate,int *time,int *duration){
 if(time)*time=-1;if(duration)*duration=0;
 MVPlayback32 *s=playback(p);if(!s)return;
 BOOL use=count==0;for(int i=0;types&&i<(short)count;i++)if(types[i]=='vide')use=YES;
 if(!use)return;
 BOOL inclusive=(flags&0x4000)!=0;
 int i=rate<0?first_index(s,from,inclusive)-1:first_index(s,from,!inclusive);
 if(i>=0&&i<s->count){if(time)*time=s->pts[i];if(duration)*duration=s->length[i];}
}
static int count_tracks(AVPlayer *p){MVPlayback32 *s=playback(p);return s?(int)s->tracks.count:0;}
static MVTrack32 *track_at(AVPlayer *p,int i){return i>0&&i<=count_tracks(p)?playback(p)->tracks[i-1]:nil;}
static MVTrack32 *track_media(MVTrack32 *t){return t;}
static void media_info(MVTrack32 *m,uint32_t *kind,uint8_t *name,uint32_t *vendor){
 NSString *type=m?m->track.mediaType:nil;
 if(kind){
  uint32_t code=0;if(type.length==4)[type getBytes:&code maxLength:4 usedLength:NULL encoding:NSASCIIStringEncoding options:0 range:NSMakeRange(0,4) remainingRange:NULL];
  *kind=CFSwapInt32BigToHost(code);
 }
 if(name){NSData *str=[type dataUsingEncoding:NSMacOSRomanStringEncoding];*name=MIN(str.length,255);if(*name)memcpy(name+1,str.bytes,*name);}
 if(vendor)*vendor=0;
}
static void apply_track(MVTrack32 *x){
 for(AVPlayerItemTrack *t in x->item.tracks)if(t.assetTrack.trackID==x->track.trackID&&t.enabled!=x->enabled)t.enabled=x->enabled;
}
static void enable_track(MVTrack32 *x,unsigned on){if(x){x->enabled=(on&255)!=0;apply_track(x);}}
static void sample_info(MVTrack32 *x,int i,g32 *handle){
 if(!x||!handle||i<1||i>(int)x->track.formatDescriptions.count){qtError=-50;return;}
 CMFormatDescriptionRef f=(CMFormatDescriptionRef)x->track.formatDescriptions[i-1];
 BOOL sound=CMFormatDescriptionGetMediaType(f)==kCMMediaType_Audio;
 uint32_t size=sound?36:86;g32 data=grealloc(*handle,size);
 if(!data){qtError=-108;return;}*handle=data;
 uint8_t *b=G2H(data);memset(b,0,size);
 *(uint32_t*)b=size;*(uint32_t*)(b+4)=CMFormatDescriptionGetMediaSubType(f);*(uint16_t*)(b+14)=1;
 if(sound){
  const AudioStreamBasicDescription *d=CMAudioFormatDescriptionGetStreamBasicDescription(f);
  if(!d){qtError=-50;return;}
  *(uint16_t*)(b+24)=d->mChannelsPerFrame;*(uint16_t*)(b+26)=d->mBitsPerChannel?:16;
  *(uint32_t*)(b+32)=(uint32_t)llround(MIN(65535.,d->mSampleRate)*65536.);
 }else{
  CMVideoDimensions dim=CMVideoFormatDescriptionGetDimensions(f);
  *(uint16_t*)(b+32)=dim.width;*(uint16_t*)(b+34)=dim.height;
  *(uint32_t*)(b+36)=*(uint32_t*)(b+40)=72<<16;*(uint16_t*)(b+48)=1;
  *(uint16_t*)(b+82)=24;*(int16_t*)(b+84)=-1;
 }
 qtError=0;
}
static AVPlayer *time_base(AVPlayer *p){return p;}
static void time_flags(AVPlayer *p,unsigned flags){MVPlayback32 *s=playback(p);if(s)s->flags=flags;}
static void set_movie_world(AVPlayer *p,g32 port,g32 device){
 MVPlayback32 *s=playback(p);if(s){s->port=port;s->last=-1;}
}
static int draw_proc(AVPlayer *p,int mode,g32 fn,g32 ref){
 MVPlayback32 *s=playback(p);if(!s)return -50;
 s->fn=fn;s->ref=ref;return 0;
}
static int play_position(AVPlayer *p){
 MVPlayback32 *s=playback(p);if(!s)return 0;
 double t=s->base+(CACurrentMediaTime()-s->anchor)*s->rate*s->scale;
 if((s->flags&1)&&t>=s->duration){
  s->base=t=fmod(t,s->duration);s->anchor=CACurrentMediaTime();
  if(s->rate){[p seekToTime:CMTimeMake((int)t,s->scale) toleranceBefore:kCMTimeZero toleranceAfter:kCMTimeZero];p.rate=s->rate;}
 }
 return (int)MAX(0,MIN(t,s->duration));
}
static BOOL open_decoder(AVPlayer *p,MVPlayback32 *s,int i){
 [s->reader cancelReading];[s->reader release];s->reader=nil;s->output=nil;
 s->reader=[[AVAssetReader alloc]initWithAsset:p.currentItem.asset error:NULL];
 NSDictionary *opts=@{(NSString*)kCVPixelBufferPixelFormatTypeKey:@(kCVPixelFormatType_32BGRA)};
 AVAssetReaderTrackOutput *out=[AVAssetReaderTrackOutput assetReaderTrackOutputWithTrack:s->video->track outputSettings:opts];
 out.alwaysCopiesSampleData=NO;
 if(![s->reader canAddOutput:out])return NO;
 [s->reader addOutput:out];s->output=out;s->cursor=0;
 if(i>60){
  // A small preroll permits rounding from the movie's scale to the track's.
  s->cursor=i-3;int tick=MAX(0,s->pts[s->cursor]-1);
  s->reader.timeRange=CMTimeRangeMake(CMTimeMake(tick,s->scale),CMTimeMake(s->duration-tick,s->scale));
 }
 return [s->reader startReading];
}
static void draw_frame(AVPlayer *p,int tick){
 MVPlayback32 *s=playback(p);if(!s||!s->port||!s->video->enabled)return;
 int want=MAX(0,first_index(s,tick,YES)-1);
 if(want==s->last)return;
 if(!s->reader||want<s->cursor||want>s->cursor+60){
  if(!open_decoder(p,s,want)){qtError=-2048;return;}
 }
 CMSampleBufferRef frame=NULL;
 while(s->cursor<=want){
  CMSampleBufferRef b=[s->output copyNextSampleBuffer];if(!b)break;
  if(frame)CFRelease(frame);frame=b;
  int pos=movie_tick(CMSampleBufferGetOutputPresentationTimeStamp(b),s->scale);
  s->cursor=MAX(s->cursor+1,first_index(s,pos,YES));
 }
 if(!frame){qtError=-2048;return;}
 CVPixelBufferRef pix=CMSampleBufferGetImageBuffer(frame);
 qtError=-2048;
 if(pix&&!CVPixelBufferLockBaseAddress(pix,kCVPixelBufferLock_ReadOnly)){
  qtError=video_frame32(s->port,CVPixelBufferGetBaseAddress(pix),(int)CVPixelBufferGetBytesPerRow(pix),
                        (int)CVPixelBufferGetWidth(pix),(int)CVPixelBufferGetHeight(pix));
  CVPixelBufferUnlockBaseAddress(pix,kCVPixelBufferLock_ReadOnly);
 }
 CFRelease(frame);
 if(!qtError){
  s->last=want;
  if(want==0)LOG("QT32 delivered first guest frame\n");
  if(s->fn)gcall(s->fn,2,hobj_wrap(p),s->ref);
 }
}
