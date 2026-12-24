#include <pthread.h>
#include <dlfcn.h>
// mac32 — run 32-bit i386 Mac programs on Apple Silicon.
//   mac32 [-v] [-t] [-L dir]... program [args...]
//   mac32 [-v] -L dir --tier0-test dylib
#include "mac32.h"
#include <string.h>
#include <stdarg.h>
#include <unistd.h>
#include <limits.h>
#include <time.h>
#include <sys/mman.h>
#include <mach-o/dyld.h>
#include <CoreFoundation/CoreFoundation.h>

int verbose;
extern int trace_calls, unresolved_count;
g32 g_argv, g_envp, g_apple, g_progname;
int g_argc;
extern char **environ;
void set_exe_path(const char *p);

void die(const char *fmt, ...)
{
	va_list ap;
	va_start(ap, fmt);
	fprintf(stderr, "[mac32] fatal: ");
	vfprintf(stderr, fmt, ap);
	fprintf(stderr, "\n");
	va_end(ap);
	_exit(1);
}

static g32 guest_strv(char **v, int n)
{
	g32 arr = gcalloc((uint32_t)n + 1, 4);
	for (int i = 0; i < n; i++) ((g32 *)G2H(arr))[i] = gstrdup(v[i]);
	return arr;
}

static void setup_process(int argc, char **argv)
{
	char rp[PATH_MAX];
	if (!realpath(argv[0], rp)) snprintf(rp, sizeof rp, "%s", argv[0]);
	// MAC32_EXE_AS=<path>: where the program is told it was started from.
	// A game whose depot lost its launcher stub can run another game's
	// identical stub (hl2_osx) while finding its own folder.
	const char *as = getenv("MAC32_EXE_AS");
	if (as && *as) {
		snprintf(rp, sizeof rp, "%s", as);
		LOG("the program is told it is %s\n", rp);
	}
	set_exe_path(rp);
	int ne = 0;
	while (environ[ne]) ne++;
	g_argc = argc;
	g_argv = guest_strv(argv, argc);
	if (as && *as) ((g32 *)G2H(g_argv))[0] = gstrdup(rp);	// the program's argv[0] only
	g_envp = guest_strv(environ, ne);
	char ex[PATH_MAX + 20];
	snprintf(ex, sizeof ex, "executable_path=%s", rp);
	char *ap[1] = { ex };
	g_apple = guest_strv(ap, 1);
	const char *leaf = strrchr(argv[0], '/');
	g_progname = gstrdup(leaf ? leaf + 1 : argv[0]);
}

static int tier0_test(const char *path)
{
	char *av[1] = { (char *)path };
	setup_process(1, av);
	struct image *img = macho_load(path);
	fprintf(stderr, "[mac32] loaded %s, %d unresolved imports\n", path, unresolved_count);
	macho_run_initializers(img);
	fprintf(stderr, "[mac32] initializers done\n");

	g32 ft = macho_sym(img, "_Plat_FloatTime");
	double t0 = gcall_fp(ft, 0);
	usleep(250000);
	double t1 = gcall_fp(ft, 0);
	fprintf(stderr, "[mac32] Plat_FloatTime: %.6f -> %.6f (slept 0.25 s, delta %.3f)\n", t0, t1, t1 - t0);

	g32 msg = macho_sym(img, "_Msg");
	g32 fmt = gstrdup("Msg from 32-bit tier0: %s %d %.2f\n");
	g32 s = gstrdup("hello");
	double pi = 3.14159;
	uint32_t pw[2];
	memcpy(pw, &pi, 8);
	uint32_t a[5] = { fmt, s, 42, pw[0], pw[1] };
	gcallv(msg, 5, a, NULL);
	fflush(stdout);
	return 0;
}

