@interface MVControlState:NSObject {
@public HIObjectRef eventHost;
 NSMutableDictionary *props;
 int lo,hi,val;
 UInt32 command;
 BOOL guestView,selecting;
}
-(void)hit:(NSControl*)sender;
@end
@implementation MVControlState
-(instancetype)init{if((self=[super init])){props=[NSMutableDictionary new];hi=1;}return self;}
-(void)tabView:(NSTabView*)tabs didSelectTabViewItem:(NSTabViewItem*)item{
 if(!selecting&&eventHost)[self hit:(NSControl*)tabs];
}
-(void)dealloc{if(eventHost)CFRelease(eventHost);[props release];[super dealloc];}
-(void)hit:(NSControl*)sender{
 EventRef event=NULL;
 if(!eventHost||CreateEvent(NULL,'cntl',1,GetCurrentEventTime(),0,&event))return;
 g32 handle=hobj_wrap(sender);
 SetEventParameter(event,'----','ctrl',4,&handle);
 SetEventParameter(event,'cprt','shor',2,&(short){1});
 SendEventToEventTarget(event,HIObjectGetEventTarget(eventHost));ReleaseEvent(event);
 if(command){
  EventRef ev=NULL;if(CreateEvent(NULL,'cmds',1,GetCurrentEventTime(),0,&ev))return;
  uint32_t cmd[4]={0,command,0,0};
  SetEventParameter(ev,'----','hcmd',14,cmd);
  SendEventToEventTarget(ev,target32((MoviesHostWindow*)sender.window));ReleaseEvent(ev);
 }
}
@end
static MVControlState *state32(NSView *v){
 static char key;MVControlState *s=objc_getAssociatedObject(v,&key);
 if(!s&&v){s=[[[MVControlState alloc]init]autorelease];objc_setAssociatedObject(v,&key,s,OBJC_ASSOCIATION_RETAIN_NONATOMIC);}
 return s;
}
static EventTargetRef controlTarget32(NSView *v){
 if(!v)return NULL;
 MVControlState *s=state32(v);
 if(!s->eventHost)s->eventHost=eventObject32();
 return s->eventHost?HIObjectGetEventTarget(s->eventHost):NULL;
}
static void setValue32(id v,int n){
 if(!v)return;state32(v)->val=n;
 if([v isKindOfClass:NSTabView.class]){
  NSTabView *tabs=v;
  if(n>0&&n<=tabs.numberOfTabViewItems){state32(v)->selecting=YES;[tabs selectTabViewItemAtIndex:n-1];state32(v)->selecting=NO;}return;
 }
 if([v isKindOfClass:NSPopUpButton.class]){if(n>=1&&n<=[v numberOfItems])[v selectItemAtIndex:n-1];}
 else if([v isKindOfClass:NSButton.class])[v setState:n];
 else if([v respondsToSelector:@selector(setDoubleValue:)])[v setDoubleValue:n];
}
static int getValue32(id v){
 if(!v)return 0;
 if([v isKindOfClass:NSTabView.class]){NSTabView *t=v;return t.selectedTabViewItem?(int)[t indexOfTabViewItem:t.selectedTabViewItem]+1:0;}
 if([v isKindOfClass:NSPopUpButton.class])return (int)[v indexOfSelectedItem]+1;
 if([v isKindOfClass:NSButton.class])return (int)[v state];
 return [v respondsToSelector:@selector(doubleValue)]?(int)[v doubleValue]:state32(v)->val;
}
static void min32(id v,int n){if(v){state32(v)->lo=n;if([v respondsToSelector:@selector(setMinValue:)])[v setMinValue:n];}}
static void max32(id v,int n){if(v){state32(v)->hi=n;
 if([v isKindOfClass:NSTabView.class]&&n>=0&&n<=256){
  NSTabView *t=v;state32(v)->selecting=YES;
  while(t.numberOfTabViewItems<n){NSTabViewItem *it=[[[NSTabViewItem alloc]initWithIdentifier:@(t.numberOfTabViewItems+1)]autorelease];it.label=@"";[t addTabViewItem:it];}
  while(t.numberOfTabViewItems>n)[t removeTabViewItem:t.tabViewItems.lastObject];
  state32(v)->selecting=NO;
 }
 if([v respondsToSelector:@selector(setMaxValue:)])[v setMaxValue:n];}}
