static int drag32(NSWindow *w,int enabled){
 if(!w)return -50;
 if(enabled)[w.contentView registerForDraggedTypes:@[NSPasteboardTypeFileURL,NSPasteboardTypeString]];
 else [w.contentView unregisterDraggedTypes];return 0;
}
static int ctlData32(id v,int part,UInt32 tag,UInt32 n,void *src){
 if(!v||!src)return -50;
 int rc=setProp32(v,part,tag,n,src);if(rc)return rc;
 switch(tag){
 case 'tabi':if([v isKindOfClass:NSTabView.class]&&part>0&&part<=256&&n>=5){
  NSTabView *t=v;if(t.numberOfTabViewItems<part)max32(v,part);
  unsigned char *p=src;NSString *title=nil;
  if(*(short*)src==1&&n>=8){g32 name;memcpy(&name,p+4,4);title=hobj_unwrap(name);}
  else if(5u+p[4]<=n)title=[[[NSString alloc]initWithBytes:p+5 length:p[4] encoding:NSMacOSRomanStringEncoding]autorelease];
  if(title)[t tabViewItemAtIndex:part-1].label=title;
 }break;
 case 'mhan':if(n==4&&[v isKindOfClass:NSPopUpButton.class]){NSMenu *m=hobj_unwrap(*(g32*)src);if(m)[v setMenu:m];}break;
 case 'cfst':if(n==4)return label32(v,hobj_unwrap(*(g32*)src));break;
 case 'dflt':case 'cncl':
  if(n&&[v isKindOfClass:NSButton.class])[v setKeyEquivalent:*(unsigned char*)src?(tag=='dflt'?@"\r":@"\033"):@""];break;
 case 'anim':if(n&&[v isKindOfClass:NSProgressIndicator.class]){if(*(unsigned char*)src)[v startAnimation:nil];else [v stopAnimation:nil];}break;
 }
 return 0;
}
static int ctlRead32(id v,int part,UInt32 tag,UInt32 n,void *dst,UInt32 *count){
 if(!v)return -50;
 g32 handle=0;
 if(tag=='mhan'&&[v isKindOfClass:NSPopUpButton.class])handle=hobj_wrap([v menu]);
 if(tag=='cfst'&&[v respondsToSelector:@selector(stringValue)])handle=hobj_wrap([[v stringValue] copy]);
 if(handle){if(count)*count=4;if(dst&&n>=4)memcpy(dst,&handle,4);return dst&&n<4?-50:0;}
 if(tag=='rect'&&[v isKindOfClass:NSTabView.class]){
 if(count)*count=8;if(dst&&n>=8)rectOut32([(NSTabView*)v contentRect],[(NSView*)v bounds].size.height,dst);return dst&&n<8?-50:0;}
 return prop32(v,part,tag,n,count,dst);
}
static int ctlSize32(id v,int p,UInt32 t,UInt32 *size){return ctlRead32(v,p,t,0,NULL,size);}
static int arrows32(NSWindow *w,short *b,g32 *out){
 NSProgressIndicator *v=[NSProgressIndicator new];v.style=NSProgressIndicatorStyleSpinning;v.indeterminate=YES;return add32(w,b,v,out);}
static int checkGroup32(NSWindow *w,short *b,NSString *s,int value,int primary,int toggle,g32 *out){
 int e=group32(w,b,@"",primary,out);if(e)return e;NSBox *box=hobj_unwrap(*out);
 NSButton *cb=[NSButton checkboxWithTitle:s?:@"" target:nil action:nil];cb.state=value;
 cb.frame=NSMakeRect(6,MAX(0,box.contentView.bounds.size.height-22),MAX(0,box.contentView.bounds.size.width-12),20);
 [box.contentView addSubview:cb];state32(box)->val=value;return 0;
}
static int iconButton32(NSWindow *w,short *b,NSString *s,void *icon,int align,g32 *out){
 int e=button32(w,b,s,out);if(e||!icon)return e;
 int16_t type;g32 handle;memcpy(&type,icon,2);memcpy(&handle,(char*)icon+2,4);
 if(type==134&&handle){NSButton *btn=hobj_unwrap(*out);btn.image=[[[NSImage alloc]initWithCGImage:hobj_unwrap(handle) size:NSZeroSize]autorelease];btn.imagePosition=NSImageLeading;}
 return 0;
}
static int tabs32(NSWindow *w,short *b,int size,int dir,uint16_t n,uint8_t *entries,g32 *out){
 if(n>256||(!entries&&n))return -50;
 NSTabView *v=[NSTabView new];
 for(int i=0;i<n;i++){
  g32 title;memcpy(&title,entries+10*i+4,4);
  NSTabViewItem *item=[[[NSTabViewItem alloc]initWithIdentifier:@(i+1)]autorelease];
  item.label=title?hobj_unwrap(title):@"";[v addTabViewItem:item];
 }
 v.delegate=(id)state32(v);state32(v)->lo=1;state32(v)->hi=n;return add32(w,b,v,out);
}
static int menuCreate32(short ident,unsigned attrs,g32 *out){
 if(!out)return -50;NSMenu *m=[[NSMenu alloc]initWithTitle:@""];m.autoenablesItems=NO;*out=hobj_wrap(m);return 0;}