// Foo.app -> Foo.app/Contents/MacOS/<CFBundleExecutable>
static int bundle_executable(const char *path, char *out, size_t n)
{
	size_t l = strlen(path);
	while (l && path[l - 1] == '/') l--;
	if (l < 4 || strncmp(path + l - 4, ".app", 4)) return 0;
	char plist[PATH_MAX];
	snprintf(plist, sizeof plist, "%.*s/Contents/Info.plist", (int)l, path);
	CFURLRef url = CFURLCreateFromFileSystemRepresentation(NULL, (const UInt8 *)plist, (CFIndex)strlen(plist), false);
	CFReadStreamRef st = CFReadStreamCreateWithFile(NULL, url);
	CFRelease(url);
	if (!st || !CFReadStreamOpen(st)) die("%s: cannot read Contents/Info.plist", path);
	CFPropertyListRef pl = CFPropertyListCreateWithStream(NULL, st, 0, kCFPropertyListImmutable, NULL, NULL);
	CFReadStreamClose(st);
	CFRelease(st);
	CFStringRef name = pl ? CFDictionaryGetValue(pl, CFSTR("CFBundleExecutable")) : NULL;
	char nm[256];
	if (!name || !CFStringGetCString(name, nm, sizeof nm, kCFStringEncodingUTF8)) die("%s: no CFBundleExecutable", path);
	snprintf(out, n, "%.*s/Contents/MacOS/%s", (int)l, path, nm);
	CFRelease(pl);
	return 1;
}

// Our 32-bit runtime library (guest/libmac32rt.dylib) fills in what the old
// libstdc++/libgcc provided as 32-bit code. It lives next to the mac32 binary.
static void load_runtime(void)
{
	char self[PATH_MAX], exe[PATH_MAX], rt[PATH_MAX];
	uint32_t n = sizeof self;
	if (_NSGetExecutablePath(self, &n)) die("cannot find own path");
	if (!realpath(self, exe)) snprintf(exe, sizeof exe, "%s", self);	// wrappers run a symlink to us
	char *slash = strrchr(exe, '/');
	*slash = 0;
	const char *suffix="/Mac32.app/Contents/MacOS";
 if(strlen(exe)>strlen(suffix)&&!strcmp(exe+strlen(exe)-strlen(suffix),suffix))exe[strlen(exe)-strlen(suffix)]=0;
 snprintf(rt, sizeof rt, "%s/guest/libmac32rt.dylib", exe);
	if (!macho_load(rt)) die("cannot load %s (run make)", rt);
	snprintf(rt, sizeof rt, "%s/guest/libmac32cxx.dylib", exe);	// C++ exceptions + RTTI
	if (!macho_load(rt)) die("cannot load %s (run make)", rt);
	snprintf(rt, sizeof rt, "%s/guest/libmac32cxx2.dylib", exe);	// LLVM libc++ (/usr/lib/libc++.1.dylib)
	if (!macho_load(rt)) die("cannot load %s (run make)", rt);
	snprintf(rt, sizeof rt, "%s/guest/libmac32ios.dylib", exe);	// iostreams
	if (!macho_load(rt)) die("cannot load %s (run make)", rt);
}

// Enter an LC_UNIXTHREAD executable at "start" with the stack the kernel
// would build: esp -> argc, argv[], 0, envp[], 0, apple[], 0. A 3-byte shim
// drops the return address gcall pushes, then jumps to start. start never
// returns; it calls exit().
static void run_entry(g32 entry)
{
	uint32_t na = 0, ne = 0, np = 0;
	while (((g32 *)G2H(g_argv))[na]) na++;
	while (((g32 *)G2H(g_envp))[ne]) ne++;
	while (((g32 *)G2H(g_apple))[np]) np++;
	uint32_t n = 1 + na + 1 + ne + 1 + np + 1;
	uint32_t *v = calloc(n, 4), k = 0;
	v[k++] = na;
	for (uint32_t j = 0; j < na; j++) v[k++] = ((g32 *)G2H(g_argv))[j];
	k++;
	for (uint32_t j = 0; j < ne; j++) v[k++] = ((g32 *)G2H(g_envp))[j];
	k++;
	for (uint32_t j = 0; j < np; j++) v[k++] = ((g32 *)G2H(g_apple))[j];
	k++;
	g32 shim = low_pages(16, PROT_READ | PROT_WRITE | PROT_EXEC);
	uint8_t *p = G2H(shim);
	int32_t rel = (int32_t)(entry - (shim + 8));
	p[0] = 0x83; p[1] = 0xc4; p[2] = 0x04;		// add $4, %esp
	p[3] = 0xe9; memcpy(p + 4, &rel, 4);		// jmp start
	LOG("entering %#x with %u args\n", entry, na);
	gcallv(shim, (int)n, v, NULL);
	die("start returned");
}

static void *churn_thread(void *fn) { gcall((g32)(uintptr_t)fn, 1, 1); return NULL; }

