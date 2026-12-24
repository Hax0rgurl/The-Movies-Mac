// More of CoreFoundation, CoreGraphics, CoreVideo, IOKit, Carbon and AppKit:
// what SDL2 (GoldSrc's window and input layer) and the GoldSrc engine call.
#import <AppKit/AppKit.h>
#import <Carbon/Carbon.h>
#import <CoreVideo/CoreVideo.h>
#import <IOKit/IOKitLib.h>
#import <IOKit/hid/IOHIDManager.h>
#import <IOKit/pwr_mgt/IOPMLib.h>
#import <IOKit/graphics/IOGraphicsLib.h>
#import <AudioToolbox/AudioToolbox.h>
#import <CoreAudio/CoreAudio.h>
#include <mach/mach.h>
#include "thunks.h"

#define U32(a) (*(uint32_t *)G2H(a))
static float F32(uint32_t w) { float f; memcpy(&f, &w, 4); return f; }

// ---- CoreFoundation -----------------------------------------------------------
static void t_CFDictionaryGetValueIfPresent(uint32_t *args, struct hres *r)
{
	const void *v = NULL;
	Boolean ok = CFDictionaryGetValueIfPresent(hobj_unwrap(A(0)), hobj_unwrap(A(1)), &v);
	if (A(2)) U32(A(2)) = ok ? hobj_wrap((void *)v) : 0;
	RET(ok);
}
static void t_CFPropertyListCreateFromXMLData(uint32_t *args, struct hres *r)
{
	CFStringRef err = NULL;
	CFPropertyListRef p = CFPropertyListCreateFromXMLData(NULL, hobj_unwrap(A(1)), A(2), &err);
	if (A(3)) U32(A(3)) = err ? hobj_wrap((void *)err) : 0;
	RET(hobj_wrap((void *)p));
}
static void t_CFSetGetValues(uint32_t *args, struct hres *r)
{
	(void)r;
	CFSetRef s = hobj_unwrap(A(0));
	CFIndex n = CFSetGetCount(s);
	const void **v = malloc(sizeof *v * (size_t)(n ? n : 1));
	CFSetGetValues(s, v);
	for (CFIndex i = 0; i < n; i++) ((g32 *)G2H(A(1)))[i] = hobj_wrap((void *)v[i]);
	free(v);
}
static void t_CFURLCreateDataAndPropertiesFromResource(uint32_t *args, struct hres *r)
{
	CFDataRef d = NULL;
	CFDictionaryRef props = NULL;
	SInt32 err = 0;
	Boolean ok = CFURLCreateDataAndPropertiesFromResource(NULL, hobj_unwrap(A(1)), A(2) ? &d : NULL,
							      A(3) ? &props : NULL, hobj_unwrap(A(4)), &err);
	if (A(2)) U32(A(2)) = hobj_wrap((void *)d);
	if (A(3)) U32(A(3)) = hobj_wrap((void *)props);
	if (A(5)) U32(A(5)) = (uint32_t)err;
	RET(ok);
}

// run loop sources with a guest perform callback
// i386 context: version info retain release copyDescription equal hash schedule cancel perform
struct gsource { g32 perform, info; };
static void source_perform(void *p) { struct gsource *s = p; gcall(s->perform, 1, s->info); }
static void t_CFRunLoopSourceCreate(uint32_t *args, struct hres *r)
{
	g32 c = A(2);
	if (U32(c)) die("CFRunLoopSourceCreate: version %u sources are not bridged", U32(c));
	struct gsource *s = malloc(sizeof *s);
	s->perform = U32(c + 36);
	s->info = U32(c + 4);
	CFRunLoopSourceContext hc = { .info = s, .perform = source_perform };
	RET(hobj_wrap(CFRunLoopSourceCreate(NULL, (CFIndex)(int32_t)A(1), &hc)));
}
// old SDL adds the (absent) notification port's source without checking it
static void t_CFRunLoopAddSource(uint32_t *args, struct hres *r)
{
	(void)r;
	if (A(1)) CFRunLoopAddSource(hobj_unwrap(A(0)), hobj_unwrap(A(1)), hobj_unwrap(A(2)));
}
static void silent_port(CFMachPortRef p, void *m, CFIndex n, void *i) { (void)p; (void)m; (void)n; (void)i; }
static void t_CGEventTapCreate(uint32_t *args, struct hres *r)
{
	(void)args;
	RET(getenv("MAC32_FAKE_EVENT_TAP") ? hobj_wrap(CFMachPortCreate(NULL, silent_port, NULL, NULL)) : 0);
}
static CFRunLoopSourceRef w_CFMachPortCreateRunLoopSource(void *a, CFMachPortRef p, int order) { (void)a; return CFMachPortCreateRunLoopSource(NULL, p, order); }
static void init_rlmode(g32 a) { U32(a) = hobj_wrap((void *)kCFRunLoopDefaultMode); }
static void init_rlcommon(g32 a) { U32(a) = hobj_wrap((void *)kCFRunLoopCommonModes); }