static int insertItem32(NSMenu *m,NSString *s,unsigned after,UInt32 attrs,UInt32 command){
 if(!m)return -50;
 // ZonicLib's kInsertAtEnd is a MenuItemIndex sentinel, not a literal row.
 if(after==0x7fff)after=(unsigned)m.numberOfItems;
 if(after>m.numberOfItems)return -50;
 NSMenuItem *item=(attrs&0x40)?NSMenuItem.separatorItem:[[[NSMenuItem alloc]initWithTitle:s?:@"" action:NULL keyEquivalent:@""]autorelease];
 item.tag=command;item.enabled=!(attrs&1);[m insertItem:item atIndex:after];return 0;}
static int deleteItems32(NSMenu *m,unsigned first,unsigned count){
 if(!m||!first||first-1+count>m.numberOfItems)return -50;while(count--)[m removeItemAtIndex:first-1];return 0;}
static int copyMenuText32(NSMenu *m,unsigned index,g32 *out){
 if(!out||!index||index>m.numberOfItems)return -50;*out=hobj_wrap([[m itemAtIndex:index-1].title copy]);return 0;}
static void menuDispose32(NSMenu *m){[m release];}
static void menuOn32(NSMenu *m,int i){if(i>0&&i<=m.numberOfItems)[m itemAtIndex:i-1].enabled=YES;}
static void menuOff32(NSMenu *m,int i){if(i>0&&i<=m.numberOfItems)[m itemAtIndex:i-1].enabled=NO;}
static int barHeight32(void){return NSStatusBar.systemStatusBar.thickness;}
static void inset32(short *r,short dx,short dy){r[0]+=dy;r[1]+=dx;r[2]-=dy;r[3]-=dx;}
static void offset32(short *r,short dx,short dy){r[0]+=dy;r[1]+=dx;r[2]+=dy;r[3]+=dx;}
static int empty32(short *r){return r[2]<=r[0]||r[3]<=r[1];}
static void union32(short *a,short *b,short *out){
 if(empty32(a)){memmove(out,b,8);return;}if(empty32(b)){memmove(out,a,8);return;}
 for(int i=0;i<4;i++)out[i]=i<2?MIN(a[i],b[i]):MAX(a[i],b[i]);
}
static void mapRect32(short *r,short *src,short *dst){
 for(int i=0;i<4;i++){int j=i%2,span=src[j+2]-src[j];if(span)r[i]=dst[j]+lrint((r[i]-src[j])*(double)(dst[j+2]-dst[j])/span);}
}
static int dimensions32(NSString *s,int font,int state,int wrap,short *bounds,short *baseline){
 if(!s||!bounds)return -50;NSFont *f=[NSFont systemFontOfSize:font==1?NSFont.smallSystemFontSize:NSFont.systemFontSize];
 NSRect r=[s boundingRectWithSize:NSMakeSize(wrap?MAX(bounds[1],1):32767,32767) options:NSStringDrawingUsesLineFragmentOrigin attributes:@{NSFontAttributeName:f}];
 bounds[0]=ceil(r.size.height);bounds[1]=ceil(r.size.width);if(baseline)*baseline=ceil(f.ascender);return 0;
}
static void date32(UInt32 *t){if(t)*t=(UInt32)(CFAbsoluteTimeGetCurrent()+kCFAbsoluteTimeIntervalSince1904);}
static int dialogTest32(NSWindow *w,g32 h,g32 rect,g32 out){
 if(gcall(host_lookup("_SetAutomaticControlDragTrackingEnabledForWindow"),2,h,1)||!w.contentView.registeredDraggedTypes.count)return 1;
 if(gcall(host_lookup("_SetAutomaticControlDragTrackingEnabledForWindow"),2,h,0)||w.contentView.registeredDraggedTypes.count)return 2;
 g32 menu=gcalloc(1,4);
 if(gcall(host_lookup("_CreateNewMenu"),3,128,0,menu))return 3;
 if(gcall(host_lookup("_InsertMenuItemTextWithCFString"),5,U32AT(menu),hobj_wrap(@"Graphics"),0,0,1))return 4;
 if(gcall(host_lookup("_CreatePopupButtonControl"),9,h,rect,0,0,1,0,0,0,out))return 5;
 if(gcall(host_lookup("_SetControlData"),5,U32AT(out),0,'mhan',4,menu))return 6;
 NSPopUpButton *v=hobj_unwrap(U32AT(out));if(![v.titleOfSelectedItem isEqualToString:@"Graphics"])return 7;
 // Zonic populates an attached empty menu using kInsertAtEnd (0x7fff).
 g32 pop=U32AT(out),menuRef=U32AT(menu);
 if(gcall(host_lookup("_DeleteMenuItems"),3,menuRef,1,1))return 21;
 for(NSString *item in @[@"English",@"French"]){
  if(gcall(host_lookup("_InsertMenuItemTextWithCFString"),5,menuRef,hobj_wrap(item),0x7fff,0,0))return 22;
 }
 for(int idx=2;idx>=1;--idx){
  gcall(host_lookup("_SetControl32BitValue"),2,pop,idx);
  if(gcall(host_lookup("_GetControl32BitValue"),1,pop)!=(unsigned)idx||![v.titleOfSelectedItem isEqualToString:idx==1?@"English":@"French"])return 23;
 }
 short *b=G2H(rect);short orig[]={0,0,50,100};memcpy(b,orig,8);
 gcall(host_lookup("_InsetRect"),3,rect,3,2);if(b[0]!=2||b[1]!=3||b[2]!=48||b[3]!=97)return 8;
 if(gcall(host_lookup("_GetThemeTextDimensions"),6,hobj_wrap(@"Graphics"),0,0,0,rect,0)||!b[0]||!b[1])return 9;
 puts("Dialog: drag registration, menu insertion, popup binding, rect and text measurement passed");return 0;
}
