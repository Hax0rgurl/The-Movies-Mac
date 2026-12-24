// CoreFoundation, CoreGraphics, IOKit, Carbon and CGL for the guest.
// Opaque objects travel as handles ('o' in a signature, see objc.m).
#import <Foundation/Foundation.h>
#import <AppKit/AppKit.h>
#import <ApplicationServices/ApplicationServices.h>
#import <Carbon/Carbon.h>
#import <IOKit/IOKitLib.h>
#import <OpenGL/OpenGL.h>
#import <ImageIO/ImageIO.h>
#import <CFNetwork/CFNetwork.h>
#import <SystemConfiguration/SystemConfiguration.h>
#include "thunks.h"

// Boolean / OSErr results: the host leaves junk above the low byte/half
static int w_CFBooleanGetValue(CFBooleanRef b) { return CFBooleanGetValue(b) ? 1 : 0; }
static __thread unsigned media_depth;
extern uint32_t guest_free_bytes(void);
static int32_t freeMem32(void){
 int32_t avail=guest_free_bytes();
 LOG("Memory32 free guest bytes %d\n",avail);
 return avail;
}
static void moveBytes32(void *src,void *dst,uint32_t count){if(count)memmove(dst,src,count);}
static int w_Gestalt(uint32_t sel, int32_t *resp) { // Guest API level of the playback subset, not a host version query.
 if(sel=='ram '&&resp){*resp=(SInt32)MIN((uint64_t)INT32_MAX,NSProcessInfo.processInfo.physicalMemory);return noErr;}
 if(sel=='qtim' && media_depth && resp){*resp=0x07008000;LOG("QT32: partial QuickTime 7 playback API via AVFoundation\n");return 0;}
 SInt32 v = 0; OSErr e = Gestalt(sel, &v); if (resp) *resp = v; return e; }
// The launcher brings itself forward with the old Carbon call, which modern
// macOS ignores; ask AppKit as well.
static int w_SetFrontProcess(const ProcessSerialNumber *p)
{
	// the Carbon call, made this early, also keeps windows off the screen
	int self = p && !p->highLongOfPSN && p->lowLongOfPSN == kCurrentProcess;
	int rc = self ? 0 : SetFrontProcess(p);
	dispatch_async(dispatch_get_main_queue(), ^{
		[[NSRunningApplication currentApplication] activateWithOptions:NSApplicationActivateAllWindows];
	});
	return rc;
}
// Old SDL's main uses the private CPS calls to become a foreground app;
// both only ever name the current process.
void mac32_become_foreground(void);	// objc.m
static int w_CPSEnableForegroundOperation(void *psn) { (void)psn; mac32_become_foreground(); return 0; }
static int w_CPSSetFrontProcess(void *psn)
{
	ProcessSerialNumber me = { 0, kCurrentProcess };
	return w_SetFrontProcess(&me);
}
static int w_TransformProcessType(const ProcessSerialNumber *p, uint32_t t)
{
	// only the current process: become a foreground app through AppKit (objc.m)
	if (t == kProcessTransformToForegroundApplication && p && !p->highLongOfPSN && p->lowLongOfPSN == kCurrentProcess) {
		mac32_become_foreground();
		return 0;
	}
	return TransformProcessType(p, t);
}
static int w_SetSystemUIMode(uint32_t m, uint32_t o) { return SetSystemUIMode(m, o); }
// The launcher's mouseDown:/mouseUp: read the buttons here instead of from
// the event. Carbon defined it as the state as of the event being handled, so
// derive it from NSApp's current event (bit 0 left, 1 right, 2+ others), and
// add the live hardware state for everything else.
static uint32_t w_GetCurrentEventButtonState(void)
{
	uint32_t state = (uint32_t)[NSEvent pressedMouseButtons];
	NSEvent *e = [NSApp currentEvent];
	if (e) {
		switch (e.type) {
		case NSEventTypeLeftMouseDown: case NSEventTypeLeftMouseDragged: state |= 1; break;
		case NSEventTypeRightMouseDown: case NSEventTypeRightMouseDragged: state |= 2; break;
		case NSEventTypeOtherMouseDown: case NSEventTypeOtherMouseDragged: state |= 1u << e.buttonNumber; break;
		case NSEventTypeLeftMouseUp: state &= ~1u; break;
		case NSEventTypeRightMouseUp: state &= ~2u; break;
		case NSEventTypeOtherMouseUp: state &= ~(1u << e.buttonNumber); break;
		default: break;
		}
	}
	return state;
}
static int w_CGWarpMouseCursorPosition(float x, float y) { return CGWarpMouseCursorPosition(CGPointMake(x, y)); }
static int32_t w_CFArrayGetCount(CFArrayRef a) { return (int32_t)CFArrayGetCount(a); }
static const void *w_CFArrayGetValueAtIndex(CFArrayRef a, int32_t i) { return CFArrayGetValueAtIndex(a, i); }
static int32_t w_CFDataGetLength(CFDataRef d) { return (int32_t)CFDataGetLength(d); }
// The 32-bit Macdoze file-time helpers use the 1904 Mac epoch and
// two-byte-aligned Carbon date structures.
static int localdate32(const UTCDateTime *utc,LocalDateTime *out){
 if(!utc||!out)return paramErr;
 CFAbsoluteTime when;
 OSStatus error=UCConvertUTCDateTimeToCFAbsoluteTime(utc,&when);
 if(error)return error;
 CFTimeZoneRef zone=CFTimeZoneCopySystem();
 when+=CFTimeZoneGetSecondsFromGMT(zone,when);CFRelease(zone);
 UTCDateTime local;
 error=UCConvertCFAbsoluteTimeToUTCDateTime(when,&local);
 if(!error)memcpy(out,&local,sizeof local);
 return error;
}
static void secondsdate32(const void *src,int16_t *out){
 if(!src||!out)return;
 int64_t secs;memcpy(&secs,src,sizeof secs);
 time_t unixTime=secs-2082844800LL;
 struct tm parts={0};int16_t fields[14]={0};
 if(gmtime_r(&unixTime,&parts)){
  fields[0]=parts.tm_year>=-1899;fields[1]=parts.tm_year+1900;
  fields[2]=parts.tm_mon+1;fields[3]=parts.tm_mday;
  fields[4]=parts.tm_hour;fields[5]=parts.tm_min;fields[6]=parts.tm_sec;
  fields[7]=parts.tm_wday+1;fields[8]=parts.tm_yday+1;
  fields[9]=(parts.tm_yday+7-parts.tm_wday)/7+1;fields[10]=parts.tm_hour>=12;
 }
 memcpy(out,fields,sizeof fields);
}
static int32_t w_CFStringGetLength(CFStringRef s) { return (int32_t)CFStringGetLength(s); }
static int w_CFStringGetCString(CFStringRef s, char *b, int32_t n, uint32_t e) { return CFStringGetCString(s, b, n, e) ? 1 : 0; }
static uint32_t w_CGDisplayPixelsWide(uint32_t d) { return (uint32_t)CGDisplayPixelsWide(d); }
static uint32_t w_CGDisplayPixelsHigh(uint32_t d) { return (uint32_t)CGDisplayPixelsHigh(d); }
static int w_CGCursorIsVisible(void) { return CGCursorIsVisible() ? 1 : 0; }
static uint32_t w_CGDisplayModeGetWidth(CGDisplayModeRef m) { return (uint32_t)CGDisplayModeGetWidth(m); }
static uint32_t w_CGDisplayModeGetHeight(CGDisplayModeRef m) { return (uint32_t)CGDisplayModeGetHeight(m); }
static int w_CGDisplayIsActive(uint32_t d) { return CGDisplayIsActive(d) ? 1 : 0; }

