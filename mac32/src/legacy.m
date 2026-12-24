// Calls from programs built for Mac OS X 10.4-10.6: the old crt1 start-up
// hooks, global errno/tzname, gzip, CoreGraphics images, ColorSync and
// assorted CoreServices calls (first case: OpenTTD 1.1).
#import <AppKit/AppKit.h>
#import <Carbon/Carbon.h>
#import <QuartzCore/QuartzCore.h>
#import <objc/runtime.h>
#include <zlib.h>
#include <pthread.h>
#include <errno.h>
#include <langinfo.h>
#include <mach-o/arch.h>
#include <xlocale.h>
#include <wchar.h>
#include <wctype.h>
#include <runetype.h>
#include <libgen.h>
#include <semaphore.h>
#include <poll.h>
#include <net/if.h>
#include <arpa/inet.h>
#include <sys/uio.h>
#include <sys/time.h>
#include <sys/utsname.h>
#include <sys/resource.h>
#include <sys/mman.h>
#include <syslog.h>
#include <signal.h>
#include <dirent.h>
#include <termios.h>
#include <sys/statvfs.h>
#include <ifaddrs.h>
#include <netdb.h>
#include <sys/socket.h>
#include "thunks.h"

#define U32(a) (*(uint32_t *)G2H(a))
static float F32(uint32_t w) { float f; memcpy(&f, &w, 4); return f; }

// ---- crt1 and libgcc of the 10.4 era -----------------------------------------
// crt1 calls *mach_init_routine and *_cthread_init_routine if they are set.
static void init_zero_ptr(g32 a) { U32(a) = 0; }
// keymgr: a handful of process-wide pointers old libgcc keeps for its unwinder
static g32 keymgr[16];
static pthread_mutex_t keymgr_lk = PTHREAD_RECURSIVE_MUTEX_INITIALIZER;
static void t_keymgr_get_and_lock(uint32_t *args, struct hres *r)
{
	pthread_mutex_lock(&keymgr_lk);
	RET(A(0) < 16 ? keymgr[A(0)] : 0);
}
// Unlike the original pointer-returning entry point, Darwin crt3
// expects errno in eax and the 32-bit pointer through the second arg.
// Returning a pointer in eax strands the lock on any nonempty key.
static void t_keymgr_get_and_lock_2(uint32_t *args, struct hres *r)
{
	if (!A(1) || A(0)>=16) { RET(EINVAL); return; }
	int rc=pthread_mutex_lock(&keymgr_lk);
	if (!rc) U32(A(1)) = keymgr[A(0)];
	RET(rc);
}
static void t_keymgr_set_and_unlock(uint32_t *args, struct hres *r)
{
	if (A(0) < 16) keymgr[A(0)] = A(1);
	RET(pthread_mutex_unlock(&keymgr_lk));
}
// Offline check of Darwin crt3's key 14. The actual game helper
// returns with the lock held on success, and unlocked on failure.
static void *probe_key32(void *result){
 int rc=pthread_mutex_trylock(&keymgr_lk);
 if(!rc)pthread_mutex_unlock(&keymgr_lk);
 *(int*)result=rc;return NULL;
}
int test_key32(g32 get_globals){
 const g32 get=host_lookup("__keymgr_get_and_lock_processwide_ptr");
 const g32 set=host_lookup("__keymgr_set_and_unlock_processwide_ptr");
 if(!get||!set||!get_globals)return 1;
 const g32 data=gcalloc(1,20);
 ((unsigned char*)G2H(data))[3]=2;
 g32 previous=(g32)gcall(get,1,14);
 if((g32)gcall(set,2,14,data))return 1;
 g32 got=(g32)gcall(get_globals,0);
 if(got&&(g32)gcall(set,2,14,previous))return 1;
 int rc=-1;pthread_t worker;
 if(pthread_create(&worker,NULL,probe_key32,&rc)||pthread_join(worker,NULL))return 1;
 fprintf(stderr,"Input32 game _get_globals pointer match %d, second thread trylock %d\n",got==data,rc);
 if(rc||got!=data)return 1;
 gfree(data);return 0;
}
static void t_nothing(uint32_t *args, struct hres *r) { (void)args; (void)r; }

// global errno (pre-threads code) and tzname: snapshots, not live values
static void init_errno(g32 a) { U32(a) = 0; }
static void init_tzname(g32 a)
{
	tzset();
	U32(a) = gstrdup(tzname[0]);
	U32(a + 4) = gstrdup(tzname[1]);
}

// ---- libc odds and ends ---------------------------------------------------------
static const char *w_nl_langinfo(int item) { return nl_langinfo(item); }
static const char *w_strsignal(int s) { return strsignal(s); }
// NXGetLocalArchInfo: {name, cputype, cpusubtype, byteorder, description}
static void t_NXGetLocalArchInfo(uint32_t *args, struct hres *r)
{
	(void)args;
	static g32 info;
	if (!info) {
		info = gcalloc(1, 20);
		U32(info) = gstrdup("i386");
		U32(info + 4) = CPU_TYPE_I386;
		U32(info + 8) = CPU_SUBTYPE_I386_ALL;
		U32(info + 12) = NX_LittleEndian;
		U32(info + 16) = gstrdup("Intel 80x86");
	}
	RET(info);
}

// ---- network lists, rebuilt in 32-bit layout --------------------------------------
static g32 copy_sockaddr(const struct sockaddr *sa)
{
	if (!sa) return 0;
	uint32_t n = sa->sa_len ? sa->sa_len : sizeof(struct sockaddr);
	g32 g = gmalloc(n);
	memcpy(G2H(g), sa, n);
	return g;
}
// struct ifaddrs (i386): next, name, flags, addr, netmask, dstaddr, data
static void t_getifaddrs(uint32_t *args, struct hres *r)
{
	struct ifaddrs *h;
	if (getifaddrs(&h)) { RET(-1); return; }
	g32 head = 0, *link = &head;
	for (struct ifaddrs *i = h; i; i = i->ifa_next) {
		g32 g = gcalloc(1, 28);
		U32(g + 4) = gstrdup(i->ifa_name);
		U32(g + 8) = i->ifa_flags;
		U32(g + 12) = copy_sockaddr(i->ifa_addr);
		U32(g + 16) = copy_sockaddr(i->ifa_netmask);
		U32(g + 20) = copy_sockaddr(i->ifa_dstaddr);
		*link = g;
		link = (g32 *)G2H(g);
	}
	freeifaddrs(h);
	U32(A(0)) = head;
	RET(0);
}
static void t_freeifaddrs(uint32_t *args, struct hres *r)
{
	(void)r;
	for (g32 g = A(0), n; g; g = n) {
		n = U32(g);
		for (int k = 1; k <= 5; k++) if (k != 2) gfree(U32(g + 4 * k));
		gfree(g);
	}
}
// struct addrinfo (i386): flags, family, socktype, protocol, addrlen, canonname, addr, next
static void t_getaddrinfo(uint32_t *args, struct hres *r)
{
	struct addrinfo hints, *hp = NULL, *res;
	if (A(2)) {
		uint32_t *h = G2H(A(2));
		memset(&hints, 0, sizeof hints);
		hints.ai_flags = (int)h[0]; hints.ai_family = (int)h[1];
		hints.ai_socktype = (int)h[2]; hints.ai_protocol = (int)h[3];
		hp = &hints;
	}
	int rc = getaddrinfo(A(0) ? G2H(A(0)) : NULL, A(1) ? G2H(A(1)) : NULL, hp, &res);
	if (rc) { RET(rc); return; }
	g32 head = 0, *link = &head;
	for (struct addrinfo *i = res; i; i = i->ai_next) {
		g32 g = gcalloc(1, 32);
		U32(g) = (uint32_t)i->ai_flags; U32(g + 4) = (uint32_t)i->ai_family;
		U32(g + 8) = (uint32_t)i->ai_socktype; U32(g + 12) = (uint32_t)i->ai_protocol;
		U32(g + 16) = i->ai_addrlen;
		U32(g + 20) = i->ai_canonname ? gstrdup(i->ai_canonname) : 0;
		U32(g + 24) = copy_sockaddr(i->ai_addr);
		*link = g;
		link = (g32 *)G2H(g + 28);
	}
	freeaddrinfo(res);
	U32(A(3)) = head;
	RET(0);
}
static void t_freeaddrinfo(uint32_t *args, struct hres *r)
{
	(void)r;
	for (g32 g = A(0), n; g; g = n) {
		n = U32(g + 28);
		gfree(U32(g + 20));
		gfree(U32(g + 24));
		gfree(g);
	}
}
static int w_getnameinfo(const struct sockaddr *sa, uint32_t salen, char *host, uint32_t hl, char *serv, uint32_t sl, int fl)
{
	return getnameinfo(sa, salen, host, hl, serv, sl, fl);
}
static const char *w_gai_strerror(int e) { return gai_strerror(e); }

// ---- zlib's gz* API on a host gzFile ------------------------------------------------
static gzFile w_gzdopen(int fd, const char *mode) { return gzdopen(fd, mode); }
static gzFile w_gzopen(const char *path, const char *mode) { return gzopen(path, mode); }
static int w_gzread(gzFile f, void *b, uint32_t n) { return gzread(f, b, n); }
static int w_gzwrite(gzFile f, const void *b, uint32_t n) { return gzwrite(f, b, n); }
static int w_gzclose(gzFile f) { return gzclose(f); }
static const char *w_gzerror(gzFile f, int *e) { return gzerror(f, e); }
static const char *w_zlibVersion(void) { return zlibVersion(); }

// ---- CoreFoundation / File Manager ---------------------------------------------------
static CFURLRef w_CFURLCreateFromFileSystemRepresentation(void *a, const uint8_t *p, int n, int dir)
{
	(void)a;
	return CFURLCreateFromFileSystemRepresentation(NULL, p, n, (dir & 0xff) != 0);
}
static int w_CFURLGetFSRef(CFURLRef u, FSRef *ref) { return CFURLGetFSRef(u, ref); }
static int w_FSRefMakePath(const FSRef *ref, uint8_t *p, uint32_t max) { return FSRefMakePath(ref, p, max); }
static int w_FSCompareFSRefs(const FSRef *a, const FSRef *b) { return FSCompareFSRefs(a, b); }