// Test only the supplied StarMaker UI switch effect. Never create a sound
// or extract the bank. Pause after both source paths have had time to run.
static int studio_sound_test(struct image *img){
 extern int studio_sound_stats(int);
 FILE *fp=fopen("/Volumes/MoviesData/data/Audio/starmaker.lug","rb");
 if(!fp)return 1;
 unsigned char head[9000];size_t n=fread(head,1,sizeof head,fp);fclose(fp);
 size_t i=0;while(i+44<n&&memcmp(head+i,"RIFF",4))i++;
 if(i+44>=n||memcmp(head+i+8,"WAVEfmt ",8)||memcmp(head+i+36,"data",4)||head[i+20]!=1||head[i+22]!=1||head[i+34]!=16)return 2;
 uint32_t rate=0,size=0;memcpy(&rate,head+i+24,4);memcpy(&size,head+i+40,4);
 if(!size||i+44+size>n||rate!=44100)return 3;
 g32 data=gcalloc(1,size+32);memcpy(G2H(data+32),head+i+44,size);
 #define RAL_FN(k) macho_sym(img,"_al" #k)
 #define RAL_CALL(k,n,...) ((g32)gcall(RAL_FN(k),n,##__VA_ARGS__))
 if(!RAL_FN(GenSources)||!RAL_FN(GenBuffers)||!RAL_FN(BufferData)||!RAL_FN(Sourcei)||!RAL_FN(SourcePlay)||!RAL_FN(GetError)||!RAL_FN(GetSourcei)||!RAL_FN(SourceStop)||!RAL_FN(DeleteSources)||!RAL_FN(DeleteBuffers))return 4;
 uint32_t *id=G2H(data);
 RAL_CALL(GetError,0);
 RAL_CALL(GenBuffers,2,1,data);
 RAL_CALL(BufferData,5,id[0],0x1101,data+32,size,rate);
 RAL_CALL(GenSources,2,2,data+4);
 for(int k=1;k<=2;k++)RAL_CALL(Sourcei,3,id[k],0x1009,id[0]);
 unsigned err=RAL_CALL(GetError,0);
 fprintf(stderr,"Audio32 original UI switch %u bytes %u Hz, buffer %u sources %u %u, setup error %#x\n",size,rate,id[0],id[1],id[2],err);
 if(err||!id[0]||!id[1]||!id[2])return 5;
 studio_sound_stats(1);
 for(int k=1;k<=2;k++)RAL_CALL(SourcePlay,1,id[k]);
 usleep(390000);
 err=RAL_CALL(GetError,0);
 for(int k=1;k<=2;k++)RAL_CALL(GetSourcei,3,id[k],0x1010,data+12+k*4);
 fprintf(stderr,"Audio32 play error %#x states %#x %#x\n",err,id[4],id[5]);
 int rc=studio_sound_stats(0);
 for(int k=1;k<=2;k++)RAL_CALL(SourceStop,1,id[k]);
 RAL_CALL(DeleteSources,2,2,data+4);RAL_CALL(DeleteBuffers,2,1,data);
 int stopped=id[4]==0x1014&&id[5]==0x1014;
 gfree(data);
 return err||rc||!stopped;
 #undef RAL_CALL
 #undef RAL_FN
}
// Run RALib with the original UI sample, without the game entry point.
static int test_ral(char *path)
{
    char *av[]={path,NULL};
    setup_process(1,av);
    struct image *img=macho_load(path);
    if(!img)die("Cannot load audio framework");
    low_exe_placed(0);
    g32 start=macho_sym(img,"_alutInit"),current=macho_sym(img,"_alcGetCurrentContext");
    g32 device=macho_sym(img,"_alcGetContextsDevice"),stop=macho_sym(img,"_alutExit");
    if(!start||!current||!device||!stop)die("Missing RALib entry");
    macho_run_initializers(img);
    gcall(start,2,0,0);
    g32 ctx=(g32)gcall(current,0);
    if(!ctx||!gcall(device,1,ctx))die("RALib did not establish a device/context");
    fprintf(stderr,"i386 RALib opened a device and active context\n");
    int audioFailure=studio_sound_test(img);
    if(audioFailure){fprintf(stderr,"Audio32 failed %d\n",audioFailure);return 12;}
    gcall(stop,0);
    if((g32)gcall(current,0))die("RALib context still active");
    fprintf(stderr,"i386 RALib released context\n");
    // Exercise the exact entry used by AudioLib. Its second parameter is
    // a seven-word callback table, unused for this idle context test.
    g32 create=macho_sym(img,"_RAL_Create"),release=macho_sym(img,"_RAL_Release");
    g32 close_device=macho_sym(img,"_alcCloseDevice");
    if(!create||!release||!close_device)die("No engine entry points");
    g32 table=gcalloc(7,4);
    ctx=(g32)gcall(create,2,0,table);
    if(!ctx||ctx!=(g32)gcall(current,0))die("No current RAL_Create context");
    g32 dev=(g32)gcall(device,1,ctx);
    if(!dev)die("No RAL_Create device");
    gcall(release,1,ctx);
    gcall(close_device,1,dev);
    if((g32)gcall(current,0)==ctx)die("RAL_Release retained the current context");
    fprintf(stderr,"RAL_Create, active device and RAL_Release passed (no playback)\n");
    return 0;
}