// the guest gets its own copy of CFData bytes (host memory is above 4 GB)
static void t_CFDataGetBytePtr(uint32_t *args, struct hres *r)
{
	CFDataRef d = hobj_unwrap(A(0));
	CFIndex n = CFDataGetLength(d);
	g32 g = gmalloc((uint32_t)n + 1);	// leaks with the CFData; fine for config blobs
	memcpy(G2H(g), CFDataGetBytePtr(d), (size_t)n);
	RET(g);
}

// i386 long/CFIndex/NSInteger are 32 bits and CGFloat is a float
static void t_CFNumberGetValue(uint32_t *args, struct hres *r)
{
	CFNumberType t = (CFNumberType)A(1);
	if (t == kCFNumberLongType || t == kCFNumberCFIndexType || t == kCFNumberNSIntegerType) t = kCFNumberSInt32Type;
	if (t == kCFNumberCGFloatType) t = kCFNumberFloat32Type;
	RET(CFNumberGetValue(hobj_unwrap(A(0)), t, G2H(A(2))) ? 1 : 0);
}
static void t_CFNumberCreate(uint32_t *args, struct hres *r)
{
	CFNumberType t = (CFNumberType)A(1);
	if (t == kCFNumberLongType || t == kCFNumberCFIndexType || t == kCFNumberNSIntegerType) t = kCFNumberSInt32Type;
	if (t == kCFNumberCGFloatType) t = kCFNumberFloat32Type;
	RET(hobj_wrap((void *)CFNumberCreate(NULL, t, G2H(A(2)))));
}

static void t_CFUserNotificationDisplayAlert(uint32_t *args, struct hres *r)
{
	// timeout (double: 2 slots) flags icon sound loc header message default alt other *response
	NSString *h = hobj_unwrap(A(6)), *m = hobj_unwrap(A(7));
	fprintf(stderr, "[mac32] alert: %s\n  %s\n", h.UTF8String ?: "", m.UTF8String ?: "");
	if (A(11)) *(uint32_t *)G2H(A(11)) = kCFUserNotificationDefaultResponse;
	RET(0);
}