// ---- CoreGraphics images ----------------------------------------------------------------
static CGImageRef w_CGBitmapContextCreateImage(CGContextRef c) { return CGBitmapContextCreateImage(c); }
static void w_CGImageRelease(CGImageRef i) { CGImageRelease(i); }
static void w_CGContextSetInterpolationQuality(CGContextRef c, int q) { CGContextSetInterpolationQuality(c, q); }
// CGDataProviderCreateWithData(info, data, size, release): the data is the
// program's own memory; its release callback runs when the provider goes
struct gprov { g32 info, data, release; };
static void prov_release(void *ud, const void *data, size_t size)
{
	(void)data;
	struct gprov *p = ud;
	if (p->release) gcall(p->release, 3, p->info, p->data, (uint32_t)size);
	free(p);
}
static void t_CGDataProviderCreateWithData(uint32_t *args, struct hres *r)
{
	struct gprov *p = malloc(sizeof *p);
	*p = (struct gprov){ A(0), A(1), A(3) };
	RET(hobj_wrap(CGDataProviderCreateWithData(p, G2H(A(1)), A(2), prov_release)));
}

// (provider, const CGFloat decode[], interpolate, intent): the decode array
// holds i386 floats, two per colour component (at most four components)
typedef CGImageRef (*image_from_provider)(CGDataProviderRef, const CGFloat *, bool, CGColorRenderingIntent);
static void image_from(image_from_provider f, uint32_t *args, struct hres *r)
{
	CGFloat dec[8];
	if (A(1)) for (int i = 0; i < 8; i++) dec[i] = ((const float *)G2H(A(1)))[i];
	RET(hobj_wrap(f(hobj_unwrap(A(0)), A(1) ? dec : NULL, (A(2) & 0xff) != 0, (CGColorRenderingIntent)A(3))));
}
static void t_CGImageCreateWithJPEGDataProvider(uint32_t *args, struct hres *r) { image_from(CGImageCreateWithJPEGDataProvider, args, r); }
static void t_CGImageCreateWithPNGDataProvider(uint32_t *args, struct hres *r) { image_from(CGImageCreateWithPNGDataProvider, args, r); }

// Window contexts. Old programs (SDL 1.2) paint a frame by drawing an image
// into [NSGraphicsContext graphicsContextWithWindow:] outside drawRect:.
// Layer-backed windows never show that, so such a draw goes to a layer laid
// over the window's content view instead. The bridge notes each window
// context it hands out (objc.m); the program's CGContextFlush/Release of it
// are dropped, since AppKit owns that context.
enum { NWCTX = 16 };
static struct { CGContextRef c; NSWindow *w; } wctx[NWCTX];
static unsigned wctx_next;
static pthread_mutex_t wctx_lk = PTHREAD_MUTEX_INITIALIZER;
static char frame_layer_key;

void window_context_note(CGContextRef c, NSWindow *w)
{
	pthread_mutex_lock(&wctx_lk);
	int i = 0;
	while (i < NWCTX && wctx[i].c != c) i++;
	if (i == NWCTX) i = wctx_next++ % NWCTX;
	wctx[i].c = c;
	wctx[i].w = w;
	pthread_mutex_unlock(&wctx_lk);
}

NSWindow *window_of_context(CGContextRef c)
{
	NSWindow *w = nil;
	pthread_mutex_lock(&wctx_lk);
	for (int i = 0; i < NWCTX && !w; i++) if (c && wctx[i].c == c) w = wctx[i].w;
	pthread_mutex_unlock(&wctx_lk);
	return w;
}

static void show_frame(NSWindow *w, CGImageRef img)
{
	NSView *v = w.contentView;
	if (!v) return;
	CALayer *l = objc_getAssociatedObject(v, &frame_layer_key);
	if (!l) {
		v.wantsLayer = YES;
		l = [CALayer layer];
		l.frame = v.layer.bounds;
		l.autoresizingMask = kCALayerWidthSizable | kCALayerHeightSizable;
		l.contentsGravity = kCAGravityResize;
		l.magnificationFilter = kCAFilterNearest;
		l.zPosition = 1;
		[v.layer addSublayer:l];
		objc_setAssociatedObject(v, &frame_layer_key, l, OBJC_ASSOCIATION_RETAIN);
	}
	[CATransaction begin];
	[CATransaction setDisableActions:YES];
	l.contents = (__bridge id)img;
	[CATransaction commit];
}

static void t_CGContextDrawImage(uint32_t *args, struct hres *r)
{
	(void)r;
	CGContextRef c = hobj_unwrap(A(0));
	CGImageRef img = hobj_unwrap(A(5));
	NSWindow *w = window_of_context(c);
	if (!w) {
		CGContextDrawImage(c, CGRectMake(F32(A(1)), F32(A(2)), F32(A(3)), F32(A(4))), img);
		return;
	}
	if ([NSThread isMainThread]) { show_frame(w, img); return; }
	CGImageRetain(img);
	dispatch_async(dispatch_get_main_queue(), ^{ show_frame(w, img); CGImageRelease(img); });
}
static void t_CGImageCreateWithImageInRect(uint32_t *args, struct hres *r)
{
	RET(hobj_wrap(CGImageCreateWithImageInRect(hobj_unwrap(A(0)), CGRectMake(F32(A(1)), F32(A(2)), F32(A(3)), F32(A(4))))));
}
// ColorSync profiles are gone; the device RGB space stands in for "the system profile"
static void t_CMGetSystemProfile(uint32_t *args, struct hres *r) { if (A(0)) U32(A(0)) = 0; RET(0); }
static void t_zero(uint32_t *args, struct hres *r) { (void)args; RET(0); }
static CGColorSpaceRef w_CGColorSpaceCreateWithPlatformColorSpace(void *p) { (void)p; return CGColorSpaceCreateDeviceRGB(); }