// ---- CoreGraphics displays --------------------------------------------------------
// Display capture and fades would take the user's screens over (and leave them
// black if the game died); the game gets a borderless window instead.
static void t_ok(uint32_t *args, struct hres *r) { (void)args; RET(0); }
static void t_fade_reserve(uint32_t *args, struct hres *r) { if (A(1)) U32(A(1)) = 1; RET(0); }
static int w_CGDisplayIsMain(uint32_t d) { return CGDisplayIsMain(d); }
static uint32_t w_CGDisplayModeGetIOFlags(CGDisplayModeRef m) { return CGDisplayModeGetIOFlags(m); }
static int w_CGDisplayModeIsUsableForDesktopGUI(CGDisplayModeRef m) { return CGDisplayModeIsUsableForDesktopGUI(m); }
static CFStringRef w_CGDisplayModeCopyPixelEncoding(CGDisplayModeRef m)
{
	(void)m;
	return CFStringCreateCopy(NULL, CFSTR(IO32BitDirectPixels));	// what every mode reported on 32-bit macOS
}
static void t_CGDisplayMoveCursorToPoint(uint32_t *args, struct hres *r)
{
	extern CGRect movies_display32(CGDirectDisplayID);
 CGRect screen=movies_display32(A(0)),desktop=CGDisplayBounds(A(0));
 CGPoint where=CGPointMake(F32(A(1))+screen.origin.x-desktop.origin.x,
                            F32(A(2))+screen.origin.y-desktop.origin.y);
 RET(CGDisplayMoveCursorToPoint(A(0),where));
}
static void t_CGDisplayScreenSize(uint32_t *args, struct hres *r)
{
	CGSize s = CGDisplayScreenSize(A(0));
	float f[2] = { (float)s.width, (float)s.height };
	memcpy(&r->rax, f, 8);
}
static void t_CGRectIntersection(uint32_t *args, struct hres *r)
{
	CGRect a = CGRectMake(F32(A(1)), F32(A(2)), F32(A(3)), F32(A(4)));
	CGRect b = CGRectMake(F32(A(5)), F32(A(6)), F32(A(7)), F32(A(8)));
	CGRect c = CGRectIntersection(a, b);
	float *g = G2H(A(0));
	g[0] = (float)c.origin.x; g[1] = (float)c.origin.y; g[2] = (float)c.size.width; g[3] = (float)c.size.height;
	if (CGRectIsNull(c)) { g[0] = g[1] = INFINITY; g[2] = g[3] = 0; }
	r->rax = A(0);
	r->flags |= F_POP4;
}
static void t_CGRectIsNull(uint32_t *args, struct hres *r)
{
	RET(CGRectIsNull(CGRectMake(F32(A(0)), F32(A(1)), F32(A(2)), F32(A(3)))));
}
static void init_dupmodes(g32 a) { U32(a) = hobj_wrap((void *)kCGDisplayShowDuplicateLowResolutionModes); }
static uint32_t w_CGDisplayModeGetPixelWidth(CGDisplayModeRef m) { return (uint32_t)CGDisplayModeGetPixelWidth(m); }
static uint32_t w_CGDisplayModeGetPixelHeight(CGDisplayModeRef m) { return (uint32_t)CGDisplayModeGetPixelHeight(m); }
static int w_CGShieldingWindowLevel(void) { return CGShieldingWindowLevel(); }
static void init_utfileurl(g32 a) { U32(a) = hobj_wrap((void *)kUTTypeFileURL); }
static void init_black(g32 a) { U32(a) = hobj_wrap((void *)kCGColorBlack); }
static CGColorRef w_CGColorGetConstantColor(CFStringRef n) { return CGColorGetConstantColor(n); }

// private WindowServer calls SDL uses to keep Cmd-Tab working in fullscreen
extern uint32_t _CGSDefaultConnection(void);
extern int CGSSetGlobalHotKeyOperatingMode(uint32_t conn, int mode);
static uint32_t w_CGSDefaultConnection(void) { return _CGSDefaultConnection(); }
static int w_CGSSetGlobalHotKeyOperatingMode(uint32_t c, int m) { return CGSSetGlobalHotKeyOperatingMode(c, m); }

// ---- CoreVideo ----------------------------------------------------------------------
static void t_CVDisplayLinkCreateWithCGDisplay(uint32_t *args, struct hres *r)
{
	CVDisplayLinkRef l = NULL;
	CVReturn rc = CVDisplayLinkCreateWithCGDisplay(A(0), &l);
	U32(A(1)) = hobj_wrap(l);
	RET(rc);
}
static void t_CVDisplayLinkGetNominalOutputVideoRefreshPeriod(uint32_t *args, struct hres *r)
{
	CVTime t = CVDisplayLinkGetNominalOutputVideoRefreshPeriod(hobj_unwrap(A(1)));
	uint8_t *g = G2H(A(0));	// int64 timeValue, int32 timeScale, int32 flags
	memcpy(g, &t.timeValue, 8);
	memcpy(g + 8, &t.timeScale, 4);
	memcpy(g + 12, &t.flags, 4);
	r->rax = A(0);
	r->flags |= F_POP4;
}
static void w_CVDisplayLinkRelease(CVDisplayLinkRef l) { CVDisplayLinkRelease(l); }