// CGL: object out-parameters become handles
static int pathconf32(const char *p,int n){
 int v=pathconf(p,n); LOG("pathconf: %s %d -> %d errno %d\n",p,n,v,errno);return v;
}
struct Renderer32{CGLRendererInfoObj info;int index,count;struct Renderer32 *base;};
static struct Renderer32 *query32(void *dev,int n){
 CGLRendererInfoObj info=NULL;GLint count=0;
 uint32_t mask=CGDisplayIDToOpenGLDisplayMask(CGMainDisplayID());
 if(CGLQueryRendererInfo(mask,&info,&count)||count<=0)return NULL;
 struct Renderer32 *list=calloc(count,sizeof *list);
 for(int i=0;i<count;i++)list[i]=(struct Renderer32){info,i,count,list};
 return list;
}
static struct Renderer32 *next32(struct Renderer32 *r){return r&&r->index+1<r->count?r+1:NULL;}
static int describe32(struct Renderer32 *r,int prop,GLint *out){
 if(!r||!out)return 0;
 if(prop==120||prop==121){GLint mb=0;
 if(!CGLDescribeRenderer(r->info,r->index,prop==120?131:132,&mb)&&mb>0){*out=MIN(mb,2047)*1048576;return 1;}}
 return !CGLDescribeRenderer(r->info,r->index,prop,out);
}
static void destroy32(struct Renderer32 *r){if(r){CGLDestroyRendererInfo(r->info);free(r->base);}}
static CGLPixelFormatObj agl_choose(void *dev,int n,int *a){
 (void)dev;(void)n;
 // AGL 8,9,10 are independent RGB widths. CGL 8 is the combined
 // color depth and CGL has no attributes 9 or 10.
 CGLPixelFormatAttribute list[128];int j=0,rgb[3]={0},bits=0;
 for(int i=0;a&&a[i]&&j<122&&i<126;i++){
  int k=a[i];
  if(k==4||k==53||k==54)continue;
  if(k>=8&&k<=10){rgb[k-8]=a[++i];continue;}
  if(k==50){bits=a[++i];continue;}
  list[j++]=k;
  if(k==7||k==11||k==12||k==13||k==14||k==55||k==56||k==70||k==84)list[j++]=a[++i];
 }
 int depth=MAX(bits,rgb[0]+rgb[1]+rgb[2]);
 if(depth>0){list[j++]=kCGLPFAColorSize;list[j++]=depth;}
 list[j]=0;
 GLint count=0;CGLPixelFormatObj pix=NULL;
 CGLError e=CGLChoosePixelFormat(list,&pix,&count);
 if(e)LOG("Studio32 pixel format status %d RGB %d %d %d combined %d\n",e,rgb[0],rgb[1],rgb[2],depth);return pix;
}
static CGLContextObj agl_create(CGLPixelFormatObj p,CGLContextObj share){
 CGLContextObj c=NULL;CGLError e=CGLCreateContext(p,share,&c);
 if(e||verbose)fprintf(stderr,"Studio32 context status %d shared %d\n",e,share!=NULL);return c;
}
static int agl_current(CGLContextObj c){CGLError e=CGLSetCurrentContext(c);if(!e)gl_last_context=c;return !e;}
#import <OpenGL/gl.h>
@interface NSView (MoviePort)
-(uint32_t)qdPort;
@end
extern NSView *moviePortView(g32 port);
static NSMutableDictionary *aglViews;
static _Thread_local int aglLast;
static NSValue *aglKey(CGLContextObj c){return [NSValue valueWithPointer:c];}
static int aglResult(CGLError e){if(e)aglLast=e;return !e;}
static int aglError(void){int err=aglLast;aglLast=0;return err;}
static int aglDisable32(CGLContextObj c,int cap){
 if(!c)return aglResult(kCGLBadContext);
 if(cap==255)return aglResult(CGLDisable(c,kCGLCESwapRectangle));
 return aglResult(CGLDisable(c,cap));
}
static int aglSet32(CGLContextObj c,int param,GLint *v){return aglResult(CGLSetParameter(c,param,v));}
static int aglGet32(CGLContextObj c,int param,GLint *v){return aglResult(CGLGetParameter(c,param,v));}
static void aglVersion32(int *a,int *b){if(a)*a=2;if(b)*b=1;}
#include "studio_targets.inc"
static int aglDraw32(CGLContextObj c,g32 port){
 if(!c)return aglResult(kCGLBadContext);
 if(!aglViews)aglViews=[NSMutableDictionary new];
 NSOpenGLContext *ctx=aglViews[aglKey(c)];
 if(!port){drop_rt32(c);[ctx clearDrawable];return 1;}
 NSView *v=moviePortView(port);
 if(!v)return aglResult(kCGLBadDrawable);
 if(movies_target32(v.window))return attach_rt32(c,port,v.bounds.size);
 drop_rt32(c);
 if(!ctx){
  ctx=[[[NSOpenGLContext alloc]initWithCGLContextObj:c]autorelease];
  if(!ctx)return aglResult(kCGLBadContext);
  aglViews[aglKey(c)]=ctx;
 }
 [v setWantsBestResolutionOpenGLSurface:NO];
 [ctx setView:v];[ctx update];
 extern void bind_surface32(NSView*);bind_surface32(v);
 GLint size[2]={(GLint)v.bounds.size.width,(GLint)v.bounds.size.height};
 if(size[0]>0&&size[1]>0){
  CGLSetParameter(c,kCGLCPSurfaceBackingSize,size);
  CGLEnable(c,kCGLCESurfaceBackingSize);
 }
 LOG("AGL32 attached %.0fx%.0f\n",v.bounds.size.width,v.bounds.size.height);
 return ctx.view==v;
}
static g32 aglDrawable32(CGLContextObj c){
 struct rt32 *off=lookup_rt32(c);if(off)return off->port;
 id v=[aglViews[aglKey(c)] view];return v?[(id)v qdPort]:0;
}
static int aglWindowed32(CGLContextObj c,int w,int h,int hz,int device){
 NSView *v=moviePortView(0);if(!v)return aglResult(kCGLBadDrawable);
 if(w>0&&h>0&&w<=4096&&h<=4096)[v.window setContentSize:NSMakeSize(w,h)];
 [v.window center];[v.window makeKeyAndOrderFront:nil];
 return aglDraw32(c,[(id)v qdPort]);
}
static int aglUpdate32(CGLContextObj c){if(!c)return 0;[aglViews[aglKey(c)] update];return 1;}
static void aglSwap32(CGLContextObj c){
 if(lookup_rt32(c)){
  CGLContextObj old=CGLGetCurrentContext();
  if(!CGLSetCurrentContext(c)){glFlush();CGLSetCurrentContext(old);}
  return;
 }
 static int reported=0;if(!reported++){LOG("AGL32 first buffer swap\n");}
 aglResult(CGLFlushDrawable(c));
 extern void sync_key32(void),menu_frame32(void);sync_key32();menu_frame32();
 if(NSThread.isMainThread){
  // Service macOS window requests during the Carbon-only game loop.
  static int pumping;static unsigned frame;
  if(!pumping&&!(++frame%6)){pumping=1;CFRunLoopRunInMode(kCFRunLoopDefaultMode,0,true);pumping=0;}
  extern unsigned studio_mixed_blocks(void);
  static unsigned last;
  unsigned blocks=studio_mixed_blocks();
  if(blocks&&(!last||blocks-last>=8192)){last=blocks;LOG("Audio32 game mixer produced %u non-silent blocks\n",blocks);}
 }
}
static int agl_destroy(CGLContextObj c){
 drop_rt32(c);
 if(gl_last_context==c)gl_last_context=NULL;
 [aglViews[aglKey(c)] clearDrawable];[aglViews removeObjectForKey:aglKey(c)];
 return !CGLDestroyContext(c);
}
static int agl_describe(CGLPixelFormatObj p,int a,int *out){return !CGLDescribePixelFormat(p,0,a,out);}
// Partial media bridge: initialize a real AVFoundation session per thread.

static __thread id media_queue;
static int start_media32(void){
 if(media_depth){media_depth++;return 0;}
 NSBundle *av=[NSBundle bundleWithPath:@"/System/Library/Frameworks/AVFoundation.framework"];
 if(![av load])return -2093;
 Class asset=NSClassFromString(@"AVURLAsset"), player=NSClassFromString(@"AVQueuePlayer");
 if(![asset respondsToSelector:@selector(audiovisualTypes)] || !player)return -2093;
 NSArray *types=[asset performSelector:@selector(audiovisualTypes)];
 if(![types containsObject:@"com.apple.quicktime-movie"])return -2093;
 media_queue=[[player alloc] init];
 if(!media_queue)return -108;
 media_depth=1;LOG("AVFoundation: QuickTime movie container recognized, queue opened\n");return 0;
}
static void stop_media32(void){
 if(media_depth && !--media_depth){[media_queue release];media_queue=nil;}
}
#include "movies.inc"
static void initcursor32(void){[[NSCursor arrowCursor] set];}
static void t_CGLChoosePixelFormat(uint32_t *args, struct hres *r)
{
	CGLPixelFormatObj pix = NULL;
	GLint n = 0;
	CGLError e = CGLChoosePixelFormat(G2H(A(0)), &pix, &n);
	*(g32 *)G2H(A(1)) = hobj_wrap(pix);
	if (A(2)) *(int32_t *)G2H(A(2)) = n;
	RET(e);
}
static void t_CGLCreateContext(uint32_t *args, struct hres *r)
{
	CGLContextObj c = NULL;
	CGLError e = CGLCreateContext(hobj_unwrap(A(0)), hobj_unwrap(A(1)), &c);
	*(g32 *)G2H(A(2)) = hobj_wrap(c);
	RET(e);
}
static void t_CGLQueryRendererInfo(uint32_t *args, struct hres *r)
{
	CGLRendererInfoObj ri = NULL;
	GLint n = 0;
	CGLError e = CGLQueryRendererInfo(A(0), &ri, &n);
	*(g32 *)G2H(A(1)) = hobj_wrap(ri);
	if (A(2)) *(int32_t *)G2H(A(2)) = n;
	RET(e);
}