// ---- more libc for VLC 1.1 ---------------------------------------------------------
static uint32_t w_geteuid(void) { return geteuid(); }
static uint32_t w_getgid(void) { return getgid(); }
static uint32_t w_getegid(void) { return getegid(); }
static int w_setuid(uint32_t u) { return setuid(u); }
static g32 w_stpcpy(g32 d, const char *s) { size_t n = strlen(s); memcpy(G2H(d), s, n + 1); return d + (g32)n; }
// strsep(char **sp, delim): the string and the pointer both live in guest memory
static void t_strsep(uint32_t *args, struct hres *r)
{
	g32 *sp = G2H(A(0));
	if (!*sp) { RET(0); return; }
	char *str = G2H(*sp), *tok = str;
	char *e = strpbrk(str, G2H(A(1)));
	if (e) { *e = 0; *sp = H2G(e + 1); } else *sp = 0;
	RET(H2G(tok));
}
// locale_t: host handles; LC_GLOBAL_LOCALE is (locale_t)-1 on both sides
static locale_t loc_in(g32 g) { return g == 0xffffffffu ? LC_GLOBAL_LOCALE : g ? hobj_unwrap(g) : NULL; }
static g32 loc_out(locale_t l) { return l == LC_GLOBAL_LOCALE ? 0xffffffffu : l ? hobj_wrap(l) : 0; }
static void t_newlocale(uint32_t *args, struct hres *r) { RET(loc_out(newlocale((int)A(0), A(1) ? G2H(A(1)) : NULL, loc_in(A(2))))); }
static void t_uselocale(uint32_t *args, struct hres *r) { RET(loc_out(uselocale(loc_in(A(0))))); }
static void t_freelocale(uint32_t *args, struct hres *r) { (void)r; if (A(0) && A(0) != 0xffffffffu) freelocale(loc_in(A(0))); }
// ---- the per-locale C functions libc++ uses (locale_t through loc_in) -------------
// end pointers point into the caller's string: hand back the same offset
static g32 end_at(g32 start, const void *host_start, const void *host_end)
{
	return start + (g32)((const char *)host_end - (const char *)host_start);
}
static void t_strtod_l(uint32_t *args, struct hres *r)
{
	char *e;
	const char *s = G2H(A(0));
	double v = strtod_l(s, &e, loc_in(A(2)));
	if (A(1)) U32(A(1)) = end_at(A(0), s, e);
	r->st0 = v;
	r->flags |= F_ST0;
}
static void t_strtof_l(uint32_t *args, struct hres *r)
{
	char *e;
	const char *s = G2H(A(0));
	float v = strtof_l(s, &e, loc_in(A(2)));
	if (A(1)) U32(A(1)) = end_at(A(0), s, e);
	r->st0 = v;
	r->flags |= F_ST0;
}
static void t_strtold_l(uint32_t *args, struct hres *r)
{
	char *e;
	const char *s = G2H(A(0));
	long double v = strtold_l(s, &e, loc_in(A(2)));
	if (A(1)) U32(A(1)) = end_at(A(0), s, e);
	r->st0 = (double)v;
	r->flags |= F_ST0;
}
static void t_strtold(uint32_t *args, struct hres *r)
{
	uint32_t a[3] = { A(0), A(1), 0 };
	t_strtold_l(a, r);
}
static void t_strtoll_l(uint32_t *args, struct hres *r)
{
	char *e;
	const char *s = G2H(A(0));
	long long v = strtoll_l(s, &e, (int)A(2), loc_in(A(3)));
	if (A(1)) U32(A(1)) = end_at(A(0), s, e);
	RET64((uint64_t)v);
}
static void t_strtoull_l(uint32_t *args, struct hres *r)
{
	char *e;
	const char *s = G2H(A(0));
	unsigned long long v = strtoull_l(s, &e, (int)A(2), loc_in(A(3)));
	if (A(1)) U32(A(1)) = end_at(A(0), s, e);
	RET64(v);
}
static void t_mb_cur_max_l(uint32_t *args, struct hres *r) { RET(MB_CUR_MAX_L(loc_in(A(0)))); }
static void t_tolower_l(uint32_t *args, struct hres *r) { RET(tolower_l((int)A(0), loc_in(A(1)))); }
static void t_toupper_l(uint32_t *args, struct hres *r) { RET(toupper_l((int)A(0), loc_in(A(1)))); }
static void t_maskrune_l(uint32_t *args, struct hres *r) { RET(__maskrune_l((int)A(0), A(1), loc_in(A(2)))); }
static void t_btowc_l(uint32_t *args, struct hres *r) { RET(btowc_l((int)A(0), loc_in(A(1)))); }
static void t_wctob_l(uint32_t *args, struct hres *r) { RET(wctob_l((wint_t)A(0), loc_in(A(1)))); }
static void t_mbrlen_l(uint32_t *args, struct hres *r)
{
	RET(mbrlen_l(G2H(A(0)), A(1), A(2) ? G2H(A(2)) : NULL, loc_in(A(3))));
}
static void t_mbrtowc_l(uint32_t *args, struct hres *r)
{
	RET(mbrtowc_l(A(0) ? G2H(A(0)) : NULL, A(1) ? G2H(A(1)) : NULL, A(2), A(3) ? G2H(A(3)) : NULL, loc_in(A(4))));
}
static void t_mbtowc_l(uint32_t *args, struct hres *r)
{
	RET(mbtowc_l(A(0) ? G2H(A(0)) : NULL, A(1) ? G2H(A(1)) : NULL, A(2), loc_in(A(3))));
}
static void t_wcrtomb_l(uint32_t *args, struct hres *r)
{
	RET(wcrtomb_l(A(0) ? G2H(A(0)) : NULL, (wchar_t)A(1), A(2) ? G2H(A(2)) : NULL, loc_in(A(3))));
}
// (dst, const char **src, [nms,] len, mbstate *, locale): *src moves along the guest string
static void t_mbsnrtowcs_l(uint32_t *args, struct hres *r)
{
	g32 g = U32(A(1));
	const char *s = g ? G2H(g) : NULL, *h = s;
	size_t n = mbsnrtowcs_l(A(0) ? G2H(A(0)) : NULL, &h, A(2), A(3), A(4) ? G2H(A(4)) : NULL, loc_in(A(5)));
	U32(A(1)) = h ? end_at(g, s, h) : 0;
	RET(n);
}
static void t_mbsrtowcs_l(uint32_t *args, struct hres *r)
{
	g32 g = U32(A(1));
	const char *s = g ? G2H(g) : NULL, *h = s;
	size_t n = mbsrtowcs_l(A(0) ? G2H(A(0)) : NULL, &h, A(2), A(3) ? G2H(A(3)) : NULL, loc_in(A(4)));
	U32(A(1)) = h ? end_at(g, s, h) : 0;
	RET(n);
}
static void t_wcsnrtombs_l(uint32_t *args, struct hres *r)
{
	g32 g = U32(A(1));
	const wchar_t *s = g ? G2H(g) : NULL, *h = s;
	size_t n = wcsnrtombs_l(A(0) ? G2H(A(0)) : NULL, &h, A(2), A(3), A(4) ? G2H(A(4)) : NULL, loc_in(A(5)));
	U32(A(1)) = h ? end_at(g, s, h) : 0;
	RET(n);
}
static void t_strcoll_l(uint32_t *args, struct hres *r) { RET(strcoll_l(G2H(A(0)), G2H(A(1)), loc_in(A(2)))); }
static void t_strxfrm_l(uint32_t *args, struct hres *r) { RET(strxfrm_l(A(0) ? G2H(A(0)) : NULL, G2H(A(1)), A(2), loc_in(A(3)))); }
static void t_wcscoll_l(uint32_t *args, struct hres *r) { RET(wcscoll_l(G2H(A(0)), G2H(A(1)), loc_in(A(2)))); }
static void t_wcsxfrm_l(uint32_t *args, struct hres *r) { RET(wcsxfrm_l(A(0) ? G2H(A(0)) : NULL, G2H(A(1)), A(2), loc_in(A(3)))); }
// snprintf_l(buf, size, locale, fmt, ...): mac32's printf only knows the C locale
static void t_snprintf_l(uint32_t *args, struct hres *r)
{
	int n;
	char *s = gvformat(G2H(A(3)), &args[4], &n);
	if (A(1)) {
		uint32_t c = (uint32_t)n < A(1) - 1 ? (uint32_t)n : A(1) - 1;
		memcpy(G2H(A(0)), s, c);
		((char *)G2H(A(0)))[c] = 0;
	}
	free(s);
	RET(n);
}
static void t_asprintf_l(uint32_t *args, struct hres *r)
{
	int n;
	char *s = gvformat(G2H(A(2)), &args[3], &n);
	g32 g = gmalloc((uint32_t)n + 1);
	memcpy(G2H(g), s, (size_t)n + 1);
	free(s);
	U32(A(0)) = g;
	RET(n);
}
// struct timespec is {long, long}: 8 bytes on i386
static void t_clock_gettime(uint32_t *args, struct hres *r)
{
	struct timespec t;
	int rc = clock_gettime((clockid_t)A(0), &t);
	if (!rc && A(1)) { U32(A(1)) = (uint32_t)t.tv_sec; U32(A(1) + 4) = (uint32_t)t.tv_nsec; }
	RET(rc);
}
static void t_clock_getres(uint32_t *args, struct hres *r)
{
	struct timespec t;
	int rc = clock_getres((clockid_t)A(0), &t);
	if (!rc && A(1)) { U32(A(1)) = (uint32_t)t.tv_sec; U32(A(1) + 4) = (uint32_t)t.tv_nsec; }
	RET(rc);
}
static uint64_t w_clock_gettime_nsec_np(uint32_t c) { return clock_gettime_nsec_np((clockid_t)c); }
// message catalogs (std::messages): none
static void t_catopen(uint32_t *args, struct hres *r) { (void)args; RET(0xffffffffu); }
static void t_catgets(uint32_t *args, struct hres *r) { RET(A(3)); }	// the default string
static void t_catclose(uint32_t *args, struct hres *r) { (void)args; RET(0); }

static void init_cfprefs_app(g32 a) { U32(a) = hobj_wrap((void *)kCFPreferencesCurrentApplication); }
static void init_in6addr_any(g32 a) { memset(G2H(a), 0, 16); }
static int w_inet_pton(int af, const char *s, void *d) { return inet_pton(af, s, d); }
static void t_inet_ntop(uint32_t *args, struct hres *r) { RET(inet_ntop((int)A(0), G2H(A(1)), G2H(A(2)), A(3)) ? A(2) : 0); }
static uint32_t w_if_nametoindex(const char *n) { return if_nametoindex(n); }
static int w_socketpair(int d, int t, int p, int *sv) { return socketpair(d, t, p, sv); }
static int w_sem_init(sem_t *s, int ps, uint32_t v) { return sem_init(s, ps, v); }
static int w_sem_wait(sem_t *s) { return sem_wait(s); }
static int w_sem_post(sem_t *s) { return sem_post(s); }
static int w_sem_destroy(sem_t *s) { return sem_destroy(s); }
static int w_poll(struct pollfd *f, uint32_t n, int t) { return poll(f, n, t); }
static void t_setcancelstate(uint32_t *args, struct hres *r)
{
	int old = 0;
	int rc = pthread_setcancelstate((int)A(0), &old);
	if (A(1)) U32(A(1)) = (uint32_t)old;
	RET(rc);
}
static void t_testcancel(uint32_t *args, struct hres *r) { (void)args; (void)r; pthread_testcancel(); }
static int32_t w_nrand48(unsigned short *x) { return (int32_t)nrand48(x); }
static int32_t w_jrand48(unsigned short *x) { return (int32_t)jrand48(x); }
static double w_erand48(unsigned short *x) { return erand48(x); }
static void t_div(uint32_t *args, struct hres *r) { div_t d = div((int)A(0), (int)A(1)); r->rax = (uint32_t)d.quot | (uint64_t)(uint32_t)d.rem << 32; }
static void t_lldiv(uint32_t *args, struct hres *r)	// 16-byte struct: through a hidden pointer
{
	long long n, dv;
	memcpy(&n, &args[1], 8);
	memcpy(&dv, &args[3], 8);
	lldiv_t q = lldiv(n, dv);
	memcpy(G2H(A(0)), &q.quot, 8);
	memcpy(G2H(A(0) + 8), &q.rem, 8);
	r->rax = A(0);
	r->flags |= F_POP4;
}
static const char *w_dirname(char *p) { return dirname(p); }
static const char *w_basename(char *p) { return basename(p); }
static int w_daemon(int a, int b) { return daemon(a, b); }
static void t_backtrace(uint32_t *args, struct hres *r) { (void)args; RET(0); }	// no guest unwinder here
static void t_vsprintf_chk(uint32_t *args, struct hres *r)	// (buf, flag, size, fmt, va)
{
	int n;
	char *c = gvformat(G2H(A(3)), G2H(A(4)), &n);
	uint32_t lim = A(2) ? A(2) : 0x7fffffff;
	uint32_t k = (uint32_t)n < lim - 1 ? (uint32_t)n : lim - 1;
	memcpy(G2H(A(0)), c, k);
	((char *)G2H(A(0)))[k] = 0;
	free(c);
	RET(n);
}
static void t_syslog(uint32_t *args, struct hres *r)
{
	(void)r;
	int n;
	char *c = gvformat(G2H(A(1)), &args[2], &n);
	fprintf(stderr, "[guest syslog %u] %s\n", A(0), c);
	free(c);
}
static double w_rint(double x) { return rint(x); }
static int32_t w_lrint(double x) { return (int32_t)lrint(x); }
static int32_t w_lrintf(float x) { return (int32_t)lrintf(x); }
static int w_fpclassifyd(double x) { return fpclassify(x); }
static int w_mlock(void *p, uint32_t n) { return mlock(p, n); }
static int w_munlock(void *p, uint32_t n) { return munlock(p, n); }
static int w_mkstemp(char *t) { return mkstemp(t); }
static void w_swab(const void *a, void *b, int n) { swab(a, b, n); }
static int w_fchdir(int fd) { return fchdir(fd); }
static int w_setpriority(int w, uint32_t who, int p) { return setpriority(w, who, p); }
static int w_putenv(char *s) { return putenv(s); }
static int w_link(const char *a, const char *b) { return link(a, b); }
static int w_popcount(uint32_t x) { return __builtin_popcount(x); }
static int w_uname(struct utsname *u) { return uname(u); }
static void w_srandomdev(void) { srandomdev(); }
static void t_atfork(uint32_t *args, struct hres *r) { (void)args; RET(0); }	// no fork in guests yet
// struct iovec (i386): {base, len} 8 bytes
static struct iovec *iov_in(g32 g, int n)
{
	struct iovec *v = calloc((size_t)(n > 0 ? n : 1), sizeof *v);
	for (int i = 0; i < n; i++) { v[i].iov_base = G2H(U32(g + 8 * (g32)i)); v[i].iov_len = U32(g + 8 * (g32)i + 4); }
	return v;
}
static void t_writev(uint32_t *args, struct hres *r) { struct iovec *v = iov_in(A(1), (int)A(2)); RET((uint32_t)writev((int)A(0), v, (int)A(2))); free(v); }
static void t_readv(uint32_t *args, struct hres *r) { struct iovec *v = iov_in(A(1), (int)A(2)); RET((uint32_t)readv((int)A(0), v, (int)A(2))); free(v); }
// struct msghdr (i386): name, namelen, iov, iovlen, control, controllen, flags
static void msg_in(g32 g, struct msghdr *m)
{
	memset(m, 0, sizeof *m);
	m->msg_name = U32(g) ? G2H(U32(g)) : NULL;
	m->msg_namelen = U32(g + 4);
	m->msg_iovlen = (int)U32(g + 12);
	m->msg_iov = iov_in(U32(g + 8), m->msg_iovlen);
	m->msg_control = U32(g + 16) ? G2H(U32(g + 16)) : NULL;
	m->msg_controllen = U32(g + 20);
	m->msg_flags = (int)U32(g + 24);
}
static void t_sendmsg(uint32_t *args, struct hres *r)
{
	struct msghdr m;
	msg_in(A(1), &m);
	RET((uint32_t)sendmsg((int)A(0), &m, (int)A(2)));
	free(m.msg_iov);
}
static void t_recvmsg(uint32_t *args, struct hres *r)
{
	struct msghdr m;
	msg_in(A(1), &m);
	ssize_t n = recvmsg((int)A(0), &m, (int)A(2));
	U32(A(1) + 4) = m.msg_namelen;
	U32(A(1) + 20) = m.msg_controllen;
	U32(A(1) + 24) = (uint32_t)m.msg_flags;
	free(m.msg_iov);
	RET((uint32_t)n);
}
// struct timeval (i386): {long, int} 8 bytes
static void t_utimes(uint32_t *args, struct hres *r)
{
	struct timeval tv[2], *p = NULL;
	if (A(1)) {
		int32_t *g = G2H(A(1));
		tv[0] = (struct timeval){ g[0], g[1] };
		tv[1] = (struct timeval){ g[2], g[3] };
		p = tv;
	}
	RET(utimes(G2H(A(0)), p));
}
static void t_setitimer(uint32_t *args, struct hres *r)
{
	int32_t *g = G2H(A(1));
	struct itimerval v = { { g[0], g[1] }, { g[2], g[3] } }, o;
	int rc = setitimer((int)A(0), &v, &o);
	if (A(2)) { int32_t *q = G2H(A(2)); q[0] = (int32_t)o.it_interval.tv_sec; q[1] = o.it_interval.tv_usec; q[2] = (int32_t)o.it_value.tv_sec; q[3] = o.it_value.tv_usec; }
	RET(rc);
}
// dyld's image list
static uint32_t w_dyld_image_count(void) { return macho_image_count(); }
static void t_dyld_get_image_name(uint32_t *args, struct hres *r)
{
	const char *n = macho_image_name(A(0));
	static g32 names[512];
	if (!n || A(0) >= 512) { RET(0); return; }
	if (!names[A(0)]) names[A(0)] = gstrdup(n);	// stays valid, like dyld's
	RET(names[A(0)]);
}
static uint32_t w_dyld_get_image_header(uint32_t i) { return macho_image_header(i); }
static int32_t w_dyld_get_image_vmaddr_slide(uint32_t i) { return macho_image_slide(i); }
static int w_shm_open(const char *n, int fl, int mode) { return shm_open(n, fl, mode); }
static int w_shm_unlink(const char *n) { return shm_unlink(n); }
static int w_sigwait(const sigset_t *set, int *sig) { return sigwait(set, sig); }
static void t_libiconv_set_relocation_prefix(uint32_t *args, struct hres *r) { (void)args; (void)r; }
static CFArrayRef w_CFLocaleCopyAvailableLocaleIdentifiers(void) { return CFLocaleCopyAvailableLocaleIdentifiers(); }
static CFArrayRef w_CFBundleCopyLocalizationsForPreferences(CFArrayRef a, CFArrayRef b) { return CFBundleCopyLocalizationsForPreferences(a, b); }