// Run the i386 BigCursor ABI without loading the game or a real save.
static int test_cursor(char *path)
{
    char *av[]={path,NULL};
    setup_process(1,av);
    struct image *img=macho_load(path);
    if(!img)die("Cannot load BigCursor");
    low_exe_placed(0);
    g32 init=macho_sym(img,"__Z16InitializeCursorv");
    g32 set=macho_sym(img,"__Z14SetCursorImagePhii5Point");
    g32 show=macho_sym(img,"__Z13ShowBigCursorv");
    if(!init||!set||!show)die("Missing cursor entry");
    extern void mac32_early_app(void);
    mac32_early_app();
    macho_run_initializers(img);
    g32 buf=gcalloc(1024,4);
    trace_calls=getenv("MAC32_TRACE")!=NULL;
    gcall(init,0);
    extern int cursor_check32(int);
    for(int i=0;i<32;i++){
        memset(G2H(buf),0,4096);
        for(int y=0;y<24;y++)for(int x=0;x<=y/2;x++)
            ((uint32_t*)G2H(buf))[32*y+x]=0xffffffff;
        gcall(set,4,buf,32,32,(i<<16)|i);
        gcall(show,0);
        if(!cursor_check32(i))die("BigCursor hotspot check failed at %d",i);
    }
    fprintf(stderr,"32 BigCursor replacements and active cursor hotspots verified\n");
    gfree(buf);return 0;
}