// CGDisplayAvailableModes/CurrentMode return dictionaries keyed by
// kCGDisplayWidth etc. If this macOS no longer builds them, make our own.
static CFDictionaryRef mode_dict(CGDisplayModeRef m)
{
	NSMutableDictionary *d = [NSMutableDictionary dictionary];
	d[@"Width"] = @(CGDisplayModeGetWidth(m));
	d[@"Height"] = @(CGDisplayModeGetHeight(m));
	d[@"BitsPerPixel"] = @32;
	d[@"BitsPerSample"] = @8;
	d[@"SamplesPerPixel"] = @3;
	d[@"RefreshRate"] = @(CGDisplayModeGetRefreshRate(m) ?: 60);
	d[@"Mode"] = @(CGDisplayModeGetIODisplayModeID(m));
	d[@"IOFlags"] = @(CGDisplayModeGetIOFlags(m));
	d[@"UsableForDesktopGUI"] = @(CGDisplayModeIsUsableForDesktopGUI(m));
	return (CFDictionaryRef)CFBridgingRetain(d);
}
static void t_CGDisplayAvailableModes(uint32_t *args, struct hres *r)
{
	CFArrayRef a = CGDisplayAvailableModes(A(0));
	if (!a) {
		NSMutableArray *out = [NSMutableArray array];
		CFArrayRef ms = CGDisplayCopyAllDisplayModes(A(0), NULL);
		for (CFIndex i = 0; ms && i < CFArrayGetCount(ms); i++)
			[out addObject:(id)mode_dict((CGDisplayModeRef)CFArrayGetValueAtIndex(ms, i))];
		if (ms) CFRelease(ms);
		a = (CFArrayRef)CFBridgingRetain(out);
	}
	RET(hobj_wrap((void *)a));
}
static void t_CGDisplayCurrentMode(uint32_t *args, struct hres *r)
{
	CFDictionaryRef d = CGDisplayCurrentMode(A(0));
	if (!d) {
		CGDisplayModeRef m = CGDisplayCopyDisplayMode(A(0));
		d = mode_dict(m);
		CGDisplayModeRelease(m);
	}
	RET(hobj_wrap((void *)d));
}

static void init_zero(g32 a) { *(uint32_t *)G2H(a) = 0; }

// ---- more CoreFoundation ----------------------------------------------------------
// The guest passes &kCFTypeDictionaryKeyCallBacks etc.: our guest copies of
// those data symbols stand for the host's structs.
static g32 g_dkey, g_dval, g_arr, g_cskey;
static void init_cskey(g32 a) { g_cskey = a; }
static void init_dkey(g32 a) { g_dkey = a; }
static void init_dval(g32 a) { g_dval = a; }
static void init_arr(g32 a) { g_arr = a; }
static const void *cb_dict(g32 g)
{
	if (!g) return NULL;
	if (g == g_dkey) return &kCFTypeDictionaryKeyCallBacks;
	if (g == g_dval) return &kCFTypeDictionaryValueCallBacks;
	if (g == g_arr) return &kCFTypeArrayCallBacks;
	if (g == g_cskey) return &kCFCopyStringDictionaryKeyCallBacks;
	die("CF collection with custom callbacks (%#x) is not supported", g);
}
static void init_true(g32 a) { *(uint32_t *)G2H(a) = hobj_wrap((void *)kCFBooleanTrue); }
static void init_false(g32 a) { *(uint32_t *)G2H(a) = hobj_wrap((void *)kCFBooleanFalse); }
static void init_null(g32 a) { *(uint32_t *)G2H(a) = hobj_wrap((void *)kCFNull); }

static void t_CFDictionaryCreateMutable(uint32_t *args, struct hres *r)
{
	RET(hobj_wrap(CFDictionaryCreateMutable(NULL, (int32_t)A(1), cb_dict(A(2)), cb_dict(A(3)))));
}
static void t_CFArrayCreateMutable(uint32_t *args, struct hres *r)
{
	RET(hobj_wrap(CFArrayCreateMutable(NULL, (int32_t)A(1), cb_dict(A(2)))));
}
// arrays of guest handles -> host arrays of objects
static const void **unwrap_list(g32 v, int32_t n)
{
	const void **h = malloc(sizeof *h * (size_t)(n > 0 ? n : 1));
	for (int32_t i = 0; i < n; i++) h[i] = hobj_unwrap(((g32 *)G2H(v))[i]);
	return h;
}
static void t_CFArrayCreate(uint32_t *args, struct hres *r)
{
	int32_t n = (int32_t)A(2);
	const void **v = unwrap_list(A(1), n);
	RET(hobj_wrap((void *)CFArrayCreate(NULL, v, n, cb_dict(A(3)))));
	free(v);
}
static void t_CFDictionaryCreate(uint32_t *args, struct hres *r)
{
	int32_t n = (int32_t)A(3);
	const void **k = unwrap_list(A(1), n), **v = unwrap_list(A(2), n);
	RET(hobj_wrap((void *)CFDictionaryCreate(NULL, k, v, n, cb_dict(A(4)), cb_dict(A(5)))));
	free(k); free(v);
}
// CFRange {CFIndex loc, len}: two words by value; returned in edx:eax
static void t_CFStringFind(uint32_t *args, struct hres *r)
{
	CFRange rg = CFStringFind(hobj_unwrap(A(0)), hobj_unwrap(A(1)), A(2));
	r->rax = (uint32_t)rg.location | (uint64_t)(uint32_t)rg.length << 32;
}
static void t_CFStringGetBytes(uint32_t *args, struct hres *r)
{
	// str, CFRange (2 words), enc, lossByte, isExternal, buf, maxLen, *usedLen
	CFIndex used = 0;
	CFIndex n = CFStringGetBytes(hobj_unwrap(A(0)), CFRangeMake((int32_t)A(1), (int32_t)A(2)), A(3),
				     (UInt8)A(4), A(5) & 0xff, A(6) ? G2H(A(6)) : NULL, (int32_t)A(7), &used);
	if (A(8)) *(int32_t *)G2H(A(8)) = (int32_t)used;
	RET(n);
}
static int32_t w_CFStringGetMaximumSizeForEncoding(int32_t n, uint32_t e) { return (int32_t)CFStringGetMaximumSizeForEncoding(n, e); }
static int32_t w_CFDictionaryGetCount(CFDictionaryRef d) { return (int32_t)CFDictionaryGetCount(d); }
static int w_CFDictionaryContainsKey(CFDictionaryRef d, const void *k) { return CFDictionaryContainsKey(d, k) ? 1 : 0; }
static int w_CFURLGetFileSystemRepresentation(CFURLRef u, uint32_t res, UInt8 *b, int32_t n) { return CFURLGetFileSystemRepresentation(u, res & 0xff, b, n) ? 1 : 0; }
static int w_CFPreferencesAppSynchronize(CFStringRef a) { return CFPreferencesAppSynchronize(a) ? 1 : 0; }
static int32_t w_CFRunLoopRunInMode(CFStringRef m, double s, uint32_t once) { return CFRunLoopRunInMode(m, s, once & 0xff); }
static CFStringRef w_CFStringCreateWithBytes(CFAllocatorRef a, const UInt8 *b, int32_t n, uint32_t e, uint32_t ext)
{ return CFStringCreateWithBytes(a, b, n, e, ext & 0xff); }
static CFStringRef w_CFStringCreateWithCharacters(CFAllocatorRef a, const UniChar *c, int32_t n) { return CFStringCreateWithCharacters(a, c, n); }
static void w_CFStringGetCharacters(CFStringRef s, int32_t loc, int32_t len, UniChar *b) { CFStringGetCharacters(s, CFRangeMake(loc, len), b); }
static int32_t w_CFStringCompare(CFStringRef a, CFStringRef b, uint32_t f) { return (int32_t)CFStringCompare(a, b, f); }
static CFMutableStringRef w_CFStringCreateMutable(CFAllocatorRef a, int32_t n) { return CFStringCreateMutable(a, n); }
static int32_t w_CFStringGetIntValue(CFStringRef s) { return CFStringGetIntValue(s); }
static CFCharacterSetRef w_CFCharacterSetGetPredefined(int32_t s) { return CFCharacterSetGetPredefined(s); }
static int w_CFCharacterSetIsCharacterMember(CFCharacterSetRef s, uint32_t c) { return CFCharacterSetIsCharacterMember(s, (UniChar)c) ? 1 : 0; }
static int w_CFCharacterSetIsLongCharacterMember(CFCharacterSetRef s, uint32_t c) { return CFCharacterSetIsLongCharacterMember(s, c) ? 1 : 0; }
static CFDataRef w_CFDataCreate(CFAllocatorRef a, const UInt8 *b, int32_t n) { return CFDataCreate(a, b, n); }