// ---- IOKit -----------------------------------------------------------------------------
// HID: a real manager that never reports devices, so SDL sees no game
// controllers (their callbacks are not bridged yet) and asks for no permission.
static IOHIDManagerRef w_IOHIDManagerCreate(void *alloc, uint32_t opts) { (void)alloc; return IOHIDManagerCreate(NULL, opts); }
static void w_IOHIDManagerSetDeviceMatchingMultiple(IOHIDManagerRef m, CFArrayRef a) { IOHIDManagerSetDeviceMatchingMultiple(m, a); }
static void t_nothing(uint32_t *args, struct hres *r) { (void)args; (void)r; }
static void t_zero(uint32_t *args, struct hres *r) { (void)args; RET(0); }
static void t_IOServiceAddMatchingNotification(uint32_t *args, struct hres *r)
{
	if (A(4)) U32(A(4)) = 0;
	RET(kIOReturnUnsupported);
}
static void t_IOServiceAddInterestNotification(uint32_t *args, struct hres *r)
{
	if (A(5)) U32(A(5)) = 0;	// (port, service, type, callback, refcon, *notification)
	RET(kIOReturnUnsupported);
}
// mac32 hands out no notification ports, but SDL 1.2 adds the port's run-loop
// source and then CFReleases it whether or not registration worked: give it
// a fresh source that never fires (its release then balances).
static void quiet_perform(void *info) { (void)info; }
static void t_IONotificationPortGetRunLoopSource(uint32_t *args, struct hres *r)
{
	(void)args;
	CFRunLoopSourceContext c = { .perform = quiet_perform };
	RET(hobj_wrap((void *)CFRunLoopSourceCreate(NULL, 0, &c)));
}
static uint32_t w_IONotificationPortGetMachPort(IONotificationPortRef p) { return IONotificationPortGetMachPort(p); }
static int w_IOIteratorIsValid(uint32_t i) { return IOIteratorIsValid(i); }
static int w_IOObjectIsEqualTo(uint32_t a, uint32_t b) { return IOObjectIsEqualTo(a, b); }
static int w_IOObjectRetain(uint32_t o) { return IOObjectRetain(o); }
static CFDictionaryRef w_IODisplayCreateInfoDictionary(uint32_t s, uint32_t o) { return IODisplayCreateInfoDictionary(s, o); }
static void t_IOPMAssertionCreateWithDescription(uint32_t *args, struct hres *r)
{
	double timeout;
	memcpy(&timeout, &args[5], 8);
	IOPMAssertionID id = 0;
	IOReturn rc = IOPMAssertionCreateWithDescription(hobj_unwrap(A(0)), hobj_unwrap(A(1)), hobj_unwrap(A(2)),
							  hobj_unwrap(A(3)), hobj_unwrap(A(4)), timeout, hobj_unwrap(A(7)), &id);
	if (A(8)) U32(A(8)) = id;	// (type, name, details, reason, bundle, double timeout, timeoutAction, *id)
	RET(rc);
}
static int w_IOPMAssertionRelease(uint32_t id) { return IOPMAssertionRelease(id); }