// struct statvfs (i386): bsize, frsize, blocks, bfree, bavail, files, ffree,
// favail, fsid, flag, namemax: eleven 32-bit words
static void statvfs_out(const struct statvfs *v, g32 g)
{
	uint32_t w[11] = { (uint32_t)v->f_bsize, (uint32_t)v->f_frsize, v->f_blocks, v->f_bfree, v->f_bavail,
			   v->f_files, v->f_ffree, v->f_favail, (uint32_t)v->f_fsid, (uint32_t)v->f_flag, (uint32_t)v->f_namemax };
	memcpy(G2H(g), w, sizeof w);
}
static void t_fstatvfs(uint32_t *args, struct hres *r) { struct statvfs v; int rc = fstatvfs((int)A(0), &v); if (!rc) statvfs_out(&v, A(1)); RET(rc); }
static void t_statvfs(uint32_t *args, struct hres *r) { struct statvfs v; int rc = statvfs(G2H(A(0)), &v); if (!rc) statvfs_out(&v, A(1)); RET(rc); }

// struct termios (i386): iflag oflag cflag lflag (4 bytes each), cc[20], ispeed, ospeed: 44 bytes
static void t_tcgetattr(uint32_t *args, struct hres *r)
{
	struct termios t;
	int rc = tcgetattr((int)A(0), &t);
	if (!rc) {
		uint8_t *g = G2H(A(1));
		uint32_t f[4] = { (uint32_t)t.c_iflag, (uint32_t)t.c_oflag, (uint32_t)t.c_cflag, (uint32_t)t.c_lflag };
		memcpy(g, f, 16);
		memcpy(g + 16, t.c_cc, 20);
		uint32_t sp[2] = { (uint32_t)t.c_ispeed, (uint32_t)t.c_ospeed };
		memcpy(g + 36, sp, 8);
	}
	RET(rc);
}
static void t_tcsetattr(uint32_t *args, struct hres *r)
{
	struct termios t;
	const uint8_t *g = G2H(A(2));
	uint32_t f[4], sp[2];
	memcpy(f, g, 16);
	memcpy(sp, g + 36, 8);
	memset(&t, 0, sizeof t);
	t.c_iflag = f[0]; t.c_oflag = f[1]; t.c_cflag = f[2]; t.c_lflag = f[3];
	memcpy(t.c_cc, g + 16, 20);
	t.c_ispeed = sp[0]; t.c_ospeed = sp[1];
	RET(tcsetattr((int)A(0), (int)A(1), &t));
}

// ---- Carbon Event Manager with guest handlers ---------------------------------------
// UPPs are plain function pointers on Mach-O. A guest handler gets a host
// handler that calls it with (EventHandlerCallRef, EventRef, userData).
struct ghandler { g32 fn, ud; };
static OSStatus call_guest_handler(EventHandlerCallRef call, EventRef ev, void *p)
{
	struct ghandler *h = p;
	return (OSStatus)gcall(h->fn, 3, hobj_wrap(call), hobj_wrap(ev), h->ud);
}
static void t_upp_identity(uint32_t *args, struct hres *r) { RET(A(0)); }
static void t_InstallEventHandler(uint32_t *args, struct hres *r)
{
	struct ghandler *h = malloc(sizeof *h);	// lives as long as the handler
	h->fn = A(1);
	h->ud = A(4);
	EventHandlerRef ref = NULL;
	OSStatus rc = InstallEventHandler(hobj_unwrap(A(0)), call_guest_handler, A(2), G2H(A(3)), h, A(5) ? &ref : NULL);
	if (A(5)) U32(A(5)) = hobj_wrap(ref);
	RET(rc);
}
static EventTargetRef w_GetApplicationEventTarget(void) { return GetApplicationEventTarget(); }
static EventQueueRef w_GetMainEventQueue(void) { return GetMainEventQueue(); }
static uint32_t w_GetEventClass(EventRef e) { return GetEventClass(e); }
static uint32_t w_GetEventKind(EventRef e) { return GetEventKind(e); }
static int w_RemoveEventHandler(EventHandlerRef h) { return RemoveEventHandler(h); }
static int w_CallNextEventHandler(EventHandlerCallRef c, EventRef e) { return CallNextEventHandler(c, e); }
// (event, name, desiredType, *actualType, bufferSize, *actualSize (ByteCount), data)
static void t_GetEventParameter(uint32_t *args, struct hres *r)
{
	ByteCount n = 0;
	EventParamType t = 0;
	if(A(2)==typeHIPoint&&A(4)==8&&A(6)){
        HIPoint point={0,0};
        OSStatus err=GetEventParameter(hobj_unwrap(A(0)),A(1),typeHIPoint,&t,sizeof point,&n,&point);
        if(!err){
            extern CGPoint guest_mouse32(CGPoint);
            if(A(1)==kEventParamMouseLocation)point=guest_mouse32(point);
            float *xy=G2H(A(6));xy[0]=point.x;xy[1]=point.y;
            if(A(3))U32(A(3))=t;
            if(A(5))U32(A(5))=8;
        }
        RET(err);return;
    }
    OSStatus rc = GetEventParameter(hobj_unwrap(A(0)), A(1), A(2), A(3) ? &t : NULL, A(4), A(5) ? &n : NULL,
					A(6) ? G2H(A(6)) : NULL);
	if (A(3)) U32(A(3)) = t;
	if (A(5)) U32(A(5)) = (uint32_t)n;
	RET(rc);
}
static int w_GetFrontProcess(ProcessSerialNumber *p) { return GetFrontProcess(p); }
static int w_SameProcess(const ProcessSerialNumber *a, const ProcessSerialNumber *b, Boolean *res) { return SameProcess(a, b, res); }