static int lower32(id v){return v?state32(v)->lo:0;}
static int upper32(id v){return v?state32(v)->hi:0;}
static int label32(id v,NSString *title){
 if([v respondsToSelector:@selector(setTitle:)])[v setTitle:title?:@""];
 else if([v respondsToSelector:@selector(setStringValue:)])[v setStringValue:title?:@""];
 else return -50;return 0;
}
static int add32(NSWindow *w,short *b,id v,g32 *out){
 if(!w||!b||!out||!v){LOG("layout invalid %p %p %p %p\n",w,b,out,v);[v release];return -50;}
 state32(w.contentView)->guestView=YES;state32(v)->guestView=YES;
 [v setFrame:box32(b,w.contentView.bounds.size.height)];[w.contentView addSubview:v];
 if([v isKindOfClass:NSControl.class]){
  [v setTarget:state32(v)];[v setAction:@selector(hit:)];
 }
 *out=hobj_wrap(v);[v release];return 0;
}
static int button32(NSWindow *w,short *b,NSString *s,g32 *out){
 NSButton *v=[NSButton new];v.title=s?:@"";v.bezelStyle=NSBezelStyleRounded;return add32(w,b,v,out);}
static int checkbox32(NSWindow *w,short *b,NSString *s,int n,int toggle,g32 *out){
 NSButton *v=[NSButton new];[v setButtonType:NSButtonTypeSwitch];v.title=s?:@"";v.state=n;return add32(w,b,v,out);}
static int text32(NSWindow *w,short *b,NSString *s,void *style,g32 *out){
 NSTextField *v=[NSTextField new];v.stringValue=s?:@"";v.editable=NO;v.bordered=NO;v.drawsBackground=NO;return add32(w,b,v,out);}
static int edit32(NSWindow *w,short *b,NSString *s,int secure,int inl,void *style,g32 *out){
 NSTextField *v=secure?[NSSecureTextField new]:[NSTextField new];v.stringValue=s?:@"";return add32(w,b,v,out);}
static int group32(NSWindow *w,short *b,NSString *s,int primary,g32 *out){
 NSBox *v=[NSBox new];v.title=s?:@"";return add32(w,b,v,out);}
static int sep32(NSWindow *w,short *b,g32 *out){NSBox *v=[NSBox new];v.boxType=NSBoxSeparator;return add32(w,b,v,out);}
static int pane32(NSWindow *w,short *b,unsigned flags,g32 *out){return add32(w,b,[NSView new],out);}
static int progress32(NSWindow *w,short *b,int value,int lo,int hi,int ind,g32 *out){
 NSProgressIndicator *v=[NSProgressIndicator new];v.indeterminate=ind;min32(v,lo);max32(v,hi);setValue32(v,value);return add32(w,b,v,out);}
static int slider32(NSWindow *w,short *b,int value,int lo,int hi,int orient,int ticks,int live,g32 cb,g32 *out){
 NSSlider *v=[NSSlider new];v.numberOfTickMarks=ticks;v.continuous=live;min32(v,lo);max32(v,hi);setValue32(v,value);return add32(w,b,v,out);}
static int popup32(NSWindow *w,short *b,NSString *s,short menu,int variable,int width,int just,int style,g32 *out){
 NSPopUpButton *v=[NSPopUpButton new];NSMenu *m=[NSApp.mainMenu itemWithTag:menu].submenu;
 if(m)v.menu=[[m copy]autorelease];if(s.length)v.toolTip=s;return add32(w,b,v,out);}