// ---- keyboard layout ---------------------------------------------------------------------
static TISInputSourceRef w_TISCopyCurrentKeyboardLayoutInputSource(void) { return TISCopyCurrentKeyboardLayoutInputSource(); }
static void *w_TISGetInputSourceProperty(TISInputSourceRef s, CFStringRef k) { return TISGetInputSourceProperty(s, k); }
static void init_uchr(g32 a) { U32(a) = hobj_wrap((void *)kTISPropertyUnicodeKeyLayoutData); }
// KL exposes a borrowed uchr address. Cache a guest-sized copy of the
// selected layout and update it when the active layout changes.
static __thread TISInputSourceRef currentLayout;
static __thread g32 layoutBytes;
static int klCurrent(g32 *out){
 if(!out)return paramErr;
 TISInputSourceRef src=TISCopyCurrentKeyboardLayoutInputSource();
 if(!src)return -192;
 if(currentLayout&&CFEqual(src,currentLayout))CFRelease(src);
 else{
  if(currentLayout)CFRelease(currentLayout);
  currentLayout=src;gfree(layoutBytes);layoutBytes=0;
 }
 *out=hobj_wrap((void*)currentLayout);return 0;
}
static int klProperty(TISInputSourceRef src,unsigned code,g32 *out){
 if(!src||src!=currentLayout||!out)return paramErr;
 *out=0;
 if(code==7){*out=2;return 0;}
 if(code!=1)return -192;
 if(!layoutBytes){
  CFDataRef d=TISGetInputSourceProperty(src,kTISPropertyUnicodeKeyLayoutData);
  if(!d||!CFDataGetLength(d))return -192;
  layoutBytes=gmalloc((uint32_t)CFDataGetLength(d));
  memcpy(G2H(layoutBytes),CFDataGetBytePtr(d),CFDataGetLength(d));
 }
 *out=layoutBytes;return 0;
}
static void t_UCKeyTranslate(uint32_t *args, struct hres *r)
{
	UniCharCount len = 0;
	OSStatus rc = UCKeyTranslate(G2H(A(0)), (UInt16)A(1), (UInt16)A(2), A(3), A(4), A(5),
				     G2H(A(6)), A(7), &len, G2H(A(9)));
	U32(A(8)) = (uint32_t)len;
	RET(rc);
}
static uint32_t w_KBGetLayoutType(int t) { return KBGetLayoutType((SInt16)t); }
// Macdoze requests the obsolete KCHR table and passes NULL when absent.
// Use the current Unicode layout and return the two MacRoman key bytes.
static uint32_t key_translate32(void *legacy,unsigned key,UInt32 *state)
{
    if(!state)return 0;
    TISInputSourceRef src=TISCopyCurrentKeyboardLayoutInputSource();
    if(!src)return 0;
    CFDataRef layout=TISGetInputSourceProperty(src,kTISPropertyUnicodeKeyLayoutData);
    UniChar chars[4];UniCharCount n=0;
    OSStatus e=layout?UCKeyTranslate((const UCKeyboardLayout*)CFDataGetBytePtr(layout),key&127,
        (key&128)?kUCKeyActionUp:kUCKeyActionDown,(key>>8)&255,LMGetKbdType(),0,state,4,&n,chars):-50;
    CFRelease(src);
    if(e||!n)return 0;
    NSString *value=[NSString stringWithCharacters:chars length:n];
    NSData *data=[value dataUsingEncoding:NSMacOSRomanStringEncoding];
    const uint8_t *bytes=data.bytes;
    if(data.length==2)return (uint32_t)bytes[0]<<16|bytes[1];
    return data.length==1?bytes[0]:0;
}
static void uppercase32(void *ptr,int len,int script)
{
    int16_t n=(int16_t)len;
    if(!ptr||n<=0)return;
    NSString *s=[[[NSString alloc]initWithBytes:ptr length:n encoding:NSMacOSRomanStringEncoding]autorelease];
    NSData *caps=[s.uppercaseString dataUsingEncoding:NSMacOSRomanStringEncoding];
    if(caps.length==n)memcpy(ptr,caps.bytes,n);
}
static uint32_t w_LMGetKbdType(void) { return LMGetKbdType(); }

// ---- AppKit and Launch Services ---------------------------------------------------------
static void t_LSOpenCFURLRef(uint32_t *args, struct hres *r)
{
	if (A(1)) U32(A(1)) = 0;
	RET(LSOpenCFURLRef(hobj_unwrap(A(0)), NULL));
}
static void t_NSMouseInRect(uint32_t *args, struct hres *r)
{
	NSPoint p = NSMakePoint(F32(A(0)), F32(A(1)));
	NSRect rc = NSMakeRect(F32(A(2)), F32(A(3)), F32(A(4)), F32(A(5)));
	RET(NSMouseInRect(p, rc, (A(6) & 0xff) != 0));
}
static int w_CGSetLocalEventsSuppressionInterval(double s) { return CGSetLocalEventsSuppressionInterval(s); }
static int w_CGEventSourceKeyState(int st, uint32_t key) { return CGEventSourceKeyState(st, (CGKeyCode)key); }
static void t_HideMenuBar(uint32_t *args, struct hres *r) { (void)args; (void)r; [NSMenu setMenuBarVisible:NO]; }
static void t_ShowMenuBar(uint32_t *args, struct hres *r) { (void)args; (void)r; [NSMenu setMenuBarVisible:YES]; }
static void t_NSPointInRect(uint32_t *args, struct hres *r)
{
	RET(NSPointInRect(NSMakePoint(F32(A(0)), F32(A(1))), NSMakeRect(F32(A(2)), F32(A(3)), F32(A(4)), F32(A(5)))));
}
static void t_NSRectFill(uint32_t *args, struct hres *r)
{
	(void)r;
	NSRectFill(NSMakeRect(F32(A(0)), F32(A(1)), F32(A(2)), F32(A(3))));
}
static NSArray *w_NSSearchPathForDirectoriesInDomains(uint32_t d, uint32_t m, int expand)
{
	return NSSearchPathForDirectoriesInDomains(d, m, (expand & 0xff) != 0);
}

// ---- Carbon leftovers ------------------------------------------------------------------------
static void t_Microseconds(uint32_t *args, struct hres *r)
{
	(void)r;
	uint64_t us = clock_gettime_nsec_np(CLOCK_UPTIME_RAW) / 1000;
	memcpy(G2H(A(0)), &us, 8);	// UnsignedWide on Intel: lo, hi
}
static void t_one(uint32_t *args, struct hres *r) { (void)args; RET(1); }
static int w_GetTextEncodingFromScriptInfo(int s, int l, int rgn, uint32_t *enc) { return GetTextEncodingFromScriptInfo((ScriptCode)s, (LangCode)l, (RegionCode)rgn, enc); }
static int w_FSPathMakeRef(const char *p, FSRef *ref, Boolean *dir) { return FSPathMakeRef((const UInt8 *)p, ref, dir); }