static void t_process32(uint32_t *args, struct hres *r) {
 uint32_t *p=G2H(A(1)); ProcessInfoRec info={0}; info.processInfoLength=sizeof info;
 if (!p || p[0]<60) {RET(-50);return;}
 OSStatus e=GetProcessInformation(G2H(A(0)),&info);
 if(e){RET(e);return;}
 const char *path=G2H(*(g32*)G2H(g_argv));
 NSString *bundle=[[[NSString stringWithUTF8String:path] stringByDeletingLastPathComponent] stringByDeletingLastPathComponent];
 if([bundle.lastPathComponent isEqualToString:@"Contents"]) bundle=bundle.stringByDeletingLastPathComponent;
 const char *nm=bundle.lastPathComponent.UTF8String;
 p[2]=info.processNumber.highLongOfPSN;p[3]=info.processNumber.lowLongOfPSN;
 p[4]=info.processType;p[5]=info.processSignature;p[6]=info.processMode;p[7]=0;p[8]=info.processSize;p[9]=info.processFreeMem;
 p[10]=info.processLauncher.highLongOfPSN;p[11]=info.processLauncher.lowLongOfPSN;p[12]=info.processLaunchDate;p[13]=info.processActiveTime;
 if(p[1]){uint8_t *d=G2H(p[1]);d[0]=MIN(31,strlen(nm));memcpy(d+1,nm,d[0]);}
 if(p[14]){
  FSRef ref; FSCatalogInfo ci;
  e=FSPathMakeRef((const UInt8*)bundle.fileSystemRepresentation,&ref,NULL);
  if(!e)e=FSGetCatalogInfo(&ref,kFSCatInfoVolume|kFSCatInfoParentDirID,&ci,NULL,NULL,NULL);
  if(!e){uint8_t *d=G2H(p[14]);memcpy(d,&ci.volume,2);memcpy(d+2,&ci.parentDirID,4);d[6]=MIN(63,strlen(nm));memcpy(d+7,nm,d[6]);}
 }
 RET(e);
}

static OSStatus childRef32(int16_t vol,uint32_t parent,NSString *leaf,FSRef *out){
 if(!leaf||leaf.length>255||[leaf containsString:@"/"])return paramErr;
 FSRef dir;OSStatus e=FSResolveNodeID(vol,parent,&dir);if(e)return e;
 UniChar name[256];[leaf getCharacters:name range:NSMakeRange(0,leaf.length)];
 return FSMakeFSRefUnicode(&dir,(UniCharCount)leaf.length,name,kTextEncodingUnknown,out);
}
// The game requests kLSRequestBasicFlagsOnly and checks kLSItemInfoIsInvisible.
static int basicItemInfo32(FSRef *ref,unsigned request,uint32_t *out){
 if(!ref||!out||request!=4)return paramErr;
 *out=0;NSURL *u=[(NSURL*)CFURLCreateFromFSRef(NULL,ref) autorelease];if(!u)return fnfErr;
 NSDictionary *v=[u resourceValuesForKeys:@[NSURLIsDirectoryKey,NSURLIsPackageKey,NSURLIsApplicationKey,NSURLIsHiddenKey,NSURLIsAliasFileKey,NSURLIsSymbolicLinkKey,NSURLIsVolumeKey] error:NULL];
 if(!v)return fnfErr;
 *out=([v[NSURLIsDirectoryKey] boolValue]?8:4)|([v[NSURLIsPackageKey] boolValue]?2:0)|
  ([v[NSURLIsApplicationKey] boolValue]?1:0)|([v[NSURLIsHiddenKey] boolValue]?64:0)|
  ([v[NSURLIsAliasFileKey] boolValue]?16:0)|([v[NSURLIsSymbolicLinkKey] boolValue]?32:0)|
  ([v[NSURLIsVolumeKey] boolValue]?4096:0);
 return 0;
}
static int catInfo32(uint8_t *p){
 if(!p)return paramErr;
 int16_t vol,index;g32 name,node;
 memcpy(&vol,p+22,2);memcpy(&index,p+28,2);memcpy(&node,p+48,4);memcpy(&name,p+18,4);
 FSRef ref;OSStatus e=FSResolveNodeID(vol,node,&ref);
 if(!e&&index>0){
  UInt8 path[4096];e=FSRefMakePath(&ref,path,sizeof path);
  if(!e){
   NSString *dir=[NSString stringWithUTF8String:(char*)path];
   NSMutableDictionary *cache=NSThread.currentThread.threadDictionary;
   NSArray *entries=cache[@"MVchildren"];
   if(index==1||![cache[@"MVparent"] isEqual:dir]||!entries){
    entries=[[NSFileManager.defaultManager contentsOfDirectoryAtPath:dir error:NULL] sortedArrayUsingSelector:@selector(compare:)];
    if(entries){cache[@"MVparent"]=dir;cache[@"MVchildren"]=entries;}
   }
   if(index>entries.count)e=fnfErr;
   else e=childRef32(vol,node,entries[index-1],&ref);
  }
 }else if(!e&&!index&&name){
  uint8_t *q=G2H(name);NSString *s=[[[NSString alloc]initWithBytes:q+1 length:*q encoding:NSMacOSRomanStringEncoding]autorelease];
  if(s.length)e=childRef32(vol,node,s,&ref);
 }
 FSCatalogInfo ci={0};HFSUniStr255 uni={0};
 if(!e)e=FSGetCatalogInfo(&ref,kFSCatInfoGettableInfo,&ci,&uni,NULL,NULL);
 if(!e&&name&&index){
  NSString *s=[NSString stringWithCharacters:uni.unicode length:uni.length];
  if(!CFStringGetPascalString((CFStringRef)s,G2H(name),256,kCFStringEncodingMacRoman))e=-37;
 }
 if(!e){
  BOOL dir=!!(ci.nodeFlags&kFSNodeIsDirectoryMask);
  p[30]=(dir?16:0)|(ci.nodeFlags&kFSNodeLockedMask?1:0);p[31]=0;
  memcpy(p+32,ci.finderInfo,16);memcpy(p+48,&ci.nodeID,4);
  memset(p+52,0,20);
  uint32_t sizes[]={ci.dataLogicalSize,ci.dataPhysicalSize,ci.rsrcLogicalSize,ci.rsrcPhysicalSize};
  if(dir){uint16_t count=MIN(ci.valence,65535);memcpy(p+52,&count,2);}
  else{memcpy(p+54,sizes,8);memcpy(p+64,sizes+2,8);}
  memcpy(p+72,&ci.createDate.lowSeconds,4);memcpy(p+76,&ci.contentModDate.lowSeconds,4);memcpy(p+80,&ci.backupDate.lowSeconds,4);
  memcpy(p+84,ci.extFinderInfo,16);memcpy(p+100,&ci.parentDirID,4);
 }
 int16_t result=e;memcpy(p+16,&result,2);return result;
}
static void t_spec32(uint32_t *args, struct hres *r) {
 uint8_t *s=G2H(A(0)); int16_t vol;uint32_t parent;
 memcpy(&vol,s,2);memcpy(&parent,s+2,4);
 if(s[6]>63){RET(-50);return;}
 NSString *n=[[[NSString alloc] initWithBytes:s+7 length:s[6] encoding:NSMacOSRomanStringEncoding] autorelease];
 NSString *base=[NSString stringWithFormat:@"/.vol/%u/%u",(unsigned)(uint16_t)vol,parent];
 NSString *path=[base stringByAppendingPathComponent:n];
 OSStatus e=childRef32(vol,parent,n,G2H(A(1)));
 if(e)e=FSPathMakeRef((const UInt8*)path.fileSystemRepresentation,G2H(A(1)),NULL);
 if(e){
  NSString *b=[NSString stringWithUTF8String:G2H(*(g32*)G2H(g_argv))];
  while(b.length>1){
   if([b.lastPathComponent isEqualToString:n]){
    FSRef ref;FSCatalogInfo ci;
    if(!FSPathMakeRef((const UInt8*)b.fileSystemRepresentation,&ref,NULL)&&!FSGetCatalogInfo(&ref,kFSCatInfoVolume|kFSCatInfoParentDirID,&ci,NULL,NULL,NULL)&&ci.volume==vol&&ci.parentDirID==parent){memcpy(G2H(A(1)),&ref,sizeof ref);e=0;break;}
   }
   b=b.stringByDeletingLastPathComponent;
  }
 }
 RET(e);
}

static void t_bundlefn32(uint32_t *args, struct hres *r) {
 char name[512]="_";CFStringRef str=hobj_unwrap(A(1));
 if(!str||!CFStringGetCString(str,name+1,sizeof(name)-1,kCFStringEncodingUTF8)){RET(0);return;}
 g32 address=host_lookup(name);
 LOG("CFBundle lookup %s => %#x\n",name,address);RET(address);
}

static void setcatalog32(uint32_t *args,struct hres *r){
 UInt8 path[4096];OSStatus e=FSRefMakePath(G2H(A(0)),path,sizeof path);
 if(e||!A(2)){RET(e?e:paramErr);return;}
 NSString *root=[[NSString stringWithUTF8String:getenv("HOME")] stringByAppendingString:@"/"];
 if(![[NSString stringWithUTF8String:(char*)path] hasPrefix:root]){RET(permErr);return;}
 FSCatalogInfo ci={0};const uint8_t *src=G2H(A(2));
 memcpy(&ci,src,68);memcpy(ci.finderInfo,src+72,72);
 RET(FSSetCatalogInfo(G2H(A(0)),A(1),&ci));
}
static void t_catalog32(uint32_t *args, struct hres *r) {
 FSCatalogInfo ci={0};HFSUniStr255 name={0};
 OSStatus e=FSGetCatalogInfo(G2H(A(0)),A(1)|(A(4)?kFSCatInfoVolume|kFSCatInfoParentDirID:0),&ci,&name,NULL,G2H(A(5)));
 if(!e){
  if(A(2)){
   _Static_assert(sizeof(ci)==148 && offsetof(FSCatalogInfo,finderInfo)==76,"catalog layout");
   uint8_t *dest=G2H(A(2));
   memcpy(dest,&ci,68);memset(dest+68,0,4);
   memcpy(dest+72,ci.finderInfo,72);
  }
  if(A(3))memcpy(G2H(A(3)),&name,sizeof name);
  if(A(4)){
   uint8_t *d=G2H(A(4));memcpy(d,&ci.volume,2);memcpy(d+2,&ci.parentDirID,4);
   NSString *str=[NSString stringWithCharacters:name.unicode length:name.length];
   if(!CFStringGetPascalString((CFStringRef)str,d+6,64,kCFStringEncodingMacRoman))e=-37;
  }
 }
 RET(e);
}

static void t_find32(uint32_t *args, struct hres *r) {
 CFRange found={0};Boolean ok=CFStringFindWithOptions(hobj_unwrap(A(0)),hobj_unwrap(A(1)),CFRangeMake((int32_t)A(2),(int32_t)A(3)),A(4),&found);
 if(ok&&A(5)){int32_t *p=G2H(A(5));p[0]=found.location;p[1]=found.length;}
 RET(ok);
}