static int image32(NSWindow *w,short *b,void *content,g32 *out){return add32(w,b,[NSImageView new],out);}
static int enable32(id v){if([v respondsToSelector:@selector(setEnabled:)])[v setEnabled:YES];return 0;}
static int disable32(id v){if([v respondsToSelector:@selector(setEnabled:)])[v setEnabled:NO];return 0;}
static int enabled32(id v){return [v respondsToSelector:@selector(isEnabled)]?[v isEnabled]:v!=nil;}
static int viewVisible32(NSView *v){return v&&!v.hiddenOrHasHiddenAncestor;}
static int viewShow32(NSView *v,int on){v.hidden=!on;return 0;}
static int visibility32(NSView *v,int on,int draw){v.hidden=!on;if(draw)v.needsDisplay=YES;return 0;}
static int redraw32(NSView *v,int on){v.needsDisplay=on;return 0;}
static int frame32(NSView *v,float *b){if(!v||!b)return -50;NSRect f=v.frame;b[0]=f.origin.x;b[1]=v.superview.bounds.size.height-NSMaxY(f);b[2]=f.size.width;b[3]=f.size.height;return 0;}
static int vBounds32(NSView *v,float *b){if(!v||!b)return -50;b[0]=b[1]=0;b[2]=v.bounds.size.width;b[3]=v.bounds.size.height;return 0;}
static int setFrame32(NSView *v,const float *b){if(!v||!b)return -50;v.frame=NSMakeRect(b[0],v.superview.bounds.size.height-b[1]-b[3],b[2],b[3]);return 0;}
static NSWindow *win32(NSView *v){return v.window;}
static short *bounds32(NSView *v,short *b){if(!v||!b)return NULL;rectOut32(v.frame,v.superview.bounds.size.height,b);return b;}
static void setRect32(NSView *v,short *b){v.frame=box32(b,v.superview.bounds.size.height);}
// AppKit inserts internal containers (e.g. NSBox.contentView). Expose
// only guest controls, and derive ownership from the live hierarchy.
static NSView *parent32(NSView *v){
 for(NSView *p=v.superview;p;p=p.superview)
  if(state32(p)->guestView)return p;
 return nil;
}
static void children32(NSView *v,NSMutableArray *out){
 for(NSView *sub in v.subviews){
  if(state32(sub)->guestView)[out addObject:sub];
  else children32(sub,out);
 }
}
static int embed32(NSView *v,NSView *parent){
 if(!v||!parent||parent==v||[parent isDescendantOf:v])return -50;
 if(parent32(v)==parent)return 0;
 NSView *holder=[parent isKindOfClass:NSBox.class]?[(NSBox*)parent contentView]:parent;
 NSRect f=[holder convertRect:v.frame fromView:v.superview];
 [v retain];[holder addSubview:v];v.frame=f;[v release];
 return parent32(v)==parent?0:-50;
}
static int count32(NSView *v,UInt16 *out){
 if(!v||!out)return -50;
 NSMutableArray *list=[NSMutableArray array];children32(v,list);*out=list.count;return 0;
}
static int sub32(NSView *v,unsigned idx,g32 *out){
 if(!v||!out||!idx)return -50;
 NSMutableArray *list=[NSMutableArray array];children32(v,list);
 if(idx>list.count)return -50;
 *out=hobj_wrap(list[idx-1]);return 0;
}
static int super32(NSView *v,g32 *out){
 if(!out||!v)return -50;
 *out=hobj_wrap(parent32(v));return 0;
}
static int cmd32(NSView *v,uint32_t n){if(!v)return -50;state32(v)->command=n;return 0;}
static int setProp32(NSView *v,UInt32 a,UInt32 b,UInt32 n,void *src){
 if(!v||!src)return -50;state32(v)->props[key32(a,b)]=[NSData dataWithBytes:src length:n];return 0;}