// ---- CoreAudio / mach ----------------------------------------------------------------------------
static int w_AudioObjectGetPropertyDataSize(uint32_t o, const AudioObjectPropertyAddress *a, uint32_t qs, const void *q, uint32_t *out)
{
	return AudioObjectGetPropertyDataSize(o, a, qs, q, out);
}
static void t_AudioQueueNewInput(uint32_t *args, struct hres *r) { (void)args; RET(kAudioQueueErr_InvalidDevice); }	// no microphone (voice chat) yet
static uint32_t w_mach_host_self(void) { return mach_host_self(); }
static void t_host_page_size(uint32_t *args, struct hres *r) { U32(A(1)) = 4096; RET(0); }
static int w_host_statistics(uint32_t h, int flavor, void *info, uint32_t *cnt)
{
	mach_msg_type_number_t c = *cnt;
	int rc = host_statistics(h, flavor, info, &c);
	*cnt = c;
	return rc;
}

// SDL 1.2's Quartz video still asks for the 10.0-era display calls. Palettes
// only mattered for 8-bit full screen, which macOS no longer has; the display
// cannot be drawn into directly (no base address), so SDL draws to a window.
extern CFDictionaryRef CGDisplayBestModeForParameters(CGDirectDisplayID, size_t, size_t, size_t, boolean_t *);
extern CGError CGGetDisplayTransferByFormula(CGDirectDisplayID, CGGammaValue *, CGGammaValue *, CGGammaValue *,
					     CGGammaValue *, CGGammaValue *, CGGammaValue *, CGGammaValue *,
					     CGGammaValue *, CGGammaValue *);