static void t_mkdir32(uint32_t *args,struct hres *r) {
 UInt8 path[4096];OSStatus e=FSRefMakePath(G2H(A(0)),path,sizeof path);
 if(e){RET(e);return;}
 NSString *base=[NSString stringWithUTF8String:(char*)path];
 NSString *home=[NSString stringWithUTF8String:getenv("HOME")];
 if(![base isEqual:home]&&![base hasPrefix:[home stringByAppendingString:@"/"]]){LOG("outside isolated home: %s\n",path);RET(-54);return;}
 FSRef ref;
 e=FSCreateDirectoryUnicode(G2H(A(0)),A(1),G2H(A(2)),A(3),G2H(A(4)),&ref,NULL,G2H(A(7)));
 if(!e&&A(5))memcpy(G2H(A(5)),&ref,sizeof ref);
 if(!e&&A(6)){FSCatalogInfo ci;HFSUniStr255 name;
 e=FSGetCatalogInfo(&ref,kFSCatInfoVolume|kFSCatInfoParentDirID,&ci,&name,NULL,NULL);
 if(!e){uint8_t *d=G2H(A(6));memcpy(d,&ci.volume,2);memcpy(d+2,&ci.parentDirID,4);
 if(!CFStringGetPascalString((CFStringRef)[NSString stringWithCharacters:name.unicode length:name.length],d+6,64,kCFStringEncodingMacRoman))e=-37;}}
 RET(e);
}

static void t_resource32(uint32_t *args,struct hres *r) {
 Handle h=GetResource(A(0),(short)A(1));
 if(!h){RET(0);return;}
 Size n=GetHandleSize(h);
 if(n<0||n>INT32_MAX)die("invalid resource size");
 g32 slot=gmalloc(4),data=gmalloc(n);
 *(g32*)G2H(slot)=data;
 if(n)memcpy(G2H(data),*h,n);
 ReleaseResource(h);
 RET(slot);
}

static void t_named32(uint32_t *args,struct hres *r) {
 Handle h=GetNamedResource(A(0),G2H(A(1)));
 if(!h){RET(0);return;}
 Size n=GetHandleSize(h);
 if(n<0||n>INT32_MAX)die("invalid resource size");
 g32 slot=gmalloc(4),data=gmalloc(n);
 *(g32*)G2H(slot)=data;
 if(n)memcpy(G2H(data),*h,n);
 ReleaseResource(h);
 RET(slot);
}

// No PowerPC CFM loader in this Intel host. Let callers handle absent modules.
static void noFragment32(uint32_t *args,struct hres *r){
 if(A(5))*(g32*)G2H(A(5))=0;
 if(A(6))*(g32*)G2H(A(6))=0;
 if(A(7))*(uint8_t*)G2H(A(7))=0;
 RET(cfragNoLibraryErr);
}
static void t_task32(uint32_t *args,struct hres *r) {
 ThreadTaskRef task=NULL;OSErr e=GetThreadCurrentTaskRef(&task);
 if(!e)*(g32*)G2H(A(0))=hobj_wrap(task);
 RET(e);
}

extern void *guest_main_cfbundle(void);
static void t_indstr32(uint32_t *args,struct hres *r){
 (void)r;uint8_t *out=G2H(A(0));*out=0;
 static int opened;
 if(!opened){CFBundleRef b=guest_main_cfbundle(); if(b){int f=CFBundleOpenBundleResourceMap(b);LOG("menu32: resource map %d\n",f);opened=1;}}
 Handle h=GetResource('STR#',(short)A(1));if(!h)return;
 Size size=GetHandleSize(h);const uint8_t *v=(const uint8_t*)*h;
 int index=(short)A(2);
 if(size>=2 && index>0 && index<=v[0]*256+v[1]){
  Size pos=2;
  for(int i=1;i<index&&pos<size;i++)pos+=1+v[pos];
  if(pos<size && pos+1+v[pos]<=size)memcpy(out,v+pos,1+v[pos]);
 }
 ReleaseResource(h);
}

#include <dlfcn.h>
// Old Power Manager selector list is absent on hosts without this API.
static int legacy_pm_count(void){
 int16_t (*fn)(void)=dlsym(RTLD_DEFAULT,"PMSelectorCount");return fn?fn():0;
}
static int legacy_close_cfm(void *id){return id?cfragConnectionIDErr:paramErr;}
// The 32-bit Macdoze entry points expect Carbon ticks, not milliseconds.
// The guest does its own conversion and compares with its own clock.
static uint32_t movies_double_ticks(void){
 double seconds=[NSEvent doubleClickInterval];
 if(!isfinite(seconds)||seconds<=0||seconds>UINT32_MAX/60.0)return 30;
 uint32_t ticks=(uint32_t)(seconds*60.0+0.5);
 return ticks?ticks:1;
}
// HIToolbox still exports this legacy UI-thread API on the tested system.
// Its declaration is hidden from 64-bit SDK consumers.
static uint32_t movies_caret_ticks(void){
 if(![NSThread isMainThread])return 30;
 typedef UInt32 (*ReadTicks)(void);
 static ReadTicks read_ticks;
 static dispatch_once_t once;
 dispatch_once(&once,^{read_ticks=(ReadTicks)dlsym(RTLD_DEFAULT,"GetCaretTime");});
 return read_ticks?read_ticks():30;
}
static int legacy_button(void){return (NSEvent.pressedMouseButtons&1)!=0;}
struct ae32ctx {g32 fn, ref;};
static OSErr ae32invoke(const AppleEvent *in,AppleEvent *out,SRefCon ref){
 struct ae32ctx *ctx=(void*)ref;
 g32 storage=gcalloc(4,4);g32 *p=G2H(storage);
 if(in){p[0]=in->descriptorType;p[1]=hobj_wrap(in->dataHandle);}
 if(out){p[2]=out->descriptorType;p[3]=hobj_wrap(out->dataHandle);}
 OSErr err=gcall(ctx->fn,3,in?storage:0,out?storage+8:0,ctx->ref);
 if(out){out->descriptorType=p[2];out->dataHandle=hobj_unwrap(p[3]);}
 gfree(storage);return err;
}
static void ae32install(uint32_t *args,struct hres *r){
 if(A(4)&255){RET(paramErr);return;}
 struct ae32ctx *ctx=malloc(sizeof *ctx);ctx->fn=A(2);ctx->ref=A(3);
 OSErr e=AEInstallEventHandler(A(0),A(1),ae32invoke,(SRefCon)ctx,false);
 if(e)free(ctx);RET(e);
}
static void timer32fire(EventLoopTimerRef ref,void *ptr){
 struct ghandler *h=ptr;gcall(h->fn,2,hobj_wrap(ref),h->ud);
}
static void timer32install(uint32_t *args,struct hres *r){
 struct ghandler *h=malloc(sizeof *h);h->fn=A(5);h->ud=A(6);
 double when,interval;memcpy(&when,args+1,8);memcpy(&interval,args+3,8);
 EventLoopTimerRef t=NULL;
 OSStatus e=InstallEventLoopTimer(hobj_unwrap(A(0)),when,interval,timer32fire,h,&t);
 if(e)free(h);else if(A(7))*(g32*)G2H(A(7))=hobj_wrap(t);
 RET(e);
}
static OSStatus standard32(EventTargetRef ref){
 OSStatus (*fn)(EventTargetRef)=dlsym(RTLD_DEFAULT,"InstallStandardEventHandler");
 return fn?fn(ref):unimpErr;
}
static NSData *resource32(ResType kind,short idx){
 Handle h=GetResource(kind,idx);if(!h)return nil;
 Size len=GetHandleSize(h);NSData *d=[NSData dataWithBytes:*h length:len];ReleaseResource(h);return d;
}
static NSMenu *menu32(int idx){
 NSData *bar=resource32('MBAR',idx);const uint8_t *p=bar.bytes;
 LOG("menu32: requested %d got %lu bytes err %d\n",idx,bar.length,ResError());if(bar.length<2)return nil;
 int le=p[1]==0; unsigned count=le?p[0]:p[0]*256+p[1];if(bar.length<2+2*count)return nil;
 NSMenu *root=[[NSMenu alloc]initWithTitle:@""];
 for(unsigned i=0;i<count;i++){
  int ident=le?p[2+i*2]+256*p[3+i*2]:p[2+i*2]*256+p[3+i*2];NSData *data=resource32('MENU',ident);
  const uint8_t *q=data.bytes;size_t len=data.length;
  if(len<15||len<15u+q[14])continue;
  NSString *title=(q[14]==1&&q[15]==20)?@"Apple":[NSString stringWithCString:"" encoding:NSUTF8StringEncoding];
  if(!title.length)title=[[[NSString alloc]initWithBytes:q+15 length:q[14] encoding:NSMacOSRomanStringEncoding]autorelease];
  NSMenuItem *top=[root addItemWithTitle:title action:NULL keyEquivalent:@""];
  top.tag=ident;NSMenu *sub=[[[NSMenu alloc]initWithTitle:title]autorelease];top.submenu=sub;
  NSData *ex=resource32('xmnu',ident);const uint8_t *xp=ex.bytes;
  for(size_t j=15+q[14];j<len&&q[j]&&j+5+q[j]<=len;){
   unsigned n=q[j++];NSString *s=[[[NSString alloc]initWithBytes:q+j length:n encoding:NSMacOSRomanStringEncoding]autorelease];j+=n;
   unsigned key=q[j+1];j+=4;
   if([s isEqual:@"-"]){[sub addItem:NSMenuItem.separatorItem];continue;}
   NSString *shortcut=key>32&&key<127?[[NSString stringWithFormat:@"%c",key] lowercaseString]:@"";
   size_t off=4+sub.numberOfItems*32;
   NSMenuItem *item=[sub addItemWithTitle:s action:key=='Q'?@selector(terminate:):NULL keyEquivalent:shortcut];
   if(off+6<=ex.length){uint32_t code;memcpy(&code,xp+off+2,4);item.tag=xp[off]==1?code:CFSwapInt32BigToHost(code);}
  }
 }
 LOG("menu32: parsed %ld menus\n",(long)root.numberOfItems);
 return root;
}
static void findmenu32(uint32_t *args,struct hres *r){
 NSMenu *menu=hobj_unwrap(A(0)); unsigned nth=A(2);
 NSArray *menus=menu?@[menu]:[NSApp.mainMenu.itemArray valueForKey:@"submenu"];
 for(NSMenu *m in menus){
  if(![m isKindOfClass:NSMenu.class])continue;
  int i=0;
  for(NSMenuItem *item in m.itemArray){
   i++;if(item.tag==A(1)&&!--nth){
    if(A(3))*(g32*)G2H(A(3))=hobj_wrap(m);
    if(A(4))*(uint16_t*)G2H(A(4))=i;
    RET(0);return;
   }
  }
 }
 RET(-5620);
}
static void setbar32(NSMenu *bar){if(bar)[NSApp setMainMenu:bar];}
static void drawbar32(void){[NSApp.mainMenu update];}
static void delmenu32(int ident){NSMenuItem *item=[NSApp.mainMenu itemWithTag:(short)ident];if(item)[NSApp.mainMenu removeItem:item];}
static void menuinit32(uint32_t *args,struct hres *r){RET(hobj_wrap(menu32(A(0))));}

