#import <objc/runtime.h>
static OSStatus construct32(EventHandlerCallRef call,EventRef ev,void *ctx){
 if(GetEventKind(ev)==kEventHIObjectDestruct)return noErr;
 HIObjectRef obj=NULL;
 OSStatus err=GetEventParameter(ev,kEventParamHIObjectInstance,typeHIObjectRef,NULL,sizeof obj,NULL,&obj);
 return err?err:SetEventParameter(ev,kEventParamHIObjectInstance,typeVoidPtr,sizeof obj,&obj);
}
static HIObjectRef eventObject32(void){
 static HIObjectClassRef cls;
 CFStringRef name=CFSTR("local.movies.EventHost");
 if(!cls){
  EventTypeSpec events[]={{kEventClassHIObject,kEventHIObjectConstruct},{kEventClassHIObject,kEventHIObjectDestruct}};
  OSStatus e=HIObjectRegisterSubclass(name,NULL,0,construct32,2,events,NULL,&cls);
  if(e){fprintf(stderr,"register HIObject %d\n",e);return NULL;}
 }
 HIObjectRef result=NULL;OSStatus err=HIObjectCreate(name,NULL,&result);
 if(err)fprintf(stderr,"create HIObject %d\n",err);
 return result;
}
static EventTargetRef target32(MoviesHostWindow *w){
 if(!w)return NULL;
 if(!w->target)w->target=eventObject32();
 return w->target?HIObjectGetEventTarget(w->target):NULL;
}
static int theme32(NSWindow *w,int brush,int draw){
 if(!w)return -50;
 w.backgroundColor=NSColor.windowBackgroundColor;
 if(draw)[w.contentView setNeedsDisplay:YES];return 0;
}
static int color32(NSWindow *w,uint16_t *p){
 if(!w||!p)return -50;
 w.backgroundColor=[NSColor colorWithSRGBRed:p[0]/65535.0 green:p[1]/65535.0 blue:p[2]/65535.0 alpha:1];return 0;
}
static int collapse32(NSWindow *w,int on){if(on)[w miniaturize:nil];else [w deminiaturize:nil];return 0;}
static int collapsed32(NSWindow *w){return w.miniaturized;}
static int collapsible32(NSWindow *w){return !!(w.styleMask&NSWindowStyleMaskMiniaturizable);}
static int change32(MoviesHostWindow *w,uint32_t set,uint32_t clear){
 if(!w)return -50;
 w->attrs=(w->attrs|set)&~clear;
 NSUInteger mask=w.styleMask&~(NSWindowStyleMaskClosable|NSWindowStyleMaskResizable|NSWindowStyleMaskMiniaturizable);
 w.styleMask=mask|((w->attrs&1)?NSWindowStyleMaskClosable:0)|((w->attrs&16)?NSWindowStyleMaskResizable:0)|((w->attrs&8)?NSWindowStyleMaskMiniaturizable:0);return 0;
}
static CGFloat top32(void){return NSScreen.screens.firstObject.frame.size.height;}
static NSRect box32(const short *b,CGFloat height){return NSMakeRect(b[1],height-b[2],b[3]-b[1],b[2]-b[0]);}
static void rectOut32(NSRect f,CGFloat h,short *b){b[0]=h-NSMaxY(f);b[1]=NSMinX(f);b[2]=h-NSMinY(f);b[3]=NSMaxX(f);}
static int getBounds32(NSWindow *w,int part,short *b){if(!b||!w)return -50;if(w==surface32){b[0]=b[1]=0;b[2]=w.contentView.bounds.size.height;b[3]=w.contentView.bounds.size.width;return 0;}rectOut32(part==33?[w contentRectForFrameRect:w.frame]:w.frame,top32(),b);return 0;}
static int setBounds32(NSWindow *w,int part,short *b){if(!b||!w)return -50;NSRect f=box32(b,top32());[w setFrame:part==33?[w frameRectForContentRect:f]:f display:YES];return 0;}
static void move32(NSWindow *w,short x,short y,int front){if(movies_target32(w))return;[w setFrameTopLeftPoint:NSMakePoint(x,top32()-y)];if(front)[w orderFront:nil];}
static void resize32(NSWindow *w,short width,short height,int draw){[w setContentSize:NSMakeSize(width,height)];if(draw)[w displayIfNeeded];}
static int position32(NSWindow *w,NSWindow *parent,int method){if(!w)return -50;[w center];return 0;}
static int available32(void *dev,short *r){if(!r)return -50;rectOut32(NSScreen.mainScreen.visibleFrame,top32(),r);return 0;}
static int copyTitle32(NSWindow *w,g32 *out){if(!out||!w)return -50;*out=hobj_wrap([w.title copy]);return 0;}
static int modify32(NSWindow *w,int changed){w.documentEdited=changed;return 0;}
static int limits32(NSWindow *w,float *lo,float *hi){if(lo)w.contentMinSize=NSMakeSize(lo[0],lo[1]);if(hi)w.contentMaxSize=NSMakeSize(hi[0],hi[1]);return 0;}
static int readLimits32(NSWindow *w,float *lo,float *hi){if(lo){lo[0]=w.contentMinSize.width;lo[1]=w.contentMinSize.height;}if(hi){hi[0]=w.contentMaxSize.width;hi[1]=w.contentMaxSize.height;}return 0;}
static int invalid32(NSWindow *w,short *r){if(!w)return -50;if(r)[w.contentView setNeedsDisplayInRect:box32(r,w.contentView.bounds.size.height)];else [w.contentView setNeedsDisplay:YES];return 0;}
static int focus32(NSWindow *w){if(w)[w makeKeyWindow];else [NSApp.keyWindow resignKeyWindow];return 0;}
static NSWindow *front32(void){return NSApp.keyWindow?:NSApp.orderedWindows.firstObject;}
static void release32(NSWindow *w){[w release];}
static int retain32(NSWindow *w){[w retain];return 0;}
static int modal32(NSWindow *w){
 [NSApp finishLaunching];[NSApp activateIgnoringOtherApps:YES];
 [w makeKeyAndOrderFront:nil];LOG("Movies modal: %s\n",w.title.UTF8String);
 [NSApp runModalForWindow:w];return 0;}