static CFDictionaryRef w_CGDisplayBestModeForParameters(uint32_t d, uint32_t bpp, uint32_t w, uint32_t h, boolean_t *exact)
{
	return CGDisplayBestModeForParameters(d, bpp, w, h, exact);
}
// HIOParam and GetVolParmsInfoBuffer are two-byte packed for i386.
static void volparams32(uint32_t *args,struct hres *r){
 uint8_t *p=G2H(A(0));if(!p){RET(paramErr);return;}
 int16_t vol;g32 dest;int32_t n,used=0;
 memcpy(&vol,p+22,2);memcpy(&dest,p+32,4);memcpy(&n,p+36,4);
 GetVolParmsInfoBuffer v={0};int16_t err=(!dest||n<=0)?paramErr:FSGetVolumeParms(vol,&v,sizeof v);
 if(!err){
  uint8_t b[32]={0};
  memcpy(b,&v.vMVersion,2);memcpy(b+2,&v.vMAttrib,4);
  // The obsolete local memory handle has no transferable host address.
  memcpy(b+10,&v.vMServerAdr,4);memcpy(b+14,&v.vMVolumeGrade,4);
  memcpy(b+18,&v.vMForeignPrivID,2);memcpy(b+20,&v.vMExtendedAttributes,4);
  if(n>=28&&v.vMVersion>=4&&v.vMDeviceID){
   static NSMutableDictionary *ids;
   @synchronized([NSProcessInfo class]){
    if(!ids)ids=[NSMutableDictionary new];
    NSString *key=[NSString stringWithUTF8String:v.vMDeviceID];
    if(key){NSNumber *num=ids[key];if(!num)ids[key]=num=@(gstrdup(v.vMDeviceID));
     g32 addr=num.unsignedIntValue;memcpy(b+24,&addr,4);}
   }
  }
  memcpy(b+28,&v.vMMaxNameLength,4);used=MIN(32,n);memcpy(G2H(dest),b,used);
 }
 memcpy(p+16,&err,2);memcpy(p+40,&used,4);
 LOG("Volume parameters ref %d result %d bytes %d\n",vol,err,used);RET(err);
}
int test_volume(const char *path){
 FSRef root;FSCatalogInfo cat;
 if(FSPathMakeRef((const UInt8*)path,&root,NULL)||FSGetCatalogInfo(&root,kFSCatInfoVolume,&cat,NULL,NULL,NULL))return 1;
 GetVolParmsInfoBuffer v={0};
 OSStatus e=FSGetVolumeParms(cat.volume,&v,sizeof v);
 printf("Host vol %d rc %d version %d device %s\n",cat.volume,(int)e,v.vMVersion,v.vMDeviceID?(char*)v.vMDeviceID:"none");
 if(e)return 2;
 g32 ref=gcalloc(1,2),info=gcalloc(1,160),name=gcalloc(1,514),dir=gcalloc(1,80);
 int found=0;
 for(int i=1;i<512;i++){
  if((int16_t)gcall(host_lookup("_FSGetVolumeInfo"),7,0,i,ref,kFSVolInfoGettableInfo,info,name,dir))break;
  if(*(int16_t*)G2H(ref)!=cat.volume)continue;
  char buf[4096];if(FSRefMakePath(G2H(dir),(UInt8*)buf,sizeof buf)||strcmp(path,buf))return 3;
  printf("Guest enumerated %s at index %d\n",buf,i);found=1;break;
 }
 if(!found)return 4;
 g32 fn=host_lookup("_PBHGetVolParmsSync");if(!fn){puts("Guest volume parameters unavailable");return 5;}
 g32 block=gcalloc(1,52),data=gcalloc(1,36);uint8_t *p=G2H(block),*d=G2H(data);
 memcpy(p+22,&cat.volume,2);memcpy(p+32,&data,4);
 for(int n=32;n>=8;n-=24){
  memset(d,0xaa,36);memcpy(p+36,&n,4);
  if((int16_t)gcall(fn,1,block)||memcmp(p+40,&n,4)||d[n]!=0xaa||memcmp(d,&v,6))return 6;
  if(n==32){
   g32 dev;memcpy(&dev,d+24,4);
   if((!!dev!=!!v.vMDeviceID)||(dev&&strcmp(G2H(dev),v.vMDeviceID))||memcmp(d+20,&v.vMExtendedAttributes,4))return 7;
  }
 }
 puts("Guest parameters match host, full and short buffer passed");return 0;
}
static void volume32(uint32_t *args,struct hres *r){
 FSVolumeInfo v={0};OSStatus e=FSGetVolumeInfo(A(0),A(1),G2H(A(2)),A(3),&v,G2H(A(5)),G2H(A(6)));
 if(!e&&A(2))LOG("Volume lookup index %u ref %d\n",A(1),*(int16_t*)G2H(A(2)));
 if(!e&&A(4)){memcpy(G2H(A(4)),&v,offsetof(FSVolumeInfo,driverRefNum));*(int16_t*)G2H(A(4)+offsetof(FSVolumeInfo,driverRefNum))=v.driverRefNum;}
 RET(e);
}
static void hvolume32(uint32_t *args,struct hres *r){
 uint8_t *p=G2H(A(0)); g32 name;memcpy(&name,p+18,4);
 int16_t index,vol;memcpy(&index,p+28,2);memcpy(&vol,p+22,2);
 FSVolumeInfo v={0};HFSUniStr255 uni;
 OSErr e=FSGetVolumeInfo(index>0?kFSInvalidVolumeRefNum:vol,index>0?index:0,&vol,kFSVolInfoGettableInfo,&v,&uni,NULL);
 memcpy(p+16,&e,2);if(e){RET(e);return;}
 if(name){CFStringRef n=CFStringCreateWithCharacters(NULL,uni.unicode,uni.length);
 if(!CFStringGetPascalString(n,G2H(name),28,kCFStringEncodingMacRoman))*(uint8_t*)G2H(name)=0;
 CFRelease(n);}
 #define V16(i,a) do{uint16_t x=(a);memcpy(p+i,&x,2);}while(0)
 #define V32(i,a) do{uint32_t x=(a);memcpy(p+i,&x,4);}while(0)
 V16(22,vol);V32(30,v.createDate.lowSeconds);V32(34,v.modifyDate.lowSeconds);V16(38,v.flags);V16(40,v.fileCount);
 V16(44,v.nextAllocation);V16(46,MIN(65535,v.totalBlocks));V32(48,v.blockSize);V32(52,v.dataClumpSize);V32(58,v.nextCatalogID);
 V16(62,MIN(65535,v.freeBlocks));V16(64,v.signature);V16(66,v.driveNumber);V16(68,v.driverRefNum);V16(70,v.filesystemID);
 V32(72,v.backupDate.lowSeconds);V32(82,v.fileCount);V32(86,v.folderCount);memcpy(p+90,v.finderInfo,32);RET(0);
}
static void t_palette_new(uint32_t *args, struct hres *r) { (void)args; RET(hobj_wrap((void *)kCFNull)); }