static void bulk32(uint32_t *args,struct hres *r){
 ItemCount n=0,limit=A(1);
 if(limit>65536||!A(2)){RET(paramErr);return;}
 FSCatalogInfo *ci=(A(5)||A(7))?calloc(limit,sizeof *ci):NULL;
 HFSUniStr255 *names=A(8)?G2H(A(8)):A(7)?calloc(limit,sizeof *names):NULL;
 OSErr e=FSGetCatalogInfoBulk(hobj_unwrap(A(0)),limit,&n,G2H(A(3)),A(4)|(A(7)?kFSCatInfoVolume|kFSCatInfoParentDirID:0),ci,G2H(A(6)),NULL,names);
 *(g32*)G2H(A(2))=n;
 for(ItemCount i=0;i<n;i++){
  if(A(5)){uint8_t *dst=G2H(A(5)+144*i);memcpy(dst,ci+i,68);memset(dst+68,0,4);memcpy(dst+72,ci[i].finderInfo,72);}
  if(A(7)){uint8_t *d=G2H(A(7)+70*i);memcpy(d,&ci[i].volume,2);memcpy(d+2,&ci[i].parentDirID,4);
   if(!CFStringGetPascalString((CFStringRef)[NSString stringWithCharacters:names[i].unicode length:names[i].length],d+6,64,kCFStringEncodingMacRoman))d[6]=0;}
 }
 free(ci);if(!A(8))free(names);RET(e);
}
static void denydelete32(uint32_t *args,struct hres *r){
 UInt8 path[4096]={0};FSRefMakePath(G2H(A(0)),path,sizeof path);
 LOG("deny32: deletion blocked %s\n",path); RET(permErr);
}

static void pascal32(uint32_t *args,struct hres *r){
 (void)r;uint8_t *s=G2H(A(0)),*d=G2H(A(1));int n=s[0];memmove(d,s+1,n);d[n]=0;
}

static __thread FSRef spec_ref;
static __thread uint8_t spec_key[70];
static __thread int spec_ok;
static void openres32(uint32_t *args, struct hres *r){
 uint8_t *d=G2H(A(0));if(!spec_ok||d[6]>63||memcmp(d,spec_key,7+d[6])){RET(-1);return;}
 ResFileRefNum num=-1;
 OSStatus e=FSOpenResourceFile(&spec_ref,0,NULL,fsRdPerm,&num);
 if(e==eofErr){HFSUniStr255 fork;if(!FSGetResourceForkName(&fork))e=FSOpenResourceFile(&spec_ref,fork.length,fork.unicode,fsRdPerm,&num);}
 LOG("menu32: open resource %d ref %d\n",e,num);RET(e?-1:num);
}
static void makespec32(uint32_t *args,struct hres *r){
 spec_ok=0;uint8_t *name=G2H(A(2)),*d=G2H(A(3));
 if(!name||!d){RET(paramErr);return;}
 NSString *s=[[[NSString alloc]initWithBytes:name+1 length:name[0] encoding:NSMacOSRomanStringEncoding]autorelease];
 NSURL *url=nil;
 if([s hasPrefix:@"/"])url=[NSURL fileURLWithPath:s];
 else if([s containsString:@":"]&&![s hasPrefix:@":"])url=[(NSURL*)CFURLCreateWithFileSystemPath(NULL,(CFStringRef)s,kCFURLHFSPathStyle,false) autorelease];
 else if(s.length<=63){
  int16_t vol=A(0);memcpy(d,&vol,2);memcpy(d+2,&args[1],4);memmove(d+6,name,1+name[0]);
  FSRef ref;OSStatus e=childRef32(vol,A(1),s,&ref);RET(e);return;
 }
 FSRef ref;FSCatalogInfo ci;
 if(!url||!CFURLGetFSRef((CFURLRef)url,&ref)){RET(fnfErr);return;}
 OSStatus e=FSGetCatalogInfo(&ref,kFSCatInfoVolume|kFSCatInfoParentDirID,&ci,NULL,NULL,NULL);
 if(!e){memcpy(d,&ci.volume,2);memcpy(d+2,&ci.parentDirID,4);
 if(!CFStringGetPascalString((CFStringRef)url.lastPathComponent,d+6,64,kCFStringEncodingMacRoman))e=-37;else{spec_ok=1;spec_ref=ref;memcpy(spec_key,d,7+d[6]);}}
 RET(e);
}

static void ctop32(uint32_t *args,struct hres *r){
 (void)r;char *s=G2H(A(0));uint8_t *d=G2H(A(1));size_t n=strnlen(s,255);
 LOG("Dialog32: %.*s\n",(int)n,s);memmove(d+1,s,n);d[0]=n;
}
static CFDictionaryRef w_ProcessInformationCopyDictionary(const ProcessSerialNumber *p, uint32_t m) { return ProcessInformationCopyDictionary(p, m); }
static int w_SetEventParameter(EventRef e, uint32_t name, uint32_t type, uint32_t size, const void *data) { return SetEventParameter(e, name, type, size, data); }