// The bundled sound engine asks for Windows-style read-only paths.
static int bank_probe(void){
 g32 path=gstrdup("Data\\Audio\\soundbank_01.lug"),buf=gcalloc(1,64);
 g32 attrs=host_lookup("!_GetFileAttributesA");
 g32 open=macho_find_any("__ZN2PK4Disk8Managers18ThreadedSingleHead8CManager16InternalOpenFileEPKcRPv");
 g32 read=macho_find_any("__ZN2PK4Disk8Managers18ThreadedSingleHead8CManager16InternalReadFileEPvS4_jj");
 if(!attrs||!open)return 1;
 g32 a=(g32)gcall(attrs,1,path);
 fprintf(stderr,"Audio32 bank attributes %#x\n",a);
 if(!(gcall(open,2,path,buf+40)&255))return 2;
 g32 h=*(g32*)G2H(buf+40);
 fprintf(stderr,"Audio32 bank handle %#x\n",h);
 if(!h||h==0xffffffff)return 2;
 g32 close=macho_find_any("_CloseHandle");
 if(!read||!close)return 3;
 int ok=gcall(read,4,h,buf,0,16)&255;
 int rc=!ok||memcmp(G2H(buf),"LiOnHeAd",8)||a==0xffffffff;
 fprintf(stderr,"Audio32 AudioLib header read %d signature %d\n",ok,!memcmp(G2H(buf),"LiOnHeAd",8));
 unsigned char reference[16];
 FILE *f=fopen("/Volumes/MoviesData/data/Audio/soundbank_01.lug","rb");
 if(!f||fseek(f,526403,SEEK_SET)||fread(reference,1,16,f)!=16)return 4;
 fclose(f);
 ok=gcall(read,4,h,buf,526403,16)&255;
 fprintf(stderr,"Audio32 AudioLib seek to UI sample %d exact %d\n",ok,!memcmp(G2H(buf),reference,16));
 rc|=!ok||memcmp(G2H(buf),reference,16);
 gcall(close,1,h);gfree(path);gfree(buf);return rc;
}
// Offline queue regression. No app entry point, framework initializers,
// user interface, OS mouse events or changes to application files.
static int test_input_queue(char *path,char *fw){
 char *av[]={path,NULL};setup_process(1,av);macho_add_search_dir(fw);
 struct image *img=macho_load(path);
 if(!img)return 2;
 low_exe_placed(0);
 if(getenv("MOVIES_BANK_CHECK")){
  char mac[2048];snprintf(mac,sizeof mac,"%s/Macdoze.framework/Versions/A/Macdoze",fw);
  struct image *lib=macho_load(mac);if(!lib)return 1;
  macho_run_initializers(lib);return bank_probe();
 }
 extern int test_key32(g32);
 if(test_key32(macho_local_sym(img,"_get_globals")))return 10;
 // Exercise both the original Macdoze wrappers and the original game
 // decision on a blank WWindow fixture. No clicks, edits or initialization.
 g32 dbl=host_lookup("_GetDblTime"),caret=host_lookup("_GetCaretTime");
 g32 doubleTime=macho_find_any("_GetDoubleClickTime"),blink=macho_find_any("_GetCaretBlinkTime");
 g32 wasDouble=macho_local_sym(img,"__ZN2TM7WWindow16WasDoubleClickedEv");
 g32 timer=macho_local_sym(img,"__ZN2MV7MVTimer15GetMillisecondsEv");
 if(!dbl||!caret||!doubleTime||!blink||!wasDouble||!timer)die("Input32 missing editor timing path");
 uint32_t dt=gcall(dbl,0),ct=gcall(caret,0);
 uint32_t direct=gcall(doubleTime,0),ms=gcall(blink,0);
 if(!dt||direct!=dt||(ct&&ct<3600&&!ms))die("Input32 editor intervals");
 g32 window=gcalloc(1,0x200);
 uint32_t *stamp=(uint32_t*)G2H(window+0x1c4);
 *stamp=(uint32_t)gcall(timer,0)-dt*10u-1u;
 int slow=(uint8_t)gcall(wasDouble,1,window);
 *stamp=(uint32_t)gcall(timer,0);
 int fast=(uint8_t)gcall(wasDouble,1,window);
 gfree(window);
 fprintf(stderr,"Input32 editor double=%u ticks caret=%u ticks blink=%u ms immediate=%d expired=%d\n",dt,ct,ms,fast,slow);
 if(!fast||slow)die("Input32 editor double-click decision");
 #define QUEUE_FN(v,n) g32 v=macho_find_any(n);if(!v)die("Input32 missing: %s",n)
 QUEUE_FN(deviceVtable,"__ZTVN9IndirectX22ImpDirectInputDevice8AE");
 QUEUE_FN(createMouse,"__ZN9IndirectX25IdxDirectInputDeviceMouseC1Ev");
 QUEUE_FN(acquire,"__ZN9IndirectX20IdxDirectInputDevice7AcquireEv");
 QUEUE_FN(configure,"__ZN9IndirectX20IdxDirectInputDevice11SetPropertyERKN7MacDoze5_GUIDEPKNS_12DIPROPHEADERE");
 QUEUE_FN(push,"__ZN9IndirectX20IdxDirectInputDevice14PushDeviceDataERKNS_18DIDEVICEOBJECTDATAE");
 QUEUE_FN(createManager,"__ZN2MV13CInputManagerC2Ev");
 QUEUE_FN(process,"__ZN2MV16CInputManagerSys7ProcessEv");
 QUEUE_FN(nextEvent,"__ZN2MV13CInputManager12GetNextEventERNS_10InputEventE");
 QUEUE_FN(held,"__ZN2MV13CInputManager12IsButtonDownEi");
 QUEUE_FN(managerSlot,"__ZN2MV13CInputManager13pInputManagerE");
 #undef QUEUE_FN
 #define MENU_LOCAL(v,n) g32 v=macho_local_sym(img,n);if(!v)die("Input32 missing: %s",n)
 MENU_LOCAL(msg,"__Z7MsgProcPN7MacDoze6HWND__Ejjl");
 MENU_LOCAL(display,"_displayRect");
 MENU_LOCAL(fadeSlot,"__ZN2TM10GlobalFade5PFadeE");
 MENU_LOCAL(suppress,"_SuppressAll");
 MENU_LOCAL(click,"__ZN2TM5Input12IsKeyClickedEi");
 MENU_LOCAL(release,"__ZN2TM5Input14IsKeyUnclickedEi");
 MENU_LOCAL(press,"__ZN2TM5Input12IsKeyPressedEi");
 MENU_LOCAL(post,"__ZN2TM5Input7ProcessEv");
 MENU_LOCAL(frame,"__ZN2TM5Input12ProcessFrameEv");
 MENU_LOCAL(active,"_BIsActive");
 MENU_LOCAL(freeMouse,"_FREEMOUSE");
 MENU_LOCAL(xy,"__ZN2TM5Input17MouseScreenCoordsE");
 MENU_LOCAL(last,"__ZZN2TM5Input12ProcessFrameEvE12lastposition");
 MENU_LOCAL(coords,"__ZN2TM5Input22MouseEventScreenCoordsE");
 #undef MENU_LOCAL
 g32 dev=gcalloc(1,256),manager=gcalloc(1,4096),data=gcalloc(1,64),out=gcalloc(1,64);
 uint32_t *in=G2H(data),*event=G2H(out);
 gcall(createMouse,1,dev);gcall(createManager,1,manager);
 in[0]=20;in[1]=16;in[4]=128;
 if((int)gcall(configure,3,dev,1,data)<0||(int)gcall(acquire,1,dev)<0)die("Input32 device setup");
 // Local device fixture with mouse only, using the manager's i386 layout.
 g32 iface=gcalloc(1,32);
 uint32_t *object=G2H(iface);
 object[0]=deviceVtable+8;object[1]=1;object[2]=dev;
 uint32_t *m=G2H(manager);m[3]=iface;m[5]=iface;
 memset(in,0,20);in[0]=12;
 for(int i=0;i<4;i++){
  in[1]=i%2?0:128;gcall(push,2,dev,data);
  if(i==2)continue; // also exercise a quick click received in one poll
  gcall(process,1,manager);
  for(int k=i==3?2:i;k<=i;k++){
   int ok=gcall(nextEvent,2,manager,out)&255;
   fprintf(stderr,"Input32 event=%d type=%u code=%u pressed=%u\n",ok,event[0],event[1],event[2]);
   if(!ok||event[0]!=1||event[1]!=115||event[2]!=(k%2==0))return 3;
  }
  if((gcall(held,2,manager,115)&255)!=(i%2==0)||(gcall(nextEvent,2,manager,out)&255))return 4;
 }
 // No normal initializers in this isolated harness. Supply the same
 // active manager, stationary pointer, and idle fade as on the menu.
 g32 fade=gcalloc(1,256);
 *(g32*)G2H(managerSlot)=manager;*(g32*)G2H(fadeSlot)=fade;
 *(g32*)G2H(fade+0x8c)=3;
 *(uint8_t*)G2H(active)=1;*(float*)G2H(freeMouse)=0;
 float pt[]={37,249},viewport[]={356,106,800,600};
 memcpy(G2H(display),viewport,sizeof viewport);
 memcpy(G2H(last),pt,8);
 // Exact location observed on Game. The mouse must be queried via the
 // original 0x200 handler, long after the host event was processed.
 extern int test_mouse_message32(g32,g32);
 if(test_mouse_message32(msg,xy))return 9;
 float *loc=G2H(coords);
 gcall(post,0);gcall(post,0);
 if((gcall(click,1,115)|gcall(release,1,115))&1)return 5;
 for(int i=0;i<4;i++){
  in[1]=i%2?0:128;gcall(push,2,dev,data);
  if(i==2)continue;
  gcall(frame,0);gcall(post,0);
  int d=gcall(click,1,115)&1,u=gcall(release,1,115)&1,h=gcall(press,1,115)&1;
  fprintf(stderr,"Input32 menu flags d=%d u=%d held=%d at %.0f %.0f -> %.0f %.0f\n",d,u,h,loc[0],loc[1],loc[2],loc[3]);
  if(d!=(i!=1)||u!=(i!=0)||h!=(i==0)||memcmp(pt,loc,8)||(u&&memcmp(pt,loc+2,8)))return 6;
 }
 // Negative controls for both real menu input gates.
 *(int*)G2H(suppress)=1;if(gcall(release,1,115)&1)return 7;
 *(int*)G2H(suppress)=0;*(g32*)G2H(fade+0x8c)=2;
 if(gcall(release,1,115)&1)return 8;
 fprintf(stderr,"Input32 original input frame, menu flags, coordinates and both negative controls passed\n");
 return 0;
}