#include <CommonCrypto/CommonDigest.h>
static unsigned char *digest1_32(const void *src,uint32_t n,unsigned char *dst){
 static _Thread_local g32 scratch;
 if(!dst){if(!scratch)scratch=gcalloc(1,CC_SHA1_DIGEST_LENGTH);dst=G2H(scratch);}
 return CC_SHA1(src,n,dst);
}
static struct hfn apple2_fns[] = {
 G("_SHA1",digest1_32,"p:pup"),
	G("_CFArrayExchangeValuesAtIndices", CFArrayExchangeValuesAtIndices, "v:oii"),
	R("_CFDictionaryGetValueIfPresent", t_CFDictionaryGetValueIfPresent),
	R("_CFPropertyListCreateFromXMLData", t_CFPropertyListCreateFromXMLData),
	G("_CFSetGetCount", CFSetGetCount, "i:o"), R("_CFSetGetValues", t_CFSetGetValues),
	R("_CFURLCreateDataAndPropertiesFromResource", t_CFURLCreateDataAndPropertiesFromResource),
	R("_CFRunLoopSourceCreate", t_CFRunLoopSourceCreate),
	R("_CFRunLoopAddSource", t_CFRunLoopAddSource), G("_CFRunLoopSourceSignal", CFRunLoopSourceSignal, "v:o"),
	G("_CFRunLoopStop", CFRunLoopStop, "v:o"), G("_CFRunLoopWakeUp", CFRunLoopWakeUp, "v:o"),
	D("_kCFRunLoopDefaultMode", 4, init_rlmode), D("_kCFRunLoopCommonModes", 4, init_rlcommon),
	G("_CFRunLoopRemoveSource", CFRunLoopRemoveSource, "v:ooo"),
	G("_CFBundleGetInfoDictionary", CFBundleGetInfoDictionary, "o:o"),
	// a real event tap needs the Accessibility permission, which mac32 does not
	// have: return no tap, as macOS does (SDL copes; VLC 1.1's media keys assert).
	// MAC32_FAKE_EVENT_TAP=1 hands out a port that never fires instead.
	R("_CGEventTapCreate", t_CGEventTapCreate), R("_CGEventTapEnable", t_nothing),
	G("_CFMachPortCreateRunLoopSource", w_CFMachPortCreateRunLoopSource, "o:ooi"),
	G("_CFRunLoopRun", CFRunLoopRun, "v:"),
	G("_CGSetLocalEventsSuppressionInterval", w_CGSetLocalEventsSuppressionInterval, "i:d"),
	G("_CGEventSourceKeyState", w_CGEventSourceKeyState, "i:iu"),
	R("_HideMenuBar", t_HideMenuBar), R("_ShowMenuBar", t_ShowMenuBar), R("_UpdateSystemActivity", t_zero),
	R("_NSPointInRect", t_NSPointInRect),

	// sleep/wake notices: report that registration failed (SDL 1.2 carries on)
	R("_IORegisterForSystemPower", t_zero), R("_IOAllowPowerChange", t_ok), R("_IODeregisterForSystemPower", t_ok),
	// 0 for every selector: Roman script, and no cached KCHR keyboard table, so
	// SDL 1.2 keeps its built-in key map
	R("_GetScriptManagerVariable", t_zero),
	// SDL 1.2 lists volumes to find audio CDs: report none (nsvErr)
	R("_PBHGetVolParmsSync",volparams32),R("_FSGetVolumeInfo",volume32),R("_PBHGetVInfoSync",hvolume32),
	R("_CGPaletteCreateDefaultColorPalette", t_palette_new), R("_CGPaletteCreateWithDisplay", t_palette_new),
	R("_CGPaletteRelease", t_nothing), R("_CGPaletteSetColorAtIndex", t_nothing),
	R("_CGDisplayCanSetPalette", t_zero), R("_CGDisplaySetPalette", t_ok),
	R("_CGDisplayBaseAddress", t_zero), R("_CGDisplayBytesPerRow", t_zero), R("_CGDisplayBeamPosition", t_zero),
	R("_CGDisplayWaitForBeamPositionOutsideLines", t_ok),
	G("_CGDisplayBestModeForParameters", w_CGDisplayBestModeForParameters, "o:uuuup"),
	G("_CGGetDisplayTransferByFormula", CGGetDisplayTransferByFormula, "i:uppppppppp"),
	R("_CGAcquireDisplayFadeReservation", t_fade_reserve), R("_CGDisplayFade", t_ok),
	R("_CGReleaseDisplayFadeReservation", t_ok),
	R("_CGCaptureAllDisplays", t_ok), R("_CGDisplayCapture", t_ok),
	R("_CGDisplayRelease", t_ok), R("_CGReleaseAllDisplays", t_ok),
	G("_CGDisplayIsMain", w_CGDisplayIsMain, "i:u"), G("_CGDisplayMirrorsDisplay", CGDisplayMirrorsDisplay, "u:u"),
	G("_CGDisplayModeCopyPixelEncoding", w_CGDisplayModeCopyPixelEncoding, "o:o"),
	G("_CGDisplayModeGetIOFlags", w_CGDisplayModeGetIOFlags, "u:o"),
	G("_CGDisplayModeIsUsableForDesktopGUI", w_CGDisplayModeIsUsableForDesktopGUI, "i:o"),
	R("_CGDisplayMoveCursorToPoint", t_CGDisplayMoveCursorToPoint),
	R("_CGDisplayScreenSize", t_CGDisplayScreenSize),
	G("_CGDisplaySetDisplayMode", CGDisplaySetDisplayMode, "i:uoo"),
	G("_CGGetDisplayTransferByTable", CGGetDisplayTransferByTable, "i:uupppp"),
	G("_CGGetOnlineDisplayList", CGGetOnlineDisplayList, "i:upp"),
	D("_kCGDisplayShowDuplicateLowResolutionModes", 4, init_dupmodes),
	G("_CGDisplayModeGetPixelWidth", w_CGDisplayModeGetPixelWidth, "u:o"),
	G("_CGDisplayModeGetPixelHeight", w_CGDisplayModeGetPixelHeight, "u:o"),
	R("_CGRectIntersection", t_CGRectIntersection), R("_CGRectIsNull", t_CGRectIsNull),
	G("_CGShieldingWindowLevel", w_CGShieldingWindowLevel, "i:"),
	G("_CGColorGetConstantColor", w_CGColorGetConstantColor, "o:o"), D("_kCGColorBlack", 4, init_black),
	G("__CGSDefaultConnection", w_CGSDefaultConnection, "u:"),
	G("_CGSSetGlobalHotKeyOperatingMode", w_CGSSetGlobalHotKeyOperatingMode, "i:ui"),