static struct hfn legacy_fns[] = {
 G("_LSCopyItemInfoForRef",basicItemInfo32,"i:pup"),
 G("_PBGetCatInfoSync",catInfo32,"i:p"),
	R("_tcgetattr", t_tcgetattr), R("_tcsetattr", t_tcsetattr),
	R("_fstatvfs", t_fstatvfs), R("_statvfs", t_statvfs),
	R("_NewOTNotifyUPP", t_upp_identity), R("_DisposeOTNotifyUPP", t_nothing),
	R("_NewOTProcessUPP", t_upp_identity), R("_DisposeOTProcessUPP", t_nothing),
	R("_NewAEEventHandlerUPP", t_upp_identity), R("_DisposeAEEventHandlerUPP", t_nothing),
	R("_NewControlActionUPP", t_upp_identity), R("_DisposeControlActionUPP", t_nothing),
	R("_NewControlEditTextValidationUPP", t_upp_identity), R("_DisposeControlEditTextValidationUPP", t_nothing),
	R("_NewControlKeyFilterUPP", t_upp_identity), R("_DisposeControlKeyFilterUPP", t_nothing),
	R("_NewControlUserPaneDrawUPP", t_upp_identity), R("_DisposeControlUserPaneDrawUPP", t_nothing),
	R("_NewControlUserPaneHitTestUPP", t_upp_identity), R("_DisposeControlUserPaneHitTestUPP", t_nothing),
	R("_NewControlUserPaneKeyDownUPP", t_upp_identity), R("_DisposeControlUserPaneKeyDownUPP", t_nothing),
	R("_NewControlUserPaneTrackingUPP", t_upp_identity), R("_DisposeControlUserPaneTrackingUPP", t_nothing),
	R("_NewEventLoopTimerUPP", t_upp_identity), R("_DisposeEventLoopTimerUPP", t_nothing),
	R("_NewModalFilterUPP", t_upp_identity), R("_DisposeModalFilterUPP", t_nothing),
	R("_NewNavEventUPP", t_upp_identity), R("_DisposeNavEventUPP", t_nothing),
	R("_NewNavObjectFilterUPP", t_upp_identity), R("_DisposeNavObjectFilterUPP", t_nothing),
	R("_NewPMSheetDoneUPP", t_upp_identity), R("_DisposePMSheetDoneUPP", t_nothing),
	R("_NewThreadEntryUPP", t_upp_identity), R("_DisposeThreadEntryUPP", t_nothing),
	R("_NewThreadTerminationUPP", t_upp_identity), R("_DisposeThreadTerminationUPP", t_nothing),
	R("_NewUserItemUPP", t_upp_identity), R("_DisposeUserItemUPP", t_nothing),
	R("_NewWindowDefUPP", t_upp_identity), R("_DisposeWindowDefUPP", t_nothing),
	R("_NewEventHandlerUPP", t_upp_identity), R("_DisposeEventHandlerUPP", t_nothing),
	R("_InstallEventHandler", t_InstallEventHandler),
	G("_GetApplicationEventTarget", w_GetApplicationEventTarget, "o:"), G("_GetMainEventQueue", w_GetMainEventQueue, "o:"),
	G("_GetDblTime",movies_double_ticks,"u:"), G("_GetCaretTime",movies_caret_ticks,"u:"),
	G("_GetEventTime",GetEventTime,"d:o"), G("_Button",legacy_button,"i:"),
    G("_PMSelectorCount",legacy_pm_count,"i:"),G("_CloseConnection",legacy_close_cfm,"i:p"),
    G("_GetEventClass", w_GetEventClass, "u:o"), G("_GetEventKind", w_GetEventKind, "u:o"),
	G("_RemoveEventHandler", w_RemoveEventHandler, "i:o"), G("_CallNextEventHandler", w_CallNextEventHandler, "i:oo"),
	G("_GetFrontProcess", w_GetFrontProcess, "i:p"), G("_SameProcess", w_SameProcess, "i:ppp"),
	R("_GetProcessInformation", t_process32), R("_FSpMakeFSRef", t_spec32), R("_CFBundleGetFunctionPointerForName", t_bundlefn32), R("_FSSetCatalogInfo",setcatalog32), R("_FSGetCatalogInfo", t_catalog32), R("_CFStringFindWithOptions", t_find32), R("_FSCreateDirectoryUnicode", t_mkdir32),
 R("_GetResource",t_resource32), R("_GetNamedResource", t_named32),
 R("_GetDiskFragment",noFragment32),R("_GetThreadCurrentTaskRef", t_task32),
 R("_GetIndString", t_indstr32),
 R("_GetIndMenuItemWithCommandID",findmenu32), R("_GetNewMBar", menuinit32), G("_SetMenuBar",setbar32,"v:o"),G("_DrawMenuBar",drawbar32,"v:"),G("_DeleteMenu",delmenu32,"v:i"), R("_AEInstallEventHandler",ae32install), G("_GetCurrentEventLoop",GetCurrentEventLoop,"o:"), R("_InstallEventLoopTimer",timer32install), G("_InstallStandardEventHandler",standard32,"i:o"), R("_FSGetCatalogInfoBulk",bulk32), R("_FSDeleteObject", denydelete32), R("_CopyPascalStringToC", pascal32), R("_FSpOpenResFile",openres32), R("_FSMakeFSSpec", makespec32), R("_CopyCStringToPascal", ctop32), G("_ProcessInformationCopyDictionary", w_ProcessInformationCopyDictionary, "o:pu"),
	R("_GetEventParameter", t_GetEventParameter), G("_SetEventParameter", w_SetEventParameter, "i:ouuup"),
	G("_geteuid", w_geteuid, "u:"), G("_getgid", w_getgid, "u:"), G("_getegid", w_getegid, "u:"), G("_setuid", w_setuid, "i:u"),
	G("_stpcpy", w_stpcpy, "u:up"), R("_strsep", t_strsep),
	R("_strtod_l", t_strtod_l), R("_strtof_l", t_strtof_l), R("_strtold_l", t_strtold_l), R("_strtold", t_strtold),
	R("_strtoll_l", t_strtoll_l), R("_strtoull_l", t_strtoull_l), R("____mb_cur_max_l", t_mb_cur_max_l),
	R("____tolower_l", t_tolower_l), R("____toupper_l", t_toupper_l), R("___maskrune_l", t_maskrune_l),
	R("_btowc_l", t_btowc_l), R("_wctob_l", t_wctob_l), R("_mbrlen_l", t_mbrlen_l), R("_mbrtowc_l", t_mbrtowc_l),
	R("_mbtowc_l", t_mbtowc_l), R("_wcrtomb_l", t_wcrtomb_l), R("_mbsnrtowcs_l", t_mbsnrtowcs_l),
	R("_mbsrtowcs_l", t_mbsrtowcs_l), R("_wcsnrtombs_l", t_wcsnrtombs_l), R("_strcoll_l", t_strcoll_l),
	R("_strxfrm_l", t_strxfrm_l), R("_wcscoll_l", t_wcscoll_l), R("_wcsxfrm_l", t_wcsxfrm_l),
	R("_snprintf_l", t_snprintf_l), R("_asprintf_l", t_asprintf_l),
	R("_clock_gettime", t_clock_gettime), R("_clock_getres", t_clock_getres),
	G("_clock_gettime_nsec_np", w_clock_gettime_nsec_np, "l:u"),
	R("_catopen", t_catopen), R("_catgets", t_catgets), R("_catclose", t_catclose),
	R("_newlocale", t_newlocale), R("_uselocale", t_uselocale), R("_freelocale", t_freelocale),
	D("_kCFPreferencesCurrentApplication", 4, init_cfprefs_app), D("_in6addr_any", 16, init_in6addr_any),
	G("_inet_pton", w_inet_pton, "i:ipp"), R("_inet_ntop", t_inet_ntop), G("_if_nametoindex", w_if_nametoindex, "u:p"),
	G("_socketpair", w_socketpair, "i:iiip"), G("_socketpair$UNIX2003", w_socketpair, "i:iiip"),
	G("_sem_init", w_sem_init, "i:piu"), G("_sem_wait", w_sem_wait, "i:p"), G("_sem_wait$UNIX2003", w_sem_wait, "i:p"),
	G("_sem_post", w_sem_post, "i:p"), G("_sem_destroy", w_sem_destroy, "i:p"),
	G("_poll", w_poll, "i:pui"), G("_poll$UNIX2003", w_poll, "i:pui"),
	R("_pthread_setcancelstate", t_setcancelstate), R("_pthread_setcancelstate$UNIX2003", t_setcancelstate),
	R("_pthread_testcancel", t_testcancel), R("_pthread_testcancel$UNIX2003", t_testcancel),
	G("_nrand48", w_nrand48, "i:p"), G("_jrand48", w_jrand48, "i:p"), G("_erand48", w_erand48, "d:p"),
	R("_div", t_div), R("_lldiv", t_lldiv),
	G("_dirname", w_dirname, "S:p"), G("_basename", w_basename, "S:p"),
	G("_daemon", w_daemon, "i:ii"), G("_daemon$1050", w_daemon, "i:ii"),
	R("_backtrace", t_backtrace), R("_backtrace_symbols_fd", t_nothing),
	R("___vsprintf_chk", t_vsprintf_chk), R("_syslog", t_syslog),
	G("_rint", w_rint, "d:d"), G("_lrint", w_lrint, "i:d"), G("_lrintf", w_lrintf, "i:f"), G("___fpclassifyd", w_fpclassifyd, "i:d"),
	G("_mlock", w_mlock, "i:pu"), G("_munlock", w_munlock, "i:pu"), G("_mkstemp", w_mkstemp, "i:p"),
	G("_swab", w_swab, "v:ppi"), G("_fchdir", w_fchdir, "i:i"), G("_setpriority", w_setpriority, "i:iui"),
	G("_putenv", w_putenv, "i:p"), G("_putenv$UNIX2003", w_putenv, "i:p"), G("_link", w_link, "i:pp"),
	G("___popcountsi2", w_popcount, "i:u"), G("_uname", w_uname, "i:p"), G("_srandomdev", w_srandomdev, "v:"),
	R("_pthread_atfork", t_atfork),
	R("_writev", t_writev), R("_writev$UNIX2003", t_writev), R("_readv", t_readv), R("_readv$UNIX2003", t_readv),
	R("_sendmsg", t_sendmsg), R("_sendmsg$UNIX2003", t_sendmsg), R("_recvmsg", t_recvmsg), R("_recvmsg$UNIX2003", t_recvmsg),
	R("_utimes", t_utimes), R("_setitimer", t_setitimer),
	G("__dyld_image_count", w_dyld_image_count, "u:"), R("__dyld_get_image_name", t_dyld_get_image_name),
	G("__dyld_get_image_header", w_dyld_get_image_header, "u:u"),
	G("__dyld_get_image_vmaddr_slide", w_dyld_get_image_vmaddr_slide, "i:u"),
	R("_libiconv_set_relocation_prefix", t_libiconv_set_relocation_prefix),
	G("_shm_open", w_shm_open, "i:pii"), G("_shm_unlink", w_shm_unlink, "i:p"),
	G("_sigwait", w_sigwait, "i:pp"), G("_sigwait$UNIX2003", w_sigwait, "i:pp"),
	G("_CFLocaleCopyAvailableLocaleIdentifiers", w_CFLocaleCopyAvailableLocaleIdentifiers, "o:"),
	G("_CFBundleCopyLocalizationsForPreferences", w_CFBundleCopyLocalizationsForPreferences, "o:oo"),
	D("_mach_init_routine", 4, init_zero_ptr), D("__cthread_init_routine", 4, init_zero_ptr),
	R("__keymgr_get_and_lock_processwide_ptr", t_keymgr_get_and_lock),
	R("__keymgr_get_and_lock_processwide_ptr_2", t_keymgr_get_and_lock_2),
	R("__keymgr_set_and_unlock_processwide_ptr", t_keymgr_set_and_unlock),
	R("___keymgr_dwarf2_register_sections", t_nothing),
	D("_errno", 4, init_errno), D("_tzname", 8, init_tzname),
	G("_nl_langinfo", w_nl_langinfo, "S:i"), G("_strsignal", w_strsignal, "S:i"),
	R("_NXGetLocalArchInfo", t_NXGetLocalArchInfo),
	R("_getifaddrs", t_getifaddrs), R("_freeifaddrs", t_freeifaddrs),
	R("_getaddrinfo", t_getaddrinfo), R("_freeaddrinfo", t_freeaddrinfo),
	G("_getnameinfo", w_getnameinfo, "i:pupupui"), G("_gai_strerror", w_gai_strerror, "S:i"),
	G("_gzdopen", w_gzdopen, "o:ip"), G("_gzopen", w_gzopen, "o:pp"), G("_gzread", w_gzread, "i:opu"),
	G("_gzwrite", w_gzwrite, "i:opu"), G("_gzclose", w_gzclose, "i:o"), G("_gzerror", w_gzerror, "S:op"),
	G("_zlibVersion", w_zlibVersion, "S:"),
	G("_CFURLCreateFromFileSystemRepresentation", w_CFURLCreateFromFileSystemRepresentation, "o:ppii"),
	G("_CFURLGetFSRef", w_CFURLGetFSRef, "b:op"), G("_FSRefMakePath", w_FSRefMakePath, "i:ppu"),
	G("_FSMakeFSRefUnicode", FSMakeFSRefUnicode, "i:pupup"), G("_FSCompareFSRefs", w_FSCompareFSRefs, "i:pp"),
	G("_CGBitmapContextCreateImage", w_CGBitmapContextCreateImage, "o:o"), G("_CGImageRelease", w_CGImageRelease, "v:o"),
	G("_CGContextSetInterpolationQuality", w_CGContextSetInterpolationQuality, "v:oi"),
	R("_CGDataProviderCreateWithData", t_CGDataProviderCreateWithData),
	R("_CGImageCreateWithJPEGDataProvider", t_CGImageCreateWithJPEGDataProvider),
	R("_CGImageCreateWithPNGDataProvider", t_CGImageCreateWithPNGDataProvider),
	R("_CGContextDrawImage", t_CGContextDrawImage), R("_CGImageCreateWithImageInRect", t_CGImageCreateWithImageInRect),
	R("_CMGetSystemProfile", t_CMGetSystemProfile), R("_CMCloseProfile", t_zero),
	R("_CGDisplayRestoreColorSyncSettings", t_nothing),
	G("_CGColorSpaceCreateWithPlatformColorSpace", w_CGColorSpaceCreateWithPlatformColorSpace, "o:p"),
};

void thunks_legacy_init(void) { REGISTER(legacy_fns); }
