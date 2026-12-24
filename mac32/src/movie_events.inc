// The game's inner loop receives Carbon events while the visible window
// belongs to AppKit. Give its synthetic HIObject the actual input events.
static MoviesHostWindow *game_window32(void){
 if(!NSThread.isMainThread)return nil;
 for(MoviesHostWindow *w in NSApp.orderedWindows)
  if([w isKindOfClass:MoviesHostWindow.class]&&w->kind==13&&w.visible)return w;
 return nil;
}
// Macdoze posts WM_ACTIVATE to the game's message queue specifically
// on a Carbon window activation, independently of the process event.
static OSStatus window_focus32(MoviesHostWindow *w,BOOL active){
 if(!w||!w->target||w->carbonKey==active)return noErr;
 EventRef ev=NULL;
 OSStatus err=CreateEvent(NULL,kEventClassWindow,active?kEventWindowActivated:kEventWindowDeactivated,
    GetCurrentEventTime(),0,&ev);
 if(err)return err;
 g32 win=hobj_wrap(w);
 err=SetEventParameter(ev,kEventParamDirectObject,typeWindowRef,sizeof(win),&win);
 if(!err){
  w->carbonKey=active;
  err=SendEventToEventTarget(ev,target32(w));
 }
 ReleaseEvent(ev);
 LOG("Window32: window activation %d status %d\n",(int)active,(int)err);
 return err;
}
void sync_key32(void){
 if(!NSThread.isMainThread)return;
 MoviesHostWindow *w=(MoviesHostWindow*)NSApp.keyWindow;
 if([w isKindOfClass:MoviesHostWindow.class]&&w->kind==13&&w->target&&w.visible){
  window_focus32(w,NSApp.active);
 }
}
// Observe the isolated 1.0 port only. Use symbols, never change its state.
static struct {
 g32 manager,xy,events,display,fade,suppress,can,over,clicked,down,up;
 unsigned remaining;
} mt32;
static void watch_menu32(struct image *img){
 if(!mt32.manager){
  #define M_SYM(field,key) mt32.field=macho_local_sym(img,key)
  M_SYM(manager,"__ZN2MV13CInputManager13pInputManagerE");
  M_SYM(xy,"__ZN2TM5Input17MouseScreenCoordsE");
  M_SYM(events,"__ZN2TM5Input22MouseEventScreenCoordsE");
  M_SYM(display,"_displayRect");
  M_SYM(fade,"__ZN2TM10GlobalFade5PFadeE");
  M_SYM(suppress,"_SuppressAll");
  M_SYM(can,"__ZN4LSWF18LSWFButtonInstance9BCanClickE");
  M_SYM(over,"__ZN4LSWF18LSWFButtonInstance17HighestButtonOverE");
  M_SYM(clicked,"__ZN4LSWF18LSWFButtonInstance20HighestButtonClickedE");
  M_SYM(down,"__ZN4LSWF18LSWFButtonInstance24BMouseClickedLastProcessE");
  M_SYM(up,"__ZN4LSWF18LSWFButtonInstance26BMouseUnclickedLastProcessE");
  #undef M_SYM
 }
 if(mt32.manager&&mt32.xy&&mt32.events&&mt32.display&&mt32.fade&&mt32.suppress&&
    mt32.can&&mt32.over&&mt32.clicked&&mt32.down&&mt32.up)mt32.remaining=18;
}
void menu_frame32(void){
 if(!mt32.remaining||!NSThread.isMainThread)return;
 mt32.remaining--;
 g32 m=U32AT(mt32.manager),f=U32AT(mt32.fade);if(!m)return;
 float *pt=G2H(mt32.xy),*ev=G2H(mt32.events),*r=G2H(mt32.display);
 #define MBYTE(a) (*(uint8_t*)G2H(a))
 if(mt32.remaining!=17&&mt32.remaining&&!(MBYTE(m+0x84e + 115)&3)&&!MBYTE(mt32.down)&&!MBYTE(mt32.up))return;
 LOG("Menu32: %.0f,%.0f hit %.0f,%.0f -> %.0f,%.0f held %d flags %d/%d gate %d/%d can %d swf %d/%d over %x click %x display %.0f,%.0f %.0fx%.0f\n",
    pt[0],pt[1],ev[0],ev[1],ev[2],ev[3],MBYTE(m+0x730+115),MBYTE(m+0x7bf+115),MBYTE(m+0x84e + 115),
    (int)U32AT(mt32.suppress),f?(int)U32AT(f+0x8c):-1,MBYTE(mt32.can),MBYTE(mt32.down),MBYTE(mt32.up),
    U32AT(mt32.over),U32AT(mt32.clicked),r[0],r[1],r[2],r[3]);
 #undef MBYTE
}
// The game queries the desktop position later from its WM_MOUSEMOVE
// handler. The host pointer may already be elsewhere by then.
static __thread HIPoint inputPoint32;
static __thread double inputUntil32;
static BOOL remember_point32(EventRef ev){
 HIPoint p;
 if(GetEventParameter(ev,kEventParamMouseLocation,typeHIPoint,NULL,sizeof p,NULL,&p))return NO;
 inputPoint32=p;inputUntil32=GetCurrentEventTime()+0.25;return YES;
}
int last_mouse_point32(CGPoint *pt){
 if(inputUntil32==0||GetCurrentEventTime()>inputUntil32)return 0;
 *pt=inputPoint32;return 1;
}
// A button event can arrive with no preceding motion, especially after
// a focus change. Macdoze builds its position message from mouseMoved.
static OSStatus absolute_move32(EventTargetRef target,EventRef ev){
 EventRef move=NULL;UInt32 mods=0;HIPoint zero={0,0};
 OSStatus err=CreateEvent(NULL,kEventClassMouse,kEventMouseMoved,GetEventTime(ev),0,&move);
 if(err)return err;
 GetEventParameter(ev,kEventParamKeyModifiers,typeUInt32,NULL,sizeof mods,NULL,&mods);
 err=SetEventParameter(move,kEventParamMouseLocation,typeHIPoint,sizeof inputPoint32,&inputPoint32);
 if(!err)err=SetEventParameter(move,kEventParamKeyModifiers,typeUInt32,sizeof mods,&mods);
 if(!err)err=SetEventParameter(move,kEventParamMouseDelta,typeHIPoint,sizeof zero,&zero);
 if(!err)err=SendEventToEventTarget(move,target);
 ReleaseEvent(move);return err;
}
static OSStatus route_window32(MoviesHostWindow *w,EventRef ev){
 if(!w||!w->target)return eventNotHandledErr;
 UInt32 cls=GetEventClass(ev),kind=GetEventKind(ev);
 if(cls!=kEventClassMouse&&cls!=kEventClassKeyboard)return eventNotHandledErr;
 if(cls==kEventClassMouse){
  HIPoint pos={0,0};
  if(!GetEventParameter(ev,kEventParamMouseLocation,typeHIPoint,NULL,sizeof pos,NULL,&pos)){
   NSPoint pt=NSMakePoint(pos.x,top32()-pos.y);
   if(!NSPointInRect(pt,w.frame)&&kind!=kEventMouseUp&&kind!=kEventMouseDragged)return eventNotHandledErr;
  }
 }
 if(w->kind==13&&cls==kEventClassMouse){
  BOOL same=GetCurrentEventTime()<inputUntil32;
  HIPoint prev=inputPoint32;
  if(remember_point32(ev)&&(kind==kEventMouseDown||kind==kEventMouseUp)&&
     (!same||!CGPointEqualToPoint(prev,inputPoint32))){
   OSStatus moved=absolute_move32(target32(w),ev);
   LOG("Menu32: position event status %d\n",(int)moved);
  }
 }
 OSStatus err=SendEventToEventTarget(ev,target32(w));
 if(cls==kEventClassMouse&&(kind==kEventMouseDown||kind==kEventMouseUp))
 {
   extern struct image *macho_dlopen(const char *);
   struct image *game=macho_dlopen(NULL);
   g32 active=macho_local_sym(game,"_BIsActive");
   g32 mouse=macho_find_any("__ZN8CHWindow11mMouseStateE");
   g32 device=macho_find_any("__ZN9IndirectX25IdxDirectInputDeviceMouse7mDeviceE");
   g32 dev=device?U32AT(device):0;
   if(verbose&&game&&dev){
    HIPoint point={0};GetEventParameter(ev,kEventParamMouseLocation,typeHIPoint,NULL,sizeof point,NULL,&point);
    g32 tail=U32AT(dev+12);
    LOG("Menu32: event %u local %.0f,%.0f device %d/%d acquired %d\n",kind,
        point.x-NSMinX(w.frame),point.y-top32()+NSMaxY(w.frame),
        tail&&tail!=dev+8?(int)U32AT(tail+8):-1,tail&&tail!=dev+8?(int)U32AT(tail+12):-1,*(uint8_t*)G2H(dev+0x2c));
    watch_menu32(game);
   }
   LOG("Window32: mouse %u status %d key=%d active=%d button=%d queue=%d\n",
       kind,(int)err,(int)w.keyWindow,active?*(uint8_t*)G2H(active):-1,
       mouse?*(uint8_t*)G2H(mouse+12):-1,dev?(U32AT(dev+8)!=dev+8):-1);
  }
 return err;
}
int test_mouse_message32(g32 msg,g32 xy){
 EventRef ev=NULL;HIPoint pt={393,355};
 if(CreateEvent(NULL,kEventClassMouse,kEventMouseDown,GetCurrentEventTime(),0,&ev))return 1;
 OSStatus err=SetEventParameter(ev,kEventParamMouseLocation,typeHIPoint,sizeof pt,&pt);
 if(!err){
  // Remember this local test event only, never post it to the OS.
  if(!remember_point32(ev))err=-50;
  gcall(msg,4,0,0x200,0,0);
 }
 ReleaseEvent(ev);
 float *p=G2H(xy);
 fprintf(stderr,"Input32 MsgProc on Game (37,249) recorded (%.0f,%.0f)\n",p[0],p[1]);
 return err||p[0]!=37||p[1]!=249;
}
static OSStatus dispatch_input32(EventRef ev,EventTargetRef dest){
 if(dest==GetEventDispatcherTarget()&&NSThread.isMainThread){
  UInt32 cls=GetEventClass(ev);
  if(cls==kEventClassMouse||cls==kEventClassKeyboard){
   MoviesHostWindow *w=game_window32();
   if(w&&NSApp.active&&route_window32(w,ev)==noErr)return noErr;
  }
 }
 return SendEventToEventTarget(ev,dest);
}
static void focus_event32(EventTargetRef target,BOOL active){
 EventRef event=NULL;
 if(!CreateEvent(NULL,kEventClassApplication,active?kEventAppActivated:kEventAppDeactivated,
      GetCurrentEventTime(),0,&event)){
  SendEventToEventTarget(event,target);
  ReleaseEvent(event);
 }
}
// Only the game's background branch calls sleep(1). While it waits, let
// AppKit process activation, then relay foreground state to the Carbon app.
unsigned movies_wait32(unsigned seconds){
 static __thread BOOL inWait;
 if(seconds!=1||!NSThread.isMainThread||inWait)return sleep(seconds);
 MoviesHostWindow *w=game_window32();if(!w)return sleep(seconds);
 inWait=YES;
 @autoreleasepool{
  double end=NSProcessInfo.processInfo.systemUptime+1;
  if(!NSApp.active){inputUntil32=0;window_focus32(w,NO);}
  while(NSProcessInfo.processInfo.systemUptime<end){
   NSEvent *e=[NSApp nextEventMatchingMask:NSEventMaskAny untilDate:[NSDate dateWithTimeIntervalSinceNow:.03] inMode:NSDefaultRunLoopMode dequeue:YES];
   if(e){
    EventRef ref=(EventRef)e.eventRef;
    if(!ref||!NSApp.active||e.window!=w||route_window32(w,ref)!=noErr)[NSApp sendEvent:e];
   }
   if(NSApp.active&&w.visible){
    if(!w.keyWindow)[w makeKeyWindow];
    focus_event32(GetApplicationEventTarget(),YES);
    sync_key32();
    LOG("Window32: forwarded AppKit foreground to Carbon\n");
    break;
   }
  }
 }
 inWait=NO;return 0;
}
static OSStatus probe_mouse32(EventHandlerCallRef call,EventRef ev,void *data){
 g32 b=gcalloc(1,16);*(g32*)G2H(b+12)=0xcafe;
 OSStatus rc=(OSStatus)gcall(host_lookup("_GetEventParameter"),7,hobj_wrap(ev),
  kEventParamMouseLocation,typeHIPoint,0,8,b+8,b);
 if(!rc&&*(g32*)G2H(b+8)==8&&*(g32*)G2H(b+12)==0xcafe){
  float *f=G2H(b);if(f[0]==123.5f&&f[1]==71.25f)(*(int*)data)++;
 }
 gfree(b);return rc;
}
static int context_click32(EventRef event){
 EventMouseButton button=0;UInt32 mods=0;
 if(!event||GetEventParameter(event,kEventParamMouseButton,typeMouseButton,NULL,sizeof button,NULL,&button)||
    GetEventParameter(event,kEventParamKeyModifiers,typeUInt32,NULL,sizeof mods,NULL,&mods))return 0;
 return button==kEventMouseButtonSecondary||(button==kEventMouseButtonPrimary&&(mods&controlKey));
}
static int test_space32(MoviesHostWindow *w){
 NSRect original=w.frame;
 g32 dest=gcalloc(1,16);
 const int points[][2]={{37,249},{314,216},{486,216},{530,474},{679,479}};
 int fails=0;
 for(int pass=0;pass<2;pass++){
  if(pass)[w setFrameOrigin:NSMakePoint(356,top32()-106-original.size.height)];
  CGRect s=physical_surface32();
  for(int j=0;j<5;j++){
   EventRef event=NULL;
   HIPoint p={s.origin.x+points[j][0],s.origin.y+points[j][1]};
   if(CreateEvent(NULL,kEventClassMouse,kEventMouseDown,GetCurrentEventTime(),0,&event))return 1;
   if(SetEventParameter(event,kEventParamMouseLocation,typeHIPoint,sizeof p,&p)||!remember_point32(event))return 1;
   if(gcall(host_lookup("_GetEventParameter"),7,hobj_wrap(event),kEventParamMouseLocation,typeHIPoint,0,8,0,dest))return 1;
   gcall(host_lookup("_GetGlobalMouse"),1,dest+8);
   float *e=G2H(dest);short *g=G2H(dest+8);
   if(e[0]!=points[j][0]||e[1]!=points[j][1]||g[1]!=e[0]||g[0]!=e[1])fails++;
   ReleaseEvent(event);
  }
 }
 inputUntil32=0;gfree(dest);[w setFrame:original display:NO];
 fprintf(stderr,"Input32 Carbon event and global mouse at five points before and after centering: %d mismatches\n",fails);
 return fails;
}
static OSStatus probe_drag32(EventHandlerCallRef call,EventRef ev,void *ctx){
 int *order=ctx;
 CGPoint p;int kind=GetEventKind(ev);
 if(!last_mouse_point32(&p))return -50;
 p=guest_mouse32(p);
 int x=kind==kEventMouseDown||kind==kEventMouseMoved?149:510;
 if(p.x!=x||p.y!=298)return -50;
 *order=*order*10+kind;return 0;
}
static int test_drag32(MoviesHostWindow *w){
 EventTypeSpec kinds[]={{kEventClassMouse,kEventMouseMoved},{kEventClassMouse,kEventMouseDown},
                        {kEventClassMouse,kEventMouseDragged},{kEventClassMouse,kEventMouseUp}};
 int order=0;EventHandlerRef handler=NULL;CGRect s=physical_surface32();
 OSStatus err=InstallEventHandler(target32(w),probe_drag32,4,kinds,&order,&handler);
 inputUntil32=0;
 for(int i=1;i<=3&&!err;i++){
  HIPoint location={s.origin.x+(i==1?149:510),s.origin.y+298};
  EventRef ev=NULL;
  err=CreateEvent(NULL,kEventClassMouse,kinds[i].eventKind,GetCurrentEventTime(),0,&ev);
  if(!err)err=SetEventParameter(ev,kEventParamMouseLocation,typeHIPoint,sizeof location,&location);
  if(!err)err=route_window32(w,ev);
  if(ev)ReleaseEvent(ev);
 }
 if(handler)RemoveEventHandler(handler);
 inputUntil32=0;
 fprintf(stderr,"Input32 movement -> down -> drag -> up events %d\n",order);
 return err||order!=5162;
}
static OSStatus probe_position32(EventHandlerCallRef call,EventRef ev,void *ctx){
 int *order=ctx;CGPoint p;
 if(!last_mouse_point32(&p)||p.x!=137||p.y!=349)return -50;
 *order=*order*10+GetEventKind(ev);return noErr;
}
static int test_position32(MoviesHostWindow *w){
 EventTypeSpec kinds[]={{kEventClassMouse,kEventMouseMoved},{kEventClassMouse,kEventMouseDown},{kEventClassMouse,kEventMouseUp}};
 int order=0;EventHandlerRef handler=NULL;HIPoint location={137,349};
 OSStatus err=InstallEventHandler(target32(w),probe_position32,3,kinds,&order,&handler);
 inputUntil32=0;
 for(int i=1;i<3&&!err;i++){
  EventRef ev=NULL;
  err=CreateEvent(NULL,kEventClassMouse,kinds[i].eventKind,GetCurrentEventTime(),0,&ev);
  if(!err)err=SetEventParameter(ev,kEventParamMouseLocation,typeHIPoint,sizeof location,&location);
  if(!err)err=route_window32(w,ev);
  if(ev)ReleaseEvent(ev);
 }
 if(handler)RemoveEventHandler(handler);
 inputUntil32=0;
 fprintf(stderr,"Input32 movement -> down -> up events %d\n",order);
 return err||order!=kEventMouseMoved*100+12;
}
static OSStatus probe_window32(EventHandlerCallRef call,EventRef ev,void *data){
 g32 win=0;
 if(GetEventParameter(ev,kEventParamDirectObject,typeWindowRef,NULL,4,NULL,&win)||!win)return -50;
 int *v=data;
 *v=*v*10+(GetEventKind(ev)==kEventWindowActivated?1:2);
 return 0;
}
static int test_window_focus32(MoviesHostWindow *w){
 EventTypeSpec kinds[]={{kEventClassWindow,kEventWindowActivated},{kEventClassWindow,kEventWindowDeactivated}};
 int seq=0;EventHandlerRef h=NULL;
 OSStatus e=InstallEventHandler(target32(w),probe_window32,2,kinds,&seq,&h);
 if(!e)e=window_focus32(w,YES);
 if(!e)e=window_focus32(w,YES);
 if(!e)e=window_focus32(w,NO);
 if(h)RemoveEventHandler(h);
 fprintf(stderr,"Window activation sequence %d (expected 12)\n",seq);
 return e||seq!=12;
}
static int test_mouse32(MoviesHostWindow *w){
 EventRef e=NULL;EventTypeSpec spec={kEventClassMouse,kEventMouseUp};
 EventHandlerRef h=NULL;int hits=0;
 if(CreateEvent(NULL,spec.eventClass,spec.eventKind,GetCurrentEventTime(),0,&e))return 1;
 HIPoint pos={123.5,71.25};
 OSStatus err=SetEventParameter(e,kEventParamMouseLocation,typeHIPoint,sizeof pos,&pos);
 if(!err)err=InstallEventHandler(target32(w),probe_mouse32,1,&spec,&hits,&h);
 if(!err)err=route_window32(w,e);
 for(int i=0;i<3&&!err;i++){
  EventMouseButton btn=i==2?kEventMouseButtonSecondary:kEventMouseButtonPrimary;
  UInt32 mods=i==1?controlKey:0;
  err=SetEventParameter(e,kEventParamMouseButton,typeMouseButton,sizeof btn,&btn);
  if(!err)err=SetEventParameter(e,kEventParamKeyModifiers,typeUInt32,sizeof mods,&mods);
  if(!err&&((int)gcall(host_lookup("_IsShowContextualMenuEvent"),1,hobj_wrap(e))!=(i!=0)))err=-50;
 }
 if(h)RemoveEventHandler(h);ReleaseEvent(e);
 return err||hits!=1;
}
int test_focus32(g32 handler,g32 status){
 HIObjectRef obj=eventObject32();if(!obj||!handler||!status)return 1;
 EventTargetRef target=HIObjectGetEventTarget(obj);
 EventTypeSpec spec[]={{kEventClassApplication,kEventAppActivated},{kEventClassApplication,kEventAppDeactivated}};
 g32 pairs=gcalloc(1,sizeof spec),out=gcalloc(1,4);
 memcpy(G2H(pairs),spec,sizeof spec);
 int rc=(int)gcall(host_lookup("_InstallEventHandler"),6,hobj_wrap(target),handler,2,pairs,0,out);
 if(!rc){
  focus_event32(target,NO);int inactive=U32AT(status);
  focus_event32(target,YES);int active=U32AT(status);
  rc=(inactive!=1||active!=0);
  gcall(host_lookup("_RemoveEventHandler"),1,U32AT(out));
  fprintf(stderr,"i386 Macdoze activation status %d -> %d\n",inactive,active);
 }
 gfree(pairs);gfree(out);CFRelease(obj);return rc;
}