int main(int argc, char **argv)
{
	if(argc==4&&!strcmp(argv[1],"--input-test")){low_init();cpu_init();thunks_init();load_runtime();return test_input_queue(argv[2],argv[3]);}
	if(argc==3&&!strcmp(argv[1],"--cursor-test")){low_init();cpu_init();thunks_init();load_runtime();return test_cursor(argv[2]);}
    if(argc==3&&!strcmp(argv[1],"--host-address")){
        // Only interpret a framework address in this boot's translated shared cache.
        uintptr_t pc=strtoull(argv[2],NULL,0);
        Dl_info info={0};
        if(!dladdr((void*)pc,&info))return 1;
        fprintf(stderr,"%s: %s + %lu (image offset %#lx)\n",info.dli_fname,info.dli_sname?:"?",pc-(uintptr_t)info.dli_saddr,pc-(uintptr_t)info.dli_fbase);
        return 0;
    }
    if(argc==3&&!strcmp(argv[1],"--ral-test")){low_init();cpu_init();thunks_init();load_runtime();return test_ral(argv[2]);}
    if(argc==3&&!strcmp(argv[1],"--volume-test")){extern int test_volume(const char*);low_init();cpu_init();thunks_init();load_runtime();return test_volume(argv[2]);}
	if(argc==2&&!strcmp(argv[1],"--ui-test")){extern int ui_test(void);low_init();cpu_init();thunks_init();load_runtime();return ui_test();}
 if(argc>2&&!strcmp(argv[1],"--movies-test")){extern int movies_test(int,char**);low_init();cpu_init();thunks_init();load_runtime();return movies_test(argc-2,argv+2);}
 int i = 1;
	const char *t0 = NULL, *deps = NULL, *selftest = NULL;
	for (; i < argc && argv[i][0] == '-'; i++) {
		if (!strcmp(argv[i], "-v")) verbose = 1;
		else if (!strcmp(argv[i], "-t")) trace_calls = 1;
		else if (!strcmp(argv[i], "-L") && i + 1 < argc) macho_add_search_dir(argv[++i]);
		else if (!strcmp(argv[i], "--tier0-test") && i + 1 < argc) t0 = argv[++i];
		else if (!strcmp(argv[i], "--deps") && i + 1 < argc) deps = argv[++i];
		else if (!strcmp(argv[i], "--selftest") && i + 1 < argc) selftest = argv[++i];
		else if (!strncmp(argv[i], "-psn_", 5)) break;
		else die("unknown option %s", argv[i]);
	}
	// Finder starts apps with no arguments (older macOS added -psn_...): pick one
	if (i < argc && !strncmp(argv[i], "-psn_", 5)) i++;
	if (i >= argc && !t0 && !deps && !selftest) {
		// Dedicated host is started by the sandbox wrapper with an explicit bundle.
		if (strstr(argv[0],"Mac32.app/Contents/MacOS/mac32")) return 0;
		extern void launcher_main(void);
		launcher_main();	// returns only if nothing was chosen
		return 0;
	}
	low_init();
	cpu_init();
	thunks_init();
	load_runtime();
	if (t0) return tier0_test(t0);
	if (selftest) {
		char *av[1] = { (char *)selftest };
		setup_process(1, av);
		struct image *img = macho_load(selftest);
		int f = (int)gcall(macho_sym(img, "_test_flat"), 1, 5);
		fprintf(stderr, "test_flat(5) = %d (want 6)\n", f);
		int n = (int)gcall(macho_sym(img, "_test_nested"), 1, 5);
		fprintf(stderr, "test_nested(5) = %d (want 13)\n", n);
		int d = (int)gcall(macho_sym(img, "_test_deep"), 1, 3);
		fprintf(stderr, "test_deep(3) = %d (want 104)\n", d);
		struct timespec t0, t1;
		clock_gettime(CLOCK_MONOTONIC, &t0);
		gcall(macho_sym(img, "_test_bench"), 1, 1000000);
		clock_gettime(CLOCK_MONOTONIC, &t1);
		double host_ns = ((t1.tv_sec - t0.tv_sec) * 1e9 + (t1.tv_nsec - t0.tv_nsec)) / 1e6;
		clock_gettime(CLOCK_MONOTONIC, &t0);
		gcall(macho_sym(img, "_test_bench_guest"), 1, 1000000);
		clock_gettime(CLOCK_MONOTONIC, &t1);
		double guest_ns = ((t1.tv_sec - t0.tv_sec) * 1e9 + (t1.tv_nsec - t0.tv_nsec)) / 1e6;
		fprintf(stderr, "guest->host call: %.0f ns each; guest->guest call: %.1f ns each\n", host_ns, guest_ns);
		// address space reuse: 40 GB of big blocks, a churning mixed heap,
		// and 2000 short threads with 8 MB guest stacks each
		for (int k = 0; k < 40000; k++) gfree(gmalloc(1 << 20));
		static g32 keep[1024];
		for (int k = 0; k < 1000000; k++) {
			int j = (int)(arc4random() % 1024);
			gfree(keep[j]);
			uint32_t sz = arc4random() % 4 ? arc4random() % 4096 : arc4random() % (4 << 20);
			keep[j] = gmalloc(sz);
			*(uint8_t *)G2H(keep[j]) = 1;
		}
		for (int k = 0; k < 1024; k++) { gfree(keep[k]); keep[k] = 0; }
		g32 flat = macho_sym(img, "_test_flat");
		for (int k = 0; k < 2000; k++) {
			pthread_t t;
			pthread_create(&t, NULL, churn_thread, (void *)(uintptr_t)flat);
			pthread_join(t, NULL);
		}
		fprintf(stderr, "allocator churn: ok\n");
		int cg = (int)gcall(macho_sym(img, "_test_cg"), 0);
		fprintf(stderr, "CoreGraphics types: %s\n", cg ? "ok" : "WRONG");
		if (!cg) return 1;
		char ex[PATH_MAX];
		snprintf(ex, sizeof ex, "%s", selftest);
		strcpy(strrchr(ex, '/') + 1, "extest.dylib");
		struct image *xi = macho_load(ex);
		int e1 = (int)gcall(macho_sym(xi, "_test_throw_int"), 0);
		int e2 = (int)gcall(macho_sym(xi, "_test_throw_deep"), 0);
		int e3 = (int)gcall(macho_sym(xi, "_test_rethrow"), 0);
		int e4 = (int)gcall(macho_sym(xi, "_test_dynamic_cast"), 0);
		fprintf(stderr, "exceptions: int %d (7), deep %d (42), rethrow %d (5), dynamic_cast %d (1)\n", e1, e2, e3, e4);
		if (!(e1 == 7 && e2 == 42 && e3 == 5 && e4 == 1)) return 1;
		return !(f == 6 && n == 13 && d == 104);
	}
	if (deps) {	// load the tree, report what is missing, run nothing
		char *av[1] = { (char *)deps };
		setup_process(1, av);
		macho_load(deps);
		fprintf(stderr, "[mac32] %d unresolved imports\n", unresolved_count);
		return 0;
	}
	if (i >= argc) die("usage: mac32 [-v] [-t] [-L dir] program-or-App.app [args...]");

	// an .app bundle: run its CFBundleExecutable, look for libraries in its
	// Frameworks folder, and make it the guest's main bundle
	static char exe[PATH_MAX];
	if (bundle_executable(argv[i], exe, sizeof exe)) {
		set_guest_bundle(argv[i]);
		argv[i] = exe;
	}
	char dir[PATH_MAX];
	snprintf(dir, sizeof dir, "%s", argv[i]);
	char *slash = strrchr(dir, '/');
	if (slash) {
		*slash = 0;
		char fw[PATH_MAX + 16];
		snprintf(fw, sizeof fw, "%s/../Frameworks", dir);
		macho_add_search_dir(fw);
		macho_add_search_dir(dir);
	}

	setup_process(argc - i, argv + i);
	struct image *img = macho_load(argv[i]);
	if (!img) die("cannot load %s", argv[i]);
	low_exe_placed(0);	// a position-independent program: nothing is fixed below EXE_ZONE
	g32 entry = macho_entry(img), mainfn = macho_main(img);
	if (!entry && !mainfn) die("%s has no entry point", argv[i]);
	// dyld fills in the crt1 globals an executable defines
	g32 a;
	if ((a = macho_sym(img, "_NXArgc"))) *(int32_t *)G2H(a) = g_argc;
	if ((a = macho_sym(img, "_NXArgv"))) *(g32 *)G2H(a) = g_argv;
	if ((a = macho_sym(img, "_environ"))) *(g32 *)G2H(a) = g_envp;
	if ((a = macho_sym(img, "___progname"))) *(g32 *)G2H(a) = g_progname;
	extern void mac32_early_app(void);	// objc.m
	mac32_early_app();
	macho_run_initializers(img);
	if (mainfn) {		// LC_MAIN: dyld calls main(argc, argv, envp, apple) and exits with its result
		LOG("calling main at %#x\n", mainfn);
		int rc = (int)gcall(mainfn, 4, (uint32_t)g_argc, g_argv, g_envp, g_apple);
		extern void run_guest_atexit(void);
		run_guest_atexit();
		fflush(NULL);
		exit(rc);
	}
	run_entry(entry);
}