static int prop32(NSView *v,UInt32 a,UInt32 b,UInt32 n,UInt32 *actual,void *dst){
 if(!v)return -50;NSData *d=state32(v)->props[key32(a,b)];if(!d){LOG("layout property miss %s %p %x %x\n",object_getClassName(v),v,a,b);return -5604;}
 if(actual)*actual=d.length;if(dst)memcpy(dst,d.bytes,MIN(n,d.length));return 0;}
static int unprop32(NSView *v,UInt32 a,UInt32 b){if(!v)return -50;[state32(v)->props removeObjectForKey:key32(a,b)];return 0;}
static int keyboard32(NSWindow *w,NSView *v,int part){return [w makeFirstResponder:v]?0:-50;}
static void update32(NSWindow *w,void *region){[w.contentView displayIfNeeded];}
static int control_test32(NSWindow *w,g32 h,g32 rect,g32 out){
 short b[]={10,12,40,180};memcpy(G2H(rect),b,8);
 if(gcall(host_lookup("_CreateCheckBoxControl"),6,h,rect,hobj_wrap(@"Test"),1,1,out))return 1;
 g32 check=U32AT(out);if(gcall(host_lookup("_GetControl32BitValue"),1,check)!=1)return 2;
 gcall(host_lookup("_SetControl32BitValue"),2,check,0);if(getValue32(hobj_unwrap(check)))return 3;
 if(gcall(host_lookup("_CreateSliderControl"),10,h,rect,7,1,10,0,0,1,0,out))return 4;
 g32 slider=U32AT(out);if(getValue32(hobj_unwrap(slider))!=7)return 5;
 if(gcall(host_lookup("_SetControlProperty"),5,slider,1,2,8,rect))return 6;
 g32 dst=gcalloc(1,8);
 if(gcall(host_lookup("_GetControlProperty"),6,slider,1,2,8,out,dst)||U32AT(out)!=8||memcmp(G2H(dst),b,8))return 7;
 if(gcall(host_lookup("_GetIndexedSubControl"),3,hobj_wrap(w.contentView),0,out)==0)return 8;
 if(!controlTarget32(hobj_unwrap(check)))return 9;
 short groupBounds[]={5,5,240,440};memcpy(G2H(rect),groupBounds,8);
 if(gcall(host_lookup("_CreateGroupBoxControl"),5,h,rect,hobj_wrap(@"Video"),1,out))return 10;
 g32 group=U32AT(out);
 U32AT(dst)=0x12345678;
 if(gcall(host_lookup("_SetControlProperty"),5,group,'ZCtl','ZCtl',4,dst))return 11;
 if(gcall(host_lookup("_EmbedControl"),2,check,group))return 12;
 if(gcall(host_lookup("_GetSuperControl"),2,check,out)||U32AT(out)!=group){fprintf(stderr,"Parent test: guest group %x, returned %x\n",group,U32AT(out));return 13;}
 if(gcall(host_lookup("_GetControlProperty"),6,U32AT(out),'ZCtl','ZCtl',4,0,out)||U32AT(out)!=0x12345678)return 14;
 if(gcall(host_lookup("_CountSubControls"),2,group,out)||U16AT(out)!=1)return 15;
 if(gcall(host_lookup("_GetIndexedSubControl"),3,group,1,out)||U32AT(out)!=check)return 16;
 g32 root=hobj_wrap(w.contentView);
 if(gcall(host_lookup("_EmbedControl"),2,check,root)||gcall(host_lookup("_GetSuperControl"),2,check,out)||U32AT(out)!=root)return 17;
 if(gcall(host_lookup("_CountSubControls"),2,group,out)||U16AT(out)!=0)return 18;
 memcpy(G2H(rect),b,8);
 puts("Parent: group identity, guest ZCtl property, child index and reparenting passed");
 puts("Controls: guest checkbox, slider, property bytes, invalid child, event target passed");return 0;
}