const char *describe_obj(g32 g);
void *guest_main_cfbundle(void);

// CFArrayApplyFunction(array, CFRange{loc,len}, applier, context): call the 32-bit applier
static void t_CFArrayApplyFunction(uint32_t *args, struct hres *r)
{
	(void)r;
	CFArrayRef a = hobj_unwrap(A(0));
	for (uint32_t i = A(1); i < A(1) + A(2); i++)
		gcall(A(3), 2, hobj_wrap((void *)CFArrayGetValueAtIndex(a, i)), A(4));
}
// CFUUIDBytes is 16 bytes: passed by value (4 words), returned through a hidden pointer
static void t_CFUUIDGetConstantUUIDWithBytes(uint32_t *args, struct hres *r)
{
	uint8_t *b = (uint8_t *)&args[1];
	RET(hobj_wrap((void *)CFUUIDGetConstantUUIDWithBytes(NULL, b[0], b[1], b[2], b[3], b[4], b[5], b[6], b[7],
							       b[8], b[9], b[10], b[11], b[12], b[13], b[14], b[15])));
}
static void t_CFUUIDGetUUIDBytes(uint32_t *args, struct hres *r)
{
	CFUUIDBytes u = CFUUIDGetUUIDBytes(hobj_unwrap(A(1)));
	memcpy(G2H(A(0)), &u, 16);
	r->rax = A(0);
	r->flags |= F_POP4;
}
static void t_IORegistryEntryCreateCFProperties(uint32_t *args, struct hres *r)
{
	CFMutableDictionaryRef d = NULL;
	kern_return_t k = IORegistryEntryCreateCFProperties(A(0), &d, NULL, A(3));
	*(g32 *)G2H(A(1)) = hobj_wrap(d);
	RET(k);
}
static uint32_t w_CFGetTypeID(CFTypeRef o) { return (uint32_t)CFGetTypeID(o); }
static uint32_t w_CFArrayGetTypeID(void) { return (uint32_t)CFArrayGetTypeID(); }
static uint32_t w_CFDictionaryGetTypeID(void) { return (uint32_t)CFDictionaryGetTypeID(); }
static uint32_t w_CFStringGetTypeID(void) { return (uint32_t)CFStringGetTypeID(); }
static uint32_t w_CFNumberGetTypeID(void) { return (uint32_t)CFNumberGetTypeID(); }
static uint32_t w_CFDataGetTypeID(void) { return (uint32_t)CFDataGetTypeID(); }
static void t_GetGlobalMouse(uint32_t *args, struct hres *r)
{
	(void)r;
	extern int last_mouse_point32(CGPoint *);
	CGPoint p;
	if(!last_mouse_point32(&p)){
		CGEventRef e=CGEventCreate(NULL);
		p=e?CGEventGetLocation(e):CGPointZero;
		if(e)CFRelease(e);
	}
	extern CGPoint guest_mouse32(CGPoint);p=guest_mouse32(p);
	int16_t *pt = G2H(A(0));	// Point {v, h}
	pt[0] = (int16_t)p.y;
	pt[1] = (int16_t)p.x;
}
static void t_io_unsupported(uint32_t *args, struct hres *r) { (void)args; RET(0xe00002c7); }	// kIOReturnUnsupported
static void t_ff_none(uint32_t *args, struct hres *r) { (void)args; RET(0x80040001); }		// FFERR_NOINTERFACE
static int w_CFEqual(CFTypeRef a, CFTypeRef b) { return CFEqual(a, b) ? 1 : 0; }
static CFURLRef w_CFURLCreateWithBytes(CFAllocatorRef a, const UInt8 *b, int32_t n, uint32_t enc, CFURLRef base)
{ return CFURLCreateWithBytes(a, b, n, enc, base); }
static void t_CFStringCreateWithFormatAndArguments(uint32_t *args, struct hres *r)
{
	// alloc, formatOptions, format, ...: %@ handled by our formatter
	NSString *f = hobj_unwrap(A(2));
	int n;
	char *s = gvformat_objc(f.UTF8String, G2H(A(3)), &n, describe_obj);
	RET(hobj_wrap((void *)CFStringCreateWithCString(NULL, s, kCFStringEncodingUTF8)));
	free(s);
}
static void t_CFStringCreateWithFormat(uint32_t *args, struct hres *r)
{
	// alloc, formatOptions, format, ...: %@ handled by our formatter
	NSString *f = hobj_unwrap(A(2));
	int n;
	char *s = gvformat_objc(f.UTF8String, &args[3], &n, describe_obj);
	RET(hobj_wrap((void *)CFStringCreateWithCString(NULL, s, kCFStringEncodingUTF8)));
	free(s);
}
// Cursor warps require physical coordinates even though the game
// addresses the emulated display from zero.
CGRect movies_display32(CGDirectDisplayID d){
 extern CGRect physical_surface32(void);
 CGRect desktop=CGDisplayBounds(d),s=physical_surface32();
 return !CGRectIsNull(s)&&CGRectIntersectsRect(s,desktop)?s:desktop;
}
// CGRect return: four floats through the hidden pointer on i386
static void t_CGDisplayBounds(uint32_t *args, struct hres *r)
{
	CGRect b = movies_display32(A(1));
 extern CGRect physical_surface32(void);
 if(CGRectEqualToRect(b,physical_surface32()))b.origin=CGPointZero;
	float *g = G2H(A(0));
	g[0] = (float)b.origin.x; g[1] = (float)b.origin.y; g[2] = (float)b.size.width; g[3] = (float)b.size.height;
	r->rax = A(0);
	r->flags |= F_POP4;
}
static CFArrayRef w_CFNetworkCopyProxiesForURL(CFURLRef u, CFDictionaryRef s) { return CFNetworkCopyProxiesForURL(u, s); }
static CFArrayRef w_CFNetworkCopyProxiesForAutoConfigurationScript(CFStringRef s, CFURLRef u, uint32_t err)
{
	if (err) *(uint32_t *)G2H(err) = 0;
	return CFNetworkCopyProxiesForAutoConfigurationScript(s, u, NULL);
}
#define KEY(sym) static void init_##sym(g32 a) { *(uint32_t *)G2H(a) = hobj_wrap((void *)sym); }
KEY(kCFProxyAutoConfigurationURLKey) KEY(kCFProxyHostNameKey) KEY(kCFProxyPasswordKey)
KEY(kCFProxyPortNumberKey) KEY(kCFProxyTypeAutoConfigurationURL) KEY(kCFProxyTypeHTTP)
KEY(kCFProxyTypeKey) KEY(kCFProxyTypeNone) KEY(kCFProxyUsernameKey)
#define DKEY(sym) D("_" #sym, 4, init_##sym)