	R("_CVDisplayLinkCreateWithCGDisplay", t_CVDisplayLinkCreateWithCGDisplay),
	R("_CVDisplayLinkGetNominalOutputVideoRefreshPeriod", t_CVDisplayLinkGetNominalOutputVideoRefreshPeriod),
	G("_CVDisplayLinkRelease", w_CVDisplayLinkRelease, "v:o"),

	G("_IOHIDManagerCreate", w_IOHIDManagerCreate, "o:pu"),
	G("_IOHIDManagerSetDeviceMatchingMultiple", w_IOHIDManagerSetDeviceMatchingMultiple, "v:oo"),
	R("_IOHIDManagerRegisterDeviceMatchingCallback", t_nothing),
	R("_IOHIDManagerRegisterDeviceRemovalCallback", t_nothing),
	R("_IOHIDManagerScheduleWithRunLoop", t_nothing), R("_IOHIDManagerUnscheduleFromRunLoop", t_nothing),
	R("_IOHIDManagerOpen", t_zero), R("_IOHIDManagerClose", t_zero), R("_IOHIDManagerCopyDevices", t_zero),
	R("_IOServiceAddMatchingNotification", t_IOServiceAddMatchingNotification),
	// no notification ports: SDL's HID discovery then stays off (it also
	// destroys a port twice when matching fails)
	R("_IONotificationPortCreate", t_zero), R("_IONotificationPortDestroy", t_nothing),
	R("_IONotificationPortGetRunLoopSource", t_IONotificationPortGetRunLoopSource), R("_IOServiceAddInterestNotification", t_IOServiceAddInterestNotification),
	G("_IONotificationPortGetMachPort", w_IONotificationPortGetMachPort, "u:o"),
	R("_IODispatchCalloutFromMessage", t_nothing),
	G("_IOIteratorIsValid", w_IOIteratorIsValid, "i:u"), G("_IOObjectIsEqualTo", w_IOObjectIsEqualTo, "i:uu"),
	G("_IOObjectRetain", w_IOObjectRetain, "i:u"),
	G("_IODisplayCreateInfoDictionary", w_IODisplayCreateInfoDictionary, "o:uu"),
	R("_IOPSCopyPowerSourcesInfo", t_zero),		// "power state unknown"
	R("_IOPMAssertionCreateWithDescription", t_IOPMAssertionCreateWithDescription),
	G("_IOPMAssertionRelease", w_IOPMAssertionRelease, "i:u"),

	G("_TISCopyCurrentKeyboardLayoutInputSource", w_TISCopyCurrentKeyboardLayoutInputSource, "o:"),
	G("_TISGetInputSourceProperty", w_TISGetInputSourceProperty, "o:oo"),
	D("_kTISPropertyUnicodeKeyLayoutData", 4, init_uchr),
	G("_KeyTranslate",key_translate32,"u:pup"), G("_UppercaseText",uppercase32,"v:pii"), G("_KLGetCurrentKeyboardLayout",klCurrent,"i:p"),G("_KLGetKeyboardLayoutProperty",klProperty,"i:oup"),R("_UCKeyTranslate", t_UCKeyTranslate),
	G("_KBGetLayoutType", w_KBGetLayoutType, "u:i"), G("_LMGetKbdType", w_LMGetKbdType, "u:"),

	D("_kUTTypeFileURL", 4, init_utfileurl), R("_LSOpenCFURLRef", t_LSOpenCFURLRef), R("_NSMouseInRect", t_NSMouseInRect), R("_NSRectFill", t_NSRectFill),
	G("_NSSearchPathForDirectoriesInDomains", w_NSSearchPathForDirectoriesInDomains, "o:uui"),

	R("_Microseconds", t_Microseconds), R("_NSUnLinkModule", t_one), R("_WaitNextEvent", t_zero),
	G("_GetTextEncodingFromScriptInfo", w_GetTextEncodingFromScriptInfo, "i:iiip"),
	G("_FSPathMakeRef", w_FSPathMakeRef, "i:ppp"),

	G("_AudioObjectGetPropertyDataSize", w_AudioObjectGetPropertyDataSize, "i:upupp"),
	R("_AudioQueueNewInput", t_AudioQueueNewInput),
	G("_mach_host_self", w_mach_host_self, "u:"), R("_host_page_size", t_host_page_size),
	G("_host_statistics", w_host_statistics, "i:uipp"),
};

void thunks_apple2_init(void) { REGISTER(apple2_fns); }