static int endModal32(NSWindow *w){if(NSApp.modalWindow!=w)return -50;[NSApp stopModal];return 0;}
static int transition32(NSWindow *w,int effect,int action,void *r){if(action==1)show32(w);else if(action==2)hide32(w);else return -50;return 0;}
#include "controls_batch.inc"
#include "dialog_batch.inc"
static void app_run32(void){[NSApp run];}
static void app_quit32(void){[NSApp stop:nil];}
#include "platform_batch.inc"
#include "layout_batch.inc"
#include "icon_batch.inc"
static int restoreDock32(void){NSApp.applicationIconImage=nil;return 0;}
static int setDock32(CGImageRef image){
 if(!image)return -50;
 NSApp.applicationIconImage=[[[NSImage alloc]initWithCGImage:image size:NSZeroSize]autorelease];return 0;
}
static int editUnicode32(NSWindow *w,short *b,NSString *s,int secure,void *style,g32 *out){return edit32(w,b,s,secure,1,style,out);}
static int areaDevice32(NSWindow *w,int region,g32 *device,short *rect){
 if(!w)return -50;
 screens32();if(!nDisplays32)return -192;
 short b[4];getBounds32(w,region,b);
 CGRect frame=CGRectMake(b[1],b[0],b[3]-b[1],b[2]-b[0]);
 unsigned best=0;CGFloat area=-1;
 for(unsigned i=0;i<nDisplays32;i++){
  CGRect clip=CGRectIntersection(frame,CGDisplayBounds(displays32[i]));
  CGFloat a=CGRectIsNull(clip)?0:clip.size.width*clip.size.height;
  if(a>area){area=a;best=i;}
 }
 if(device)*device=devices32[best];
 if(rect)memcpy(rect,G2H(U32AT(devices32[best])+34),8);
 return 0;
}
static int findWindow32(uint32_t pt,g32 *out){
 if(!out)return 0;*out=0;
 NSPoint p=NSMakePoint((int16_t)(pt>>16),top32()-(int16_t)pt);
 CGRect s=physical_surface32();
 if(!CGRectIsNull(s)){p.x+=s.origin.x;p.y-=s.origin.y;}
 for(NSWindow *w in NSApp.orderedWindows){
  if(![w isKindOfClass:MoviesHostWindow.class]||!w.visible||!NSPointInRect(p,w.frame))continue;
  *out=hobj_wrap(w);return NSPointInRect(p,[w contentRectForFrameRect:w.frame])?3:4;
 }
 return 0;
}
// Carbon uses unsigned long IDs on the host. Write only the guest word.
static g32 guestTid(ThreadID tid){return tid<16?(g32)tid:hobj_wrap((void*)tid);}
static ThreadID hostTid(g32 tid){return tid<16?tid:(ThreadID)hobj_unwrap(tid);}
static int yieldTask32(g32 tid){return YieldToThread(hostTid(tid));}
static int changeTask32(g32 tid,unsigned state,g32 next){return SetThreadStateEndCritical(hostTid(tid),state,hostTid(next));}
extern g32 carbon_call32(g32,g32,uint32_t);
typedef struct {g32 fn,arg,bytes;uint32_t *result;} MoviesTask;
static void *moviesEntry(void *data){
 MoviesTask t=*(MoviesTask*)data;free(data);
 g32 val=carbon_call32(t.fn,t.arg,t.bytes);
 if(t.result)*t.result=val;
 return (void*)(uintptr_t)val;
}
static int newThread32(unsigned style,g32 fn,g32 arg,unsigned bytes,unsigned flags,uint32_t *result,uint32_t *out){
 if(!fn||!out||bytes>128u*1024*1024)return -50;
 MoviesTask *task=malloc(sizeof(*task));if(!task)return -108;
 *task=(MoviesTask){fn,arg,MAX(bytes,4u<<20),result};
 ThreadID tid=0;
 OSErr e=NewThread(style,moviesEntry,task,MAX(bytes,512u<<10),flags,NULL,&tid);
 if(e)free(task);else *out=guestTid(tid);
 return e;
}
static void moviesEnd(ThreadID tid,void *data){
 MoviesTask t=*(MoviesTask*)data;free(data);
 gcall(t.fn,2,guestTid(tid),t.arg);
}
static int terminator32(unsigned tid,g32 fn,g32 arg){
 MoviesTask *task=fn?calloc(1,sizeof(*task)):NULL;
 if(fn&&!task)return -108;
 if(task){task->fn=fn;task->arg=arg;}
 OSErr e=SetThreadTerminator(hostTid(tid),fn?moviesEnd:NULL,task);
 if(e)free(task);
 return e;
}
static int taskState32(g32 ref,unsigned tid,ThreadState *state){return GetThreadStateGivenTaskRef(hobj_unwrap(ref),hostTid(tid),state);}
static int ready32(g32 ref,unsigned tid){return SetThreadReadyGivenTaskRef(hobj_unwrap(ref),hostTid(tid));}
static int currentThread32(uint32_t *out){
 if(!out)return -50;
 ThreadID tid=0;OSErr e=GetCurrentThread(&tid);
 if(!e)*out=guestTid(tid);
 return e;
}
static int stackSize32(unsigned style,int32_t *out){
 if(!out)return -50;
 Size size=0;OSErr e=GetDefaultThreadStackSize(style,&size);
 if(!e)*out=(int32_t)MIN(INT32_MAX,size);
 return e;
}
static int beginModalState32(NSWindow *w){
 if(!w)return -50;
 NSModalSession s=[NSApp beginModalSessionForWindow:w];
 if(!s)return -108;
 objc_setAssociatedObject(w,@selector(beginModalSessionForWindow:),[NSValue valueWithPointer:s],OBJC_ASSOCIATION_RETAIN_NONATOMIC);return 0;
}
static int endModalState32(NSWindow *w){
 NSModalSession s=[objc_getAssociatedObject(w,@selector(beginModalSessionForWindow:)) pointerValue];
 if(!s)return -50;[NSApp endModalSession:s];objc_setAssociatedObject(w,@selector(beginModalSessionForWindow:),nil,OBJC_ASSOCIATION_RETAIN_NONATOMIC);return 0;
}
static g32 mpAlloc32(uint32_t n,unsigned power,uint32_t options){
 power&=255;if(power==254)power=12;else if(power==255)power=6;
 if(power>16||n>INT32_MAX)return 0;
 g32 p=gmemalign(1u<<MAX(4u,power),n?n:1);
 if(p&&(options&1))memset(G2H(p),0,n);
 return p;
}
// Two-byte packed QHdr contains signed flags, head (+2) and tail (+6).
static pthread_mutex_t queueLock32=PTHREAD_MUTEX_INITIALIZER;
static void enqueue32(g32 elem,uint8_t *header){
 if(!elem||!header)return;
 pthread_mutex_lock(&queueLock32);
 g32 tail;memcpy(&tail,header+6,4);U32AT(elem)=0;
 if(tail)U32AT(tail)=elem;else memcpy(header+2,&elem,4);
 memcpy(header+6,&elem,4);
 pthread_mutex_unlock(&queueLock32);
}
static int dequeue32(g32 elem,uint8_t *header){
 if(!elem||!header)return -1;
 pthread_mutex_lock(&queueLock32);
 g32 curr,prev=0;memcpy(&curr,header+2,4);
 while(curr&&curr!=elem){prev=curr;curr=U32AT(curr);}
 if(curr){
  g32 next=U32AT(curr);
  if(prev)U32AT(prev)=next;else memcpy(header+2,&next,4);
  if(!next)memcpy(header+6,&prev,4);
 }
 pthread_mutex_unlock(&queueLock32);return curr?0:-1;
}
static g32 portMap32(g32 port){struct port *p=port_of(port);if(!p)return 0;port_fit(p);return port+P_PIXMAP;}
static g32 portRegion32(g32 port,g32 reg){
 struct port *p=port_of(port);g32 box=rgn_box(reg);if(!p||!box)return 0;
 port_fit(p);put_rect(box,0,0,p->h,p->w);return reg;
}
static void behind32(NSWindow *w,NSWindow *behind){[w orderWindow:NSWindowBelow relativeTo:behind?behind.windowNumber:0];}
static int rectangular32(g32 r){return r&&U32AT(r)&&U16AT(U32AT(r))==10;}
static void copyRegion32(g32 src,g32 dst){
 g32 a=rgn_box(src),b=rgn_box(dst);if(a&&b)memmove(G2H(b),G2H(a),8);
}
static void offsetRegion32(g32 r,int dx,int dy){
 g32 b=rgn_box(r);if(!b||rect_empty(b))return;
 for(int i=0;i<8;i+=4){U16AT(b+i)+=(short)dy;U16AT(b+i+2)+=(short)dx;}
}
static int pointRegion32(uint32_t pt,g32 r){
 g32 b=rgn_box(r);int y=(short)pt,x=(short)(pt>>16);
 return b&&x>=S16(b+2)&&x<S16(b+6)&&y>=S16(b)&&y<S16(b+4);
}
static void sectRegion32(g32 a,g32 b,g32 dst){
 g32 x=rgn_box(a),y=rgn_box(b),z=rgn_box(dst);if(!x||!y||!z)return;
 put_rect(z,MAX(S16(x),S16(y)),MAX(S16(x+2),S16(y+2)),MIN(S16(x+4),S16(y+4)),MIN(S16(x+6),S16(y+6)));
 if(rect_empty(z))put_rect(z,0,0,0,0);
}
static void fillRegion32(g32 r){if(rgn_box(r))paint32(G2H(rgn_box(r)));}
static void eraseRegion32(g32 r){if(rgn_box(r))erase32(G2H(rgn_box(r)));}
static void world32(g32 port,g32 device){setPort32(port);}
static void getWorld32(g32 *port,g32 *device){getPort32(port);if(device)*device=first32();}
static g32 mapWorld32(g32 port){return port?port+P_MASTER:0;}
#include "movie_pixels.inc"
#include "movie_events.inc"
static struct hfn batchUI[]={
 G("_IsShowContextualMenuEvent",context_click32,"i:o"),
 G("_QTNewGWorld",world_owned,"i:pupuuu"),G("_NewGWorldFromPtr",world_borrowed,"i:pupuuuui"),
 G("_LockPixels",world_lock,"b:u"),G("_GetPixBounds",world_bounds,"p:up"),
 G("_DisposeGWorld",world_dispose,"v:u"),G("_CopyBits",movie_bits,"v:uuppiu"),G("_BackColor",background_index32,"v:i"),
 G("_IsRegionRectangular",rectangular32,"b:u"),G("_CopyRgn",copyRegion32,"v:uu"),
 G("_OffsetRgn",offsetRegion32,"v:uii"),G("_PtInRgn",pointRegion32,"b:uu"),G("_SectRgn",sectRegion32,"v:uuu"),
 G("_PaintRgn",fillRegion32,"v:u"),G("_EraseRgn",eraseRegion32,"v:u"),
 G("_GetGWorld",getWorld32,"v:pp"),G("_SetGWorld",world32,"v:uu"),G("_GetGWorldPixMap",mapWorld32,"u:u"),
 G("_Enqueue",enqueue32,"v:up"),G("_Dequeue",dequeue32,"i:up"),
 G("_GetPortVisibleRegion",portRegion32,"u:uu"),G("_GetPortBitMapForCopyBits",portMap32,"u:u"),
 G("_CreateCGContextForPort",beginCG32,"i:up"),G("_SendBehind",behind32,"v:oo"),
 G("_DisableScreenUpdates",NSDisableScreenUpdates,"v:"),G("_EnableScreenUpdates",NSEnableScreenUpdates,"v:"),
 G("__MPIsFullyInitialized",_MPIsFullyInitialized,"b:"),
 G("_MPAllocateAligned",mpAlloc32,"u:uuu"),G("_MPFree",gfree,"v:u"),
 G("_NewThread",newThread32,"i:uuuuupp"),G("_SetThreadTerminator",terminator32,"i:uuu"),
 G("_GetThreadStateGivenTaskRef",taskState32,"i:uup"),G("_SetThreadReadyGivenTaskRef",ready32,"i:uu"),
 G("_SetThreadStateEndCritical",changeTask32,"i:uuu"),
 G("_GetCurrentThread",currentThread32,"i:p"),G("_GetDefaultThreadStackSize",stackSize32,"i:up"),
 G("_ThreadBeginCritical",ThreadBeginCritical,"i:"),G("_ThreadEndCritical",ThreadEndCritical,"i:"),
 G("_YieldToAnyThread",YieldToAnyThread,"i:"),G("_YieldToThread",yieldTask32,"i:u"),
 G("_BeginAppModalStateForWindow",beginModalState32,"i:o"),G("_EndAppModalStateForWindow",endModalState32,"i:o"),
 G("_CreateCustomWindow",custom32,"i:puupp"),G("_GetWindowGreatestAreaDevice",areaDevice32,"i:oipp"),
 G("_FindWindow",findWindow32,"i:up"),
 G("_RestoreApplicationDockTileImage",restoreDock32,"i:"),G("_SetApplicationDockTileImage",setDock32,"i:o"),
 G("_CreateEditUnicodeTextControl",editUnicode32,"i:opoBpp"),
 G("_ReadIconFromFSRef",readFamily32,"i:pp"),G("_IconRefToIconFamily",family32,"i:oup"),G("_GetIconFamilyData",familyData32,"i:pup"),
 G("_GetIconRefFromFileInfo",infoIcon32,"i:pupupupp"),
 G("_GetIconRefFromFile",iconFile32,"i:ppp"),G("_GetIconRef",iconKind32,"i:iuup"),G("_AcquireIconRef",acquireIcon32,"i:o"),
 G("_ReleaseIconRef",releaseIcon32,"i:o"),G("_PlotIconRef",iconPlot32,"i:piiuo"),
 G("_GetEventRetainCount",GetEventRetainCount,"u:o"),
 G("_GetBestControlRect",best32,"i:opp"),
 G("_HIViewSetNeedsDisplayInRegion",redrawRegion32,"i:ouB"),
 G("_HiliteControl",highlight32,"v:oi"),
 G("_SetMenuItemProperty",mput32,"i:ouuuup"),
 G("_GetMenuItemProperty",mget32,"i:ouuuupp"),
 G("_GetMenuItemPropertySize",msize32,"i:ouuup"),
 G("_RemoveMenuItemProperty",mremove32,"i:ouuu"),
 G("_EnableMenuCommand",enableCmd32,"i:ou"),
 G("_DisableMenuCommand",disableCmd32,"i:ou"),
 G("_ShowSheetWindow",sheet32,"i:oo"),
 G("_HideSheetWindow",unsheet32,"i:o"),
 G("_GetNextWindow",nextWindow32,"o:o"),
 G("_GetFrontWindowOfClass",classWindow32,"o:uB"),
 G("_RGBForeColor",rgbfg32,"v:p"),
 G("_RGBBackColor",rgbbg32,"v:p"),
 G("_GetForeColor",readfg32,"v:p"),
 G("_GetBackColor",readbg32,"v:p"),
 G("_ForeColor",fore32,"v:i"),
 G("_GetQDGlobalsBlack",black32,"p:p"),G("_GetQDGlobalsWhite",white32,"p:p"),
 G("_GetQDGlobalsGray",gray32,"p:p"),G("_GetQDGlobalsDarkGray",dark32,"p:p"),G("_GetQDGlobalsLightGray",light32,"p:p"),
 G("_PenPat",setPen32,"v:p"),G("_BackPat",setBack32,"v:p"),
 G("_PaintRect",paint32,"v:p"),
 G("_EraseRect",erase32,"v:p"),
 G("_QDBeginCGContext",beginCG32,"i:up"),
 G("_QDEndCGContext",endCG32,"i:up"),
 G("_GetMainDevice",first32,"u:"),G("_GetDeviceList",first32,"u:"),G("_GetNextDevice",nextDevice32,"u:u"),
 G("_DMGetFirstScreenDevice",firstScreen32,"u:B"),G("_DMGetNextScreenDevice",nextScreen32,"u:uB"),
 G("_DMGetDisplayIDByGDevice",deviceID32,"i:upB"),G("_DMGetGDeviceByDisplayID",byID32,"i:upB"),G("_TestDeviceAttribute",testAttr32,"b:ui"),
 G("_CreateStandardAlert",alertCreate32,"i:ioopp"),G("_RunStandardAlert",alertRun32,"i:opp"),G("_StandardAlert",alert32,"i:ipppp"),
 G("_TECCreateConverter",TECCreateConverter,"i:Ouu"),G("_TECConvertText",TECConvertText,"i:opuWpuW"),
 G("_FSWriteFork",FSWriteFork,"i:iulupW"),G("_FSSetForkSize",FSSetForkSize,"i:iil"),G("_FSCreateFileUnicode",createFile32,"i:pupuppp"),
 G("_CFBundleOpenBundleResourceMap",CFBundleOpenBundleResourceMap,"i:o"),
 G("_SetAutomaticControlDragTrackingEnabledForWindow",drag32,"i:oB"),
 G("_SetControlData",ctlData32,"i:oiuup"),
 G("_GetControlData",ctlRead32,"i:oiuupp"),
 G("_GetControlDataSize",ctlSize32,"i:oiup"),
 G("_CreateChasingArrowsControl",arrows32,"i:opp"),
 G("_CreateCheckGroupBoxControl",checkGroup32,"i:opoiBBp"),
 G("_CreatePushButtonWithIconControl",iconButton32,"i:opopip"),
 G("_CreateTabsControl",tabs32,"i:opiiupp"),
 G("_CreateNewMenu",menuCreate32,"i:iup"),
 G("_InsertMenuItemTextWithCFString",insertItem32,"i:oouuu"),
 G("_DeleteMenuItems",deleteItems32,"i:ouu"),
 G("_CopyMenuItemTextAsCFString",copyMenuText32,"i:oup"),
 G("_DisposeMenu",menuDispose32,"v:o"),
 G("_EnableMenuItem",menuOn32,"v:oi"),
 G("_DisableMenuItem",menuOff32,"v:oi"),
 G("_GetMBarHeight",barHeight32,"i:"),
 G("_InsetRect",inset32,"v:pii"),
 G("_OffsetRect",offset32,"v:pii"),
 G("_UnionRect",union32,"v:ppp"),
 G("_EmptyRect",empty32,"b:p"),
 G("_MapRect",mapRect32,"v:ppp"),
 G("_GetThemeTextDimensions",dimensions32,"i:oiuBpp"),
 G("_GetDateTime",date32,"v:p"),
 G("_SetThemeWindowBackground",theme32,"i:oiB"),G("_SetWindowContentColor",color32,"i:op"),G("_CopyWindowTitleAsCFString",copyTitle32,"i:op"),
 G("_ChangeWindowAttributes",change32,"i:ouu"),G("_GetWindowBounds",getBounds32,"i:oip"),G("_SetWindowBounds",setBounds32,"i:oip"),
 G("_MoveWindow",move32,"v:oiiB"),G("_SizeWindow",resize32,"v:oiiB"),G("_RepositionWindow",position32,"i:ooi"),
 G("_GetAvailableWindowPositioningBounds",available32,"i:pp"),G("_CollapseWindow",collapse32,"i:oB"),G("_IsWindowCollapsed",collapsed32,"b:o"),
 G("_IsWindowCollapsable",collapsible32,"b:o"),G("_SetWindowModified",modify32,"i:oB"),G("_SetWindowResizeLimits",limits32,"i:opp"),
 G("_GetWindowResizeLimits",readLimits32,"i:opp"),G("_FrontWindow",front32,"o:"),G("_ActiveNonFloatingWindow",front32,"o:"),
 G("_InvalWindowRect",invalid32,"i:op"),G("_SetUserFocusWindow",focus32,"i:o"),G("_RetainWindow",retain32,"i:o"),G("_ReleaseWindow",release32,"v:o"),
 G("_RunAppModalLoopForWindow",modal32,"i:o"),G("_QuitAppModalLoopForWindow",endModal32,"i:o"),G("_TransitionWindow",transition32,"i:oiip"),
 G("_BringToFront",show32,"v:o"),G("_ReceiveNextEvent",ReceiveNextEvent,"i:updBO"),G("_GetEventDispatcherTarget",GetEventDispatcherTarget,"o:"),
 G("_SendEventToEventTarget",dispatch_input32,"i:oo"),G("_ReleaseEvent",ReleaseEvent,"v:o"),G("_RetainEvent",RetainEvent,"o:o"),
 G("_AddEventTypesToHandler",AddEventTypesToHandler,"i:oup"),G("_RemoveEventTypesFromHandler",RemoveEventTypesFromHandler,"i:oup"),
 G("_CreateEvent",CreateEvent,"i:ouuduO"),G("_SetEventTime",SetEventTime,"i:od"),
 G("_RunApplicationEventLoop",app_run32,"v:"),G("_QuitApplicationEventLoop",app_quit32,"v:"),
 G("_RunCurrentEventLoop",RunCurrentEventLoop,"i:d"),G("_SetEventLoopTimerNextFireTime",SetEventLoopTimerNextFireTime,"i:od"),
 G("_HIObjectGetEventTarget",HIObjectGetEventTarget,"o:o"),G("_HIObjectCopyClassID",HIObjectCopyClassID,"o:o"),G("_HIObjectCreate",HIObjectCreate,"i:ooO"),
 G("_CreatePushButtonControl",button32,"i:opop"),
 G("_CreateCheckBoxControl",checkbox32,"i:opoiBp"),
 G("_CreateStaticTextControl",text32,"i:opopp"),
 G("_CreateEditTextControl",edit32,"i:opoBBpp"),
 G("_CreateGroupBoxControl",group32,"i:opoBp"),
 G("_CreateSeparatorControl",sep32,"i:opp"),
 G("_CreateUserPaneControl",pane32,"i:opup"),
 G("_CreateProgressBarControl",progress32,"i:opiiiBp"),
 G("_CreateSliderControl",slider32,"i:opiiiiiBup"),
 G("_CreatePopupButtonControl",popup32,"i:opoiBiiup"),
 G("_CreateImageWellControl",image32,"i:oppp"),
 G("_SetControlTitleWithCFString",label32,"i:oo"),
 G("_SetControl32BitValue",setValue32,"v:oi"),
 G("_SetControlValue",setValue32,"v:oi"),
 G("_GetControl32BitValue",getValue32,"i:o"),
 G("_SetControl32BitMaximum",max32,"v:oi"),
 G("_SetControl32BitMinimum",min32,"v:oi"),
 G("_GetControl32BitMaximum",upper32,"i:o"),
 G("_GetControl32BitMinimum",lower32,"i:o"),
 G("_SetControlCommandID",cmd32,"i:ou"),
 G("_SetControlProperty",setProp32,"i:ouuup"),
 G("_GetControlProperty",prop32,"i:ouuupp"),
 G("_RemoveControlProperty",unprop32,"i:ouu"),
 G("_GetControlEventTarget",controlTarget32,"o:o"),
 G("_SetControlVisibility",visibility32,"i:oBB"),
 G("_ActivateControl",enable32,"i:o"),
 G("_DeactivateControl",disable32,"i:o"),
 G("_IsControlActive",enabled32,"b:o"),
 G("_IsControlVisible",viewVisible32,"b:o"),
 G("_HIViewIsVisible",viewVisible32,"b:o"),
 G("_HIViewSetVisible",viewShow32,"i:oB"),
 G("_HIViewSetNeedsDisplay",redraw32,"i:oB"),
 G("_HIViewGetBounds",vBounds32,"i:op"),
 G("_HIViewGetFrame",frame32,"i:op"),
 G("_HIViewSetFrame",setFrame32,"i:op"),
 G("_HIViewGetWindow",win32,"o:o"),
 G("_GetControlBounds",bounds32,"p:op"),
 G("_SetControlBounds",setRect32,"v:op"),
 G("_EmbedControl",embed32,"i:oo"),
 G("_CountSubControls",count32,"i:op"),
 G("_GetIndexedSubControl",sub32,"i:oup"),
 G("_GetSuperControl",super32,"i:op"),
 G("_SetKeyboardFocus",keyboard32,"i:ooi"),
 G("_UpdateControls",update32,"v:op"),
};
static OSStatus probe32(EventHandlerCallRef call,EventRef event,void *data){(*(int*)data)++;return 0;}
#define VERIFY32(c) do{if(!(c)){fprintf(stderr,"FAILED %s line %d\n",#c,__LINE__);return 1;}}while(0)
int ui_test(void){
 @autoreleasepool{
 [NSApplication sharedApplication];
 if(getenv("MOVIES_TEST_TEMP")){
  NSString *tmp=hobj_unwrap(gcall(host_lookup("_NSTemporaryDirectory"),0));
  VERIFY32([tmp isEqualToString:[NSString stringWithUTF8String:getenv("MOVIES_TEST_TEMP")]]);
  puts("Guest isolated temporary directory passed");
 }
 g32 check=gcalloc(1,32);
 memcpy(G2H(check),"Movie!",6);
 gcall(host_lookup("_UppercaseText"),3,check,5,0);
 VERIFY32(!memcmp(G2H(check),"MOVIE!",6));
 VERIFY32(!gcall(host_lookup("_PtrToHand"),3,check,check+8,6));
 VERIFY32(!memcmp(G2H(U32AT(U32AT(check+8))),"MOVIE!",6));
 gcall(host_lookup("_DisposeHandle"),1,U32AT(check+8));
 int16_t edges[4]={10,20,30,40};memcpy(G2H(check),edges,8);
 VERIFY32(gcall(host_lookup("_PtInRect"),2,20u<<16|10,check)&&!gcall(host_lookup("_PtInRect"),2,40u<<16|10,check));
 VERIFY32(!gcall(host_lookup("_KLGetCurrentKeyboardLayout"),1,check));
 VERIFY32(!gcall(host_lookup("_KLGetKeyboardLayoutProperty"),3,U32AT(check),7,check+4)&&U32AT(check+4)==2);
 VERIFY32(!gcall(host_lookup("_KLGetKeyboardLayoutProperty"),3,U32AT(check),1,check+4)&&U32AT(check+4));
 VERIFY32(!gcall(host_lookup("_UCKeyTranslate"),10,U32AT(check+4),49,0,0,LMGetKbdType(),0,check+12,2,check+16,check+20));
 VERIFY32(U32AT(check+16)==1&&U16AT(check+20)==32);
 VERIFY32((gcall(host_lookup("_KeyTranslate"),3,0,49,check+12)&255)==32);
 VERIFY32(gcall(host_lookup("_Button"),0)<=1);
 VERIFY32((int32_t)gcall(host_lookup("_CloseConnection"),1,check+12)==cfragConnectionIDErr);
 VERIFY32((int32_t)gcall(host_lookup("_PMSelectorCount"),0)>=0);
 gfree(check);
 puts("Guest space key, Roman text, mouse, hit testing, handles and unavailable CFM passed");
 g32 pattern=gcalloc(1,8);
 VERIFY32(gcall(host_lookup("_GetQDGlobalsDarkGray"),1,pattern)==pattern&&U32AT(pattern)==0xdd77dd77u);
 gfree(pattern);
 g32 msg=host_lookup("_objc_msgSend");
 NSMutableData *blob=[NSMutableData dataWithLength:65536];
 memset(blob.mutableBytes,0x42,blob.length);
 NSData *shortSample=[NSData dataWithBytes:"abcdefgh" length:8];
 NSString *desc=hobj_unwrap(gcall(msg,2,hobj_wrap(shortSample),gstrdup("description")));
 printf("Guest data description: %s\n",desc.UTF8String);
 VERIFY32([desc isEqualToString:@"<61626364 65666768>"]);
 g32 blobID=hobj_wrap(blob);
 g32 bp=gcall(msg,2,blobID,gstrdup("bytes"));
 VERIFY32(bp&&*(uint8_t*)G2H(bp)==0x42&&((uint8_t*)G2H(bp))[65535]==0x42);
 g32 wp=gcall(msg,2,blobID,gstrdup("mutableBytes"));
 VERIFY32(wp&&*(uint8_t*)G2H(wp)==0x42);
 ((uint8_t*)G2H(wp))[65535]=0x31;
 g32 readback=gcalloc(1,65536);
 gcall(msg,4,blobID,gstrdup("getBytes:length:"),readback,65536);
 VERIFY32(((uint8_t*)G2H(readback))[65535]==0x31);
 gfree(readback);puts("Guest data buffer read and write passed");
 g32 sample=gstrdup("abc"),digest=gcalloc(1,20);
 const unsigned char expected[]={0xa9,0x99,0x3e,0x36,0x47,0x06,0x81,0x6a,0xba,0x3e,0x25,0x71,0x78,0x50,0xc2,0x6c,0x9c,0xd0,0xd8,0x9d};
 VERIFY32(gcall(host_lookup("_SHA1"),3,sample,3,digest)==digest&&!memcmp(G2H(digest),expected,20));
 gfree(sample);gfree(digest);puts("Guest SHA1 standard sample passed");
 g32 rect=gcalloc(1,8),out=gcalloc(1,4);short b[]={100,100,580,780};memcpy(G2H(rect),b,8);
 if(getenv("MOVIES_TEXT_IO")){
  g32 lang=gstrdup("data\\text\\EN-UK\\macstringdatabase.lhts"),mode=gstrdup("r");
  g32 stream=gcall(host_lookup("!__ZN7MacDoze13macdoze_fopenEPKcS1_b"),3,lang,mode,0);
  VERIFY32(stream&&gcall(host_lookup("_fread"),4,out,1,4,stream)==4&&U32AT(out)==0x5300fffe);
  g32 savepos=gcalloc(1,16);
  VERIFY32(!(int)gcall(host_lookup("_fgetpos"),2,stream,savepos)&&U32AT(savepos)==4);
  VERIFY32(gcall(host_lookup("_fread"),4,out,1,4,stream)==4);
  g32 again=U32AT(out);
  VERIFY32(!(int)gcall(host_lookup("_fsetpos"),2,stream,savepos)&&gcall(host_lookup("_fread"),4,out,1,4,stream)==4&&U32AT(out)==again);
  gfree(savepos);
  g32 timebuf=gcalloc(1,64);int64_t epoch=2082844800LL;
  memcpy(G2H(timebuf),&epoch,8);U32AT(timebuf+36)=0x1234abcd;
  gcall(host_lookup("_LongSecondsToDate"),2,timebuf,timebuf+8);
  short *parts=G2H(timebuf+8);
  VERIFY32(parts[1]==1970&&parts[2]==1&&parts[3]==1&&parts[7]==5&&U32AT(timebuf+36)==0x1234abcd);
  UTCDateTime date;VERIFY32(!UCConvertCFAbsoluteTimeToUTCDateTime(0,&date));memcpy(G2H(timebuf),&date,8);
  VERIFY32(!(int)gcall(host_lookup("_ConvertUTCToLocalDateTime"),2,timebuf,timebuf+8));
  CFAbsoluteTime local;VERIFY32(!UCConvertUTCDateTimeToCFAbsoluteTime(G2H(timebuf+8),&local));
  VERIFY32(local==[NSTimeZone.systemTimeZone secondsFromGMTForDate:[NSDate dateWithTimeIntervalSinceReferenceDate:0]]);
  for(int i=0;i<3;i++){U32AT(timebuf+i*8)=timebuf+(i+1)%3*8;U32AT(timebuf+i*8+4)=timebuf+(i+2)%3*8;}
  gcall(host_lookup("__ZNSt15_List_node_base7reverseEv"),1,timebuf);
  for(int i=0;i<3;i++)VERIFY32(U32AT(timebuf+i*8)==timebuf+(i+2)%3*8&&U32AT(timebuf+i*8+4)==timebuf+(i+1)%3*8);
  gfree(timebuf);fprintf(stderr,"Profile32 timestamps, asset positions and list order passed\n");
  gcall(host_lookup("_fclose"),1,stream);gfree(lang);gfree(mode);
  FSRef dir;FSCatalogInfo meta;
  VERIFY32(!FSPathMakeRef((UInt8*)"/Volumes/MoviesData/data/pak",&dir,NULL)&&!FSGetCatalogInfo(&dir,kFSCatInfoVolume|kFSCatInfoNodeID,&meta,NULL,NULL,NULL));
  g32 pb=gcalloc(1,112),pn=gcalloc(1,256);U32AT(pb+18)=pn;
  BOOL found=NO;
  for(int i=1;i<96;i++){
   U16AT(pb+22)=meta.volume;U16AT(pb+28)=i;U32AT(pb+48)=meta.nodeID;
   if((int)gcall(host_lookup("_PBGetCatInfoSync"),1,pb))break;
   if([pasText32(G2H(pn)) isEqualToString:@"TEX_ALL0000.pak"]){found=U32AT(pb+54)>100000000&&U32AT(pb+100)==meta.nodeID;break;}
  }
  memcpy(G2H(pb),&dir,sizeof dir);
  VERIFY32(!gcall(host_lookup("_LSCopyItemInfoForRef"),3,pb,4,pn)&&(U32AT(pn)&8)&&!(U32AT(pn)&64));
  VERIFY32(found);gfree(pb);gfree(pn);
  puts("Mounted language database and texture archive enumeration passed");
 }
 VERIFY32(gcall(host_lookup("__MPIsFullyInitialized"),0));
 g32 memTest=gcall(host_lookup("_MPAllocateAligned"),3,256,5,1);
 VERIFY32(memTest&&!(memTest&31)&&!U32AT(memTest+252));
 gcall(host_lookup("_MPFree"),1,memTest);
 g32 ra=rgn_new(),rb=rgn_new();
 put_rect(rgn_box(ra),0,0,10,20);
 gcall(host_lookup("_CopyRgn"),2,ra,rb);gcall(host_lookup("_OffsetRgn"),3,rb,10,2);
 gcall(host_lookup("_SectRgn"),3,ra,rb,ra);
 VERIFY32(gcall(host_lookup("_IsRegionRectangular"),1,ra)&&gcall(host_lookup("_PtInRgn"),2,(11<<16)|3,ra)&&!gcall(host_lookup("_PtInRgn"),2,(9<<16)|3,ra));
 gcall(host_lookup("_DisposeRgn"),1,ra);gcall(host_lookup("_DisposeRgn"),1,rb);
 g32 queue=gcalloc(1,32),one=queue+12,two=queue+20;
 gcall(host_lookup("_Enqueue"),2,one,queue);gcall(host_lookup("_Enqueue"),2,two,queue);
 VERIFY32(U32AT(queue+2)==one&&U32AT(queue+6)==two&&U32AT(one)==two);
 VERIFY32(!gcall(host_lookup("_Dequeue"),2,two,queue)&&U32AT(queue+6)==one&&!U32AT(one));
 VERIFY32(!gcall(host_lookup("_Dequeue"),2,one,queue)&&!U32AT(queue+2)&&!U32AT(queue+6));
 U32AT(queue)=0x12340000;
 VERIFY32(gcall(host_lookup("_OTCompareAndSwap8"),3,0,1,queue)&&U32AT(queue)==0x12340001);
 VERIFY32(!gcall(host_lookup("_OTCompareAndSwap8"),3,0,2,queue)&&U32AT(queue)==0x12340001);
 VERIFY32(gcall(host_lookup("_OTCompareAndSwap32"),3,0x12340001,0,queue)&&!U32AT(queue));
 VERIFY32(!gcall(host_lookup("_OTAtomicSetBit"),2,queue,0)&&U32AT(queue)==1);
 VERIFY32(gcall(host_lookup("_OTAtomicTestBit"),2,queue,0)&&gcall(host_lookup("_OTAtomicClearBit"),2,queue,0)&&!U32AT(queue));
 gfree(queue);
 VERIFY32((int32_t)gcall(host_lookup("_FreeMem"),0)>0);
 g32 threadTest=gcalloc(1,8);U32AT(threadTest+4)=0xface1234;
 VERIFY32(!gcall(host_lookup("_GetCurrentThread"),1,threadTest)&&U32AT(threadTest)&&U32AT(threadTest+4)==0xface1234);
 VERIFY32(!gcall(host_lookup("_ThreadBeginCritical"),0));
 VERIFY32(!gcall(host_lookup("_ThreadEndCritical"),0));
 printf("Guest Carbon thread %u, paired critical section passed\n",U32AT(threadTest));gfree(threadTest);
 g32 taskTest=gcalloc(1,32);strcpy(G2H(taskTest+8),"Movies");
 VERIFY32(!gcall(host_lookup("_NewThread"),7,1,host_lookup("_strlen"),taskTest+8,0,0,taskTest+4,taskTest));
 int yieldResult=(int)gcall(host_lookup("_YieldToThread"),1,U32AT(taskTest));
 fprintf(stderr,"yield %d result %u\n",yieldResult,U32AT(taskTest+4));VERIFY32(!yieldResult&&U32AT(taskTest+4)==6);
 gfree(taskTest);
 g32 spec32=gcalloc(1,8);
 VERIFY32(!gcall(host_lookup("_CreateCustomWindow"),5,spec32,13,0,rect,out));
 g32 customID=U32AT(out);MoviesHostWindow *cw=hobj_unwrap(customID);
 VERIFY32(cw.styleMask==NSWindowStyleMaskBorderless&&cw.canBecomeKeyWindow&&cw.contentView.bounds.size.width==680);
 VERIFY32(!gcall(host_lookup("_GetWindowGreatestAreaDevice"),4,customID,33,out,0)&&U32AT(out));
 gcall(host_lookup("_DisposeWindow"),1,customID);
 VERIFY32(!gcall(host_lookup("_CreateCustomWindow"),5,spec32,13,0,spec32,out));
 customID=U32AT(out);
 VERIFY32(customID&&!gcall(host_lookup("_SetWindowBounds"),3,customID,33,rect));
 VERIFY32(!gcall(host_lookup("_GetWindowBounds"),3,customID,33,spec32)&&!memcmp(G2H(spec32),b,8));
 g32 glPort=gcall(host_lookup("_GetWindowPort"),1,customID);
 int testFormat[]={5,4,8,8,9,8,10,8,11,8,72,12,24,0};
 g32 rgb=gcalloc(1,sizeof testFormat);memcpy(G2H(rgb),testFormat,sizeof testFormat);
 g32 realistic=gcall(host_lookup("_aglChoosePixelFormat"),3,0,0,rgb);
 fprintf(stderr,"Studio32 RGB render format returned %x\n",realistic);
 VERIFY32(realistic);gfree(rgb);
 g32 format=gcalloc(4,4);U32AT(format)=5;U32AT(format+4)=73;U32AT(format+8)=72;
 g32 fmt=gcall(host_lookup("_aglChoosePixelFormat"),3,0,0,format);
 g32 ct=gcall(host_lookup("_aglCreateContext"),2,fmt,0);
 VERIFY32(fmt&&ct&&gcall(host_lookup("_aglSetDrawable"),2,ct,glPort));
 VERIFY32(gcall(host_lookup("_aglGetDrawable"),1,ct)==glPort&&gcall(host_lookup("_aglSetCurrentContext"),1,ct));
 GLint backing[2]={0};
 CGLContextObj cur=CGLGetCurrentContext();
 VERIFY32(cur&&!CGLGetParameter(cur,kCGLCPSurfaceBackingSize,backing));
 NSView *surface=moviePortView(glPort);
 VERIFY32(surface&&backing[0]==(int)surface.bounds.size.width&&backing[1]==(int)surface.bounds.size.height);
 g32 dr=gcalloc(1,16);
 gcall(host_lookup("_CGDisplayBounds"),2,dr,CGMainDisplayID());
 float *screen=G2H(dr);short *window=G2H(rect);
 fprintf(stderr,"Input32 drawable %d,%d %dx%d, reported screen %.0f,%.0f %.0fx%.0f\n",
         window[1],window[0],backing[0],backing[1],screen[0],screen[1],screen[2],screen[3]);
 VERIFY32(screen[0]==0&&screen[1]==0&&screen[2]==backing[0]&&screen[3]==backing[1]);
 VERIFY32(surface.window.acceptsMouseMovedEvents);
 // Use the exact IndirectX render-target window flags. Verify the
 // copied pixels, not just a nonzero CGL context.
 g32 auxRect=gcalloc(1,8);short tiny[]={0,0,16,16};memcpy(G2H(auxRect),tiny,8);
 VERIFY32(!gcall(host_lookup("_CreateNewWindow"),4,6,0x230000,auxRect,out));
 g32 offwin=U32AT(out),offport=gcall(host_lookup("_GetWindowPort"),1,offwin);
 gcall(host_lookup("_ShowWindow"),1,offwin);
 VERIFY32(![(NSWindow*)hobj_unwrap(offwin) isVisible]);
 g32 offct=gcall(host_lookup("_aglCreateContext"),2,realistic,ct);
 fprintf(stderr,"Studio32 test context %x window %x port %x\n",offct,offwin,offport);
 VERIFY32(offct&&gcall(host_lookup("_aglSetDrawable"),2,offct,offport));
 VERIFY32(gcall(host_lookup("_aglSetCurrentContext"),1,offct));
 gcall(host_lookup("!_glDrawBuffer"),1,GL_BACK);
 glClearColor(.75,.5,.25,1);glClear(GL_COLOR_BUFFER_BIT);
 gcall(host_lookup("_aglSwapBuffers"),1,offct);
 gcall(host_lookup("!_glReadBuffer"),1,GL_FRONT);
 GLuint tex=0;glGenTextures(1,&tex);glBindTexture(GL_TEXTURE_2D,tex);
 gcall(host_lookup("!_glCopyTexImage2D"),8,GL_TEXTURE_2D,0,GL_RGBA8,0,0,16,16,0);
 unsigned char rgba[16*16*4]={0};glGetTexImage(GL_TEXTURE_2D,0,GL_RGBA,GL_UNSIGNED_BYTE,rgba);
 VERIFY32(rgba[0]>=190&&rgba[1]>=127&&rgba[2]>=63&&rgba[3]==255);
 glDeleteTextures(1,&tex);
 VERIFY32(gcall(host_lookup("_aglSetCurrentContext"),1,ct));
 glGenTextures(1,&tex);glBindTexture(GL_TEXTURE_2D,tex);
 VERIFY32(gcall(host_lookup("_aglSurfaceTexture"),4,ct,GL_TEXTURE_2D,GL_RGBA8,offct));
 memset(rgba,0,sizeof rgba);glGetTexImage(GL_TEXTURE_2D,0,GL_RGBA,GL_UNSIGNED_BYTE,rgba);
 fprintf(stderr,"Studio32 offscreen through both texture paths RGBA %d %d %d %d\n",rgba[0],rgba[1],rgba[2],rgba[3]);
 VERIFY32(rgba[0]>=190&&rgba[1]>=127&&rgba[2]>=63&&rgba[3]==255&&CGLGetCurrentContext()==cur);
 glDeleteTextures(1,&tex);
 gcall(host_lookup("_aglDestroyContext"),1,offct);gcall(host_lookup("_aglDestroyPixelFormat"),1,realistic);
 gcall(host_lookup("_DisposeWindow"),1,offwin);gfree(auxRect);
 VERIFY32(!getBounds32(surface.window,33,G2H(spec32))&&((short*)G2H(spec32))[0]==0&&((short*)G2H(spec32))[1]==0);
 VERIFY32(!test_space32((MoviesHostWindow*)surface.window));
 VERIFY32(!test_position32((MoviesHostWindow*)surface.window));
 VERIFY32(!test_drag32((MoviesHostWindow*)surface.window));
 gfree(dr);
 printf("Guest GL %dx%d logical and backing dimensions match\n",backing[0],backing[1]);
 glViewport(0,0,16,16);glClearColor(1,0,0,1);glClear(GL_COLOR_BUFFER_BIT);
 unsigned char px[4]={0};glReadPixels(0,0,1,1,GL_RGBA,GL_UNSIGNED_BYTE,px);
 VERIFY32(px[0]==255&&px[1]==0&&px[2]==0);
 gcall(host_lookup("_aglSwapBuffers"),1,ct);gcall(host_lookup("_aglSetCurrentContext"),1,0);
 gcall(host_lookup("_aglDestroyContext"),1,ct);gcall(host_lookup("_aglDestroyPixelFormat"),1,fmt);
 gfree(format);puts("AGL drawable and pixel readback passed");
 gcall(host_lookup("_DisposeWindow"),1,customID);gfree(spec32);
 puts("Custom window, content size and display passed");
 VERIFY32((int)gcall(host_lookup("_CreateNewWindow"),4,4,1,0,out)==-50);
 VERIFY32(!gcall(host_lookup("_CreateNewWindow"),4,4,1,rect,out));
 g32 handle=U32AT(out);MoviesHostWindow *w=hobj_unwrap(handle);
 VERIFY32(w&&!gcall(host_lookup("_SetThemeWindowBackground"),3,handle,1,1));
 VERIFY32(w.contentView.bounds.size.width==680&&w.contentView.bounds.size.height==480);
 VERIFY32(!gcall(host_lookup("_GetWindowBounds"),3,handle,33,rect)&&!memcmp(G2H(rect),b,8));
 VERIFY32(!gcall(host_lookup("_GetWindowBounds"),3,handle,32,rect)&&((short*)G2H(rect))[0]<b[0]);
 gcall(host_lookup("_SizeWindow"),4,handle,620,430,0);VERIFY32(w.contentView.bounds.size.width==620);
 puts("Window guest ABI: creation, invalid input, theme, geometry, resize passed");
 EventTargetRef target=target32(w);VERIFY32(target);
 int hits=0;EventHandlerRef handler=NULL;EventTypeSpec spec={'tst1',2};
 VERIFY32(!InstallEventHandler(target,probe32,1,&spec,&hits,&handler));
 EventRef ev=NULL;VERIFY32(!CreateEvent(NULL,spec.eventClass,spec.eventKind,GetCurrentEventTime(),0,&ev));
 VERIFY32(gcall_fp(host_lookup("_GetEventTime"),1,hobj_wrap(ev))==GetEventTime(ev));
 VERIFY32(!gcall(host_lookup("_SendEventToEventTarget"),2,hobj_wrap(ev),hobj_wrap(target)));
 VERIFY32(hits==1);ReleaseEvent(ev);RemoveEventHandler(handler);
 VERIFY32(!test_mouse32(w));
 VERIFY32(!test_window_focus32(w));
 puts("Events: mouse coordinates, Carbon target and guest dispatch passed");
 VERIFY32(!control_test32(w,handle,rect,out));int d=dialogTest32(w,handle,rect,out);if(d)fprintf(stderr,"dialog test %d failed\n",d);VERIFY32(!d);int p=platformTest32();if(p)fprintf(stderr,"platform test %d failed\n",p);VERIFY32(!p);int l=layoutTest32(w,handle,rect,out);if(l)fprintf(stderr,"layout test %d failed\n",l);VERIFY32(!l);int ic=iconTest32(w,rect,out);if(ic)fprintf(stderr,"icon test %d failed\n",ic);VERIFY32(!ic);dispose32(w);return 0;
 }
}