static int w_CGLSetCurrentContext(CGLContextObj c) { if (c) gl_last_context = c; return CGLSetCurrentContext(c); }

static struct hfn apple[] = {
	// CoreFoundation
	G("_CFArrayGetCount", w_CFArrayGetCount, "i:o"),
	G("_CFArrayGetValueAtIndex", w_CFArrayGetValueAtIndex, "o:oi"),
	G("_CFBooleanGetValue", w_CFBooleanGetValue, "i:o"),
	R("_CFDataGetBytePtr", t_CFDataGetBytePtr),
	G("_CFDataGetLength", w_CFDataGetLength, "i:o"),
	G("_CFDictionaryGetValue", CFDictionaryGetValue, "o:oo"),
	R("_CFNumberGetValue", t_CFNumberGetValue), R("_CFNumberCreate", t_CFNumberCreate),
	G("_CFRelease", CFRelease, "v:o"), G("_CFRetain", CFRetain, "o:o"),
	G("_CFStringCreateWithCString", CFStringCreateWithCString, "o:opu"),
	G("_CFStringGetSystemEncoding", CFStringGetSystemEncoding, "u:"),
	G("_CFStringGetLength", w_CFStringGetLength, "i:o"),
	G("_CFStringGetCString", w_CFStringGetCString, "i:opiu"),
	G("_CFURLCreateWithFileSystemPath", CFURLCreateWithFileSystemPath, "o:ooii"),
	R("_CFUserNotificationDisplayAlert", t_CFUserNotificationDisplayAlert),
	D("_kCFAllocatorDefault", 4, init_zero),
	D("_kCFTypeDictionaryKeyCallBacks", 32, init_dkey), D("_kCFTypeDictionaryValueCallBacks", 32, init_dval),
	D("_kCFTypeArrayCallBacks", 32, init_arr), D("_kCFCopyStringDictionaryKeyCallBacks", 32, init_cskey),
	D("_kCFBooleanTrue", 4, init_true), D("_kCFBooleanFalse", 4, init_false), D("_kCFNull", 4, init_null),
	R("_CFDictionaryCreateMutable", t_CFDictionaryCreateMutable), R("_CFArrayCreateMutable", t_CFArrayCreateMutable),
	R("_CFArrayCreate", t_CFArrayCreate), R("_CFDictionaryCreate", t_CFDictionaryCreate),
	G("_CFDictionarySetValue", CFDictionarySetValue, "v:ooo"), G("_CFDictionaryAddValue", CFDictionaryAddValue, "v:ooo"),
	G("_CFDictionaryRemoveValue", CFDictionaryRemoveValue, "v:oo"),
	G("_CFDictionaryGetCount", w_CFDictionaryGetCount, "i:o"),
	G("_CFDictionaryContainsKey", w_CFDictionaryContainsKey, "i:oo"),
	G("_CFArrayAppendValue", CFArrayAppendValue, "v:oo"),
	G("_CFStringCompare", w_CFStringCompare, "i:oou"),
	G("_CFCharacterSetGetPredefined", w_CFCharacterSetGetPredefined, "o:i"),
	G("_CFCharacterSetIsCharacterMember", w_CFCharacterSetIsCharacterMember, "i:ou"),
	G("_CFCharacterSetIsLongCharacterMember", w_CFCharacterSetIsLongCharacterMember, "i:ou"),
	G("_CFDataCreate", w_CFDataCreate, "o:opi"),
	R("_CFStringFind", t_CFStringFind), R("_CFStringGetBytes", t_CFStringGetBytes),
	G("_CFStringCreateWithBytes", w_CFStringCreateWithBytes, "o:opiuu"),
	G("_CFStringCreateWithCharacters", w_CFStringCreateWithCharacters, "o:opi"),
	G("_CFStringGetCharacters", w_CFStringGetCharacters, "v:oiip"),
	G("_CFStringCreateMutable", w_CFStringCreateMutable, "o:oi"),
	G("_CFStringAppend", CFStringAppend, "v:oo"),
	G("_CFStringAppendCString", CFStringAppendCString, "v:opu"),
	G("_CFStringCreateCopy", CFStringCreateCopy, "o:oo"),
	G("_CFStringGetCStringPtr", CFStringGetCStringPtr, "S:ou"),
	G("_CFStringGetMaximumSizeForEncoding", w_CFStringGetMaximumSizeForEncoding, "i:iu"),
	G("_CFStringGetIntValue", w_CFStringGetIntValue, "i:o"),
	G("_CFStringGetDoubleValue", CFStringGetDoubleValue, "d:o"),
	G("_CFStringLowercase", CFStringLowercase, "v:oo"), G("_CFStringUppercase", CFStringUppercase, "v:oo"),
	G("_CFCopyDescription", CFCopyDescription, "o:o"), G("_CFShow", CFShow, "v:o"),
	G("_CFBundleGetMainBundle", guest_main_cfbundle, "o:"),
	G("_CFBundleGetBundleWithIdentifier", CFBundleGetBundleWithIdentifier, "o:o"),
	G("_CFBundleGetIdentifier", CFBundleGetIdentifier, "o:o"),
	G("_CFBundleCopyResourcesDirectoryURL", CFBundleCopyResourcesDirectoryURL, "o:o"),
	G("_CFBundleCopyBundleURL", CFBundleCopyBundleURL, "o:o"),
	G("_CFBundleGetValueForInfoDictionaryKey", CFBundleGetValueForInfoDictionaryKey, "o:oo"),
	G("_CFURLGetFileSystemRepresentation", w_CFURLGetFileSystemRepresentation, "i:oupi"),
	G("_CFURLCopyFileSystemPath", CFURLCopyFileSystemPath, "o:oi"),
	G("_CFPreferencesCopyAppValue", CFPreferencesCopyAppValue, "o:oo"),
	G("_CFPreferencesSetAppValue", CFPreferencesSetAppValue, "v:ooo"),
	G("_CFPreferencesAppSynchronize", w_CFPreferencesAppSynchronize, "i:o"),
	G("_CFLocaleCopyCurrent", CFLocaleCopyCurrent, "o:"), G("_CFLocaleGetIdentifier", CFLocaleGetIdentifier, "o:o"),
	G("_CFLocaleCopyPreferredLanguages", CFLocaleCopyPreferredLanguages, "o:"),
	G("_CFAbsoluteTimeGetCurrent", CFAbsoluteTimeGetCurrent, "d:"),
	G("_CFRunLoopGetCurrent", CFRunLoopGetCurrent, "o:"), G("_CFRunLoopGetMain", CFRunLoopGetMain, "o:"),
	G("_CFRunLoopRunInMode", w_CFRunLoopRunInMode, "i:odu"),
	G("_CFUUIDCreate", CFUUIDCreate, "o:o"), G("_CFUUIDCreateString", CFUUIDCreateString, "o:oo"),
	G("_CFEqual", w_CFEqual, "i:oo"),
	R("_CFStringCreateWithFormatAndArguments",t_CFStringCreateWithFormatAndArguments), R("_CFStringCreateWithFormat", t_CFStringCreateWithFormat),
	G("_CFURLCreateWithBytes", w_CFURLCreateWithBytes, "o:opiuo"),
	R("_CGDisplayBounds", t_CGDisplayBounds),
	R("_CFArrayApplyFunction", t_CFArrayApplyFunction),
	R("_CFUUIDGetConstantUUIDWithBytes", t_CFUUIDGetConstantUUIDWithBytes),
	R("_CFUUIDGetUUIDBytes", t_CFUUIDGetUUIDBytes),
	G("_CFGetTypeID", w_CFGetTypeID, "u:o"), G("_CFArrayGetTypeID", w_CFArrayGetTypeID, "u:"),
	G("_CFDictionaryGetTypeID", w_CFDictionaryGetTypeID, "u:"), G("_CFStringGetTypeID", w_CFStringGetTypeID, "u:"),
	G("_CFNumberGetTypeID", w_CFNumberGetTypeID, "u:"), G("_CFDataGetTypeID", w_CFDataGetTypeID, "u:"),
	G("_IOMasterPort", IOMasterPort, "i:up"),
	R("_IORegistryEntryCreateCFProperties", t_IORegistryEntryCreateCFProperties),
	R("_IOCreatePlugInInterfaceForService", t_io_unsupported),
	R("_FFIsForceFeedback", t_ff_none), R("_FFCreateDevice", t_ff_none),
	R("_FFReleaseDevice", t_ff_none), R("_FFDeviceEscape", t_ff_none),
	G("_CSCopyUserName",CSCopyUserName,"o:B"), G("_CSCopyMachineName",CSCopyMachineName,"o:"),
 G("_ConvertUTCToLocalDateTime",localdate32,"i:pp"), G("_LongSecondsToDate",secondsdate32,"v:pp"),
 R("_GetGlobalMouse", t_GetGlobalMouse),
	G("_CGGetActiveDisplayList", CGGetActiveDisplayList, "i:upp"),
	G("_SCDynamicStoreCopyProxies", SCDynamicStoreCopyProxies, "o:o"),
	G("_CFNetworkCopyProxiesForURL", w_CFNetworkCopyProxiesForURL, "o:oo"),
	G("_CFNetworkCopyProxiesForAutoConfigurationScript", w_CFNetworkCopyProxiesForAutoConfigurationScript, "o:oop"),
	DKEY(kCFProxyAutoConfigurationURLKey), DKEY(kCFProxyHostNameKey), DKEY(kCFProxyPasswordKey),
	DKEY(kCFProxyPortNumberKey), DKEY(kCFProxyTypeAutoConfigurationURL), DKEY(kCFProxyTypeHTTP),
	DKEY(kCFProxyTypeKey), DKEY(kCFProxyTypeNone), DKEY(kCFProxyUsernameKey),
	// CoreGraphics
	G("_CGGetLastMouseDelta", CGGetLastMouseDelta, "v:pp"),
	R("_CGDisplayAvailableModes", t_CGDisplayAvailableModes),
	R("_CGDisplayCurrentMode", t_CGDisplayCurrentMode),
	G("_CGDisplayCopyDisplayMode", CGDisplayCopyDisplayMode, "o:u"),
	G("_CGDisplayCopyAllDisplayModes", CGDisplayCopyAllDisplayModes, "o:uo"),
	G("_CGDisplayModeGetWidth", w_CGDisplayModeGetWidth, "u:o"),
	G("_CGDisplayModeGetHeight", w_CGDisplayModeGetHeight, "u:o"),
	G("_CGDisplayModeGetRefreshRate", CGDisplayModeGetRefreshRate, "d:o"),
	G("_CGDisplayModeGetIODisplayModeID", CGDisplayModeGetIODisplayModeID, "i:o"),
	G("_CGDisplayModeRelease", CGDisplayModeRelease, "v:o"),
	G("_CGDisplayModeRetain", CGDisplayModeRetain, "o:o"),
	G("_CGDisplayHideCursor", CGDisplayHideCursor, "i:u"),
	G("_CGDisplayShowCursor", CGDisplayShowCursor, "i:u"),
	G("_CGCursorIsVisible", w_CGCursorIsVisible, "i:"),
	G("_CGWarpMouseCursorPosition", w_CGWarpMouseCursorPosition, "i:ff"),
	G("_CGAssociateMouseAndMouseCursorPosition", CGAssociateMouseAndMouseCursorPosition, "i:i"),
	G("_CGWindowLevelForKey", CGWindowLevelForKey, "i:i"),
	G("_CGDisplayIDToOpenGLDisplayMask", CGDisplayIDToOpenGLDisplayMask, "u:u"),
	G("_CGOpenGLDisplayMaskToDisplayID", CGOpenGLDisplayMaskToDisplayID, "u:u"),
	G("_CGDisplayIsActive", w_CGDisplayIsActive, "i:u"),
	G("_CGDisplayPixelsHigh", w_CGDisplayPixelsHigh, "u:u"),
	G("_CGDisplayPixelsWide", w_CGDisplayPixelsWide, "u:u"),
	G("_CGMainDisplayID", CGMainDisplayID, "u:"),
	G("_CGDisplayIOServicePort", CGDisplayIOServicePort, "u:u"),
	G("_CGSetDisplayTransferByTable", CGSetDisplayTransferByTable, "i:uuppp"),
	G("_CGImageSourceCreateWithURL", CGImageSourceCreateWithURL, "o:oo"),
	G("_CGImageSourceCreateImageAtIndex", CGImageSourceCreateImageAtIndex, "o:oio"),
	// IOKit (io_object_t are 32-bit Mach port names on both sides)
	D("_kIOMasterPortDefault", 4, init_zero),
	G("_IOServiceMatching", IOServiceMatching, "o:p"),
	G("_IOServiceGetMatchingServices", IOServiceGetMatchingServices, "i:uop"),
	G("_IOIteratorNext", IOIteratorNext, "u:u"),
	G("_IOObjectRelease", IOObjectRelease, "i:u"),
	G("_IORegistryEntryCreateCFProperty", IORegistryEntryCreateCFProperty, "o:uoou"),
	G("_IORegistryEntrySearchCFProperty", IORegistryEntrySearchCFProperty, "o:upoou"),
	G("_IORegistryEntryGetParentEntry", IORegistryEntryGetParentEntry, "i:upp"),
	// Carbon
	G("_Gestalt", w_Gestalt, "i:up"),
	G("_GetCurrentEventButtonState", w_GetCurrentEventButtonState, "u:"),
	G("_GetCurrentKeyModifiers", GetCurrentKeyModifiers, "u:"),
	G("_SetFrontProcess", w_SetFrontProcess, "i:p"),
	G("_TransformProcessType", w_TransformProcessType, "i:pu"),
	G("_CPSEnableForegroundOperation", w_CPSEnableForegroundOperation, "i:p"),
	G("_CPSSetFrontProcess", w_CPSSetFrontProcess, "i:p"),
	G("_SetSystemUIMode", w_SetSystemUIMode, "i:uu"),
	// CGL
	G("_pathconf",pathconf32,"i:pi"), G("_FixRatio",FixRatio,"i:ii"), G("_X2Fix",X2Fix,"i:d"), G("_aglQueryRendererInfo",query32,"o:pi"), G("_aglNextRendererInfo",next32,"o:o"),
 G("_aglDescribeRenderer",describe32,"i:oip"), G("_aglDestroyRendererInfo",destroy32,"v:o"),
 G("!_glReadBuffer",read_rt32,"v:u"),G("!_glDrawBuffer",draw_rt32,"v:u"),
 G("!_glCopyTexImage2D",copy_rt32,"v:uiuiiiii"),G("_aglSurfaceTexture",surface_texture32,"i:ouuo"),
 G("_aglChoosePixelFormat",agl_choose,"o:pip"),G("_aglCreateContext",agl_create,"o:oo"),
 G("_aglDestroyPixelFormat",CGLDestroyPixelFormat,"v:o"), G("_aglDestroyContext",agl_destroy,"i:o"),
 G("_aglSetCurrentContext",agl_current,"i:o"),G("_aglGetCurrentContext",CGLGetCurrentContext,"o:"),
 G("_FreeMem",freeMem32,"i:"),G("_BlockMoveData",moveBytes32,"v:ppu"),
 G("_aglGetVersion",aglVersion32,"v:pp"),G("_aglGetError",aglError,"i:"),
 G("_aglGetDrawable",aglDrawable32,"u:o"),G("_aglSetDrawable",aglDraw32,"i:ou"),
 G("_aglSetInteger",aglSet32,"i:oip"),G("_aglGetInteger",aglGet32,"i:oip"),
 G("_aglDisable",aglDisable32,"i:oi"),G("_aglSetFullScreen",aglWindowed32,"i:oiiii"),
 G("_aglUpdateContext",aglUpdate32,"i:o"),G("_aglSwapBuffers",aglSwap32,"v:o"),
 G("_aglDescribePixelFormat",agl_describe,"i:oip"),
 G("_EnterMovies",start_media32,"i:"), G("_ExitMovies",stop_media32,"v:"), G("_NSApplicationLoad",NSApplicationLoad,"b:"), G("_InitCursor",initcursor32,"v:"),
 R("_CGLChoosePixelFormat", t_CGLChoosePixelFormat),
	R("_CGLCreateContext", t_CGLCreateContext),
	R("_CGLQueryRendererInfo", t_CGLQueryRendererInfo),
	G("_CGLDestroyContext", CGLDestroyContext, "i:o"),
	G("_CGLDestroyPixelFormat", CGLDestroyPixelFormat, "i:o"),
	G("_CGLDestroyRendererInfo", CGLDestroyRendererInfo, "i:o"),
	G("_CGLSetCurrentContext", w_CGLSetCurrentContext, "i:o"),
	G("_CGLGetCurrentContext", CGLGetCurrentContext, "o:"),
	G("_CGLEnable", CGLEnable, "i:ou"),
	G("_CGLDisable", CGLDisable, "i:ou"),
	G("_CGLSetParameter", CGLSetParameter, "i:oup"),
	G("_CGLGetParameter", CGLGetParameter, "i:oup"),
	G("_CGLDescribeRenderer", CGLDescribeRenderer, "i:oiup"),
	G("_CGLFlushDrawable", CGLFlushDrawable, "i:o"),
	G("_CGLLockContext", CGLLockContext, "i:o"),
	G("_CGLUnlockContext", CGLUnlockContext, "i:o"),
};

void thunks_apple_init(void) { REGISTER(apple); REGISTER(moviesAPI); }
