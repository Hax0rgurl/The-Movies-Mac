static int best32(NSView *v,short *rect,short *baseline){
 if(!v||!rect)return -50;
 NSSize z=v.fittingSize;
 if([v isKindOfClass:NSControl.class]){NSSize cell=[[(NSControl*)v cell] cellSize];z.width=MAX(z.width,cell.width);z.height=MAX(z.height,cell.height);}
 if(z.width<=0)z.width=NSWidth(v.frame);
 if(z.height<=0)z.height=NSHeight(v.frame);
 rect[0]=rect[1]=0;rect[2]=MIN(32767,ceil(z.height));rect[3]=MIN(32767,ceil(z.width));
 if(baseline)*baseline=-lrint(v.lastBaselineOffsetFromBottom);
 return 0;
}
static int redrawRegion32(NSView *v,g32 region,int on){
 if(!v)return -50;
 if(!region||!on)v.needsDisplay=on;
 else [v setNeedsDisplayInRect:box32(G2H(U32AT(region)+2),NSHeight(v.bounds))];return 0;
}
static void highlight32(id v,int part){
 if([v respondsToSelector:@selector(setEnabled:)])[v setEnabled:part!=255];
 if([v respondsToSelector:@selector(highlight:)])[(NSButton*)v highlight:part!=0&&part!=255];
}
static id menuItem32(NSMenu *m,unsigned i){return i&&i<=m.numberOfItems?[m itemAtIndex:i-1]:nil;}
static int mput32(NSMenu *m,unsigned i,UInt32 a,UInt32 b,UInt32 n,void *src){return setProp32(menuItem32(m,i),a,b,n,src);}
static int mget32(NSMenu *m,unsigned i,UInt32 a,UInt32 b,UInt32 n,UInt32 *count,void *dst){return prop32(menuItem32(m,i),a,b,n,count,dst);}
static int msize32(NSMenu *m,unsigned i,UInt32 a,UInt32 b,UInt32 *n){return mget32(m,i,a,b,0,n,NULL);}
static int mremove32(NSMenu *m,unsigned i,UInt32 a,UInt32 b){return unprop32(menuItem32(m,i),a,b);}
static int command32(NSMenu *m,unsigned command,BOOL on){if(!m)m=NSApp.mainMenu;
 for(NSMenuItem *item in m.itemArray){
 if(item.tag==command){item.enabled=on;return 0;}
 if(item.submenu&&!command32(item.submenu,command,on))return 0;}return -5620;}
static int enableCmd32(NSMenu *m,unsigned c){return command32(m,c,YES);}
static int disableCmd32(NSMenu *m,unsigned c){return command32(m,c,NO);}
static int sheet32(NSWindow *sheet,NSWindow *parent){if(!sheet||!parent)return -50;[parent beginSheet:sheet completionHandler:nil];return 0;}
static int unsheet32(NSWindow *sheet){if(!sheet.sheetParent)return -50;[sheet.sheetParent endSheet:sheet];return 0;}
static NSWindow *nextWindow32(NSWindow *w){NSArray *list=NSApp.orderedWindows;NSUInteger idx=[list indexOfObject:w];return idx!=NSNotFound&&idx+1<list.count?list[idx+1]:nil;}
static NSWindow *classWindow32(unsigned kind,int visible){
 for(MoviesHostWindow *w in NSApp.windows)if([w isKindOfClass:MoviesHostWindow.class]&&(!visible||w.visible)&&(kind==0xffffffff||w->kind==kind))return w;return nil;}
static __thread uint16_t fg32[3],bg32[3]={65535,65535,65535};
static void rgbfg32(void *p){memcpy(fg32,p,6);}
static void rgbbg32(void *p){memcpy(bg32,p,6);}
static void readfg32(void *p){memcpy(p,fg32,6);}
static void readbg32(void *p){memcpy(p,bg32,6);}
static void fore32(int col){
 fg32[0]=(col==30||col==205||col==137||col==33)?65535:0;
 fg32[1]=(col==30||col==341||col==273||col==33)?65535:0;
 fg32[2]=(col==30||col==409||col==273||col==137)?65535:0;}
static __thread uint8_t penBits[8]={255,255,255,255,255,255,255,255},backBits[8];
static void setPen32(void *p){if(p)memcpy(penBits,p,8);}
static void setBack32(void *p){if(p)memcpy(backBits,p,8);}
static void *pattern32(uint8_t *p,int a,int b){if(p)for(int i=0;i<8;i++)p[i]=(i&1)?b:a;return p;}
static void *black32(void *p){return pattern32(p,255,255);}
static void *white32(void *p){return pattern32(p,0,0);}
static void *gray32(void *p){return pattern32(p,0xaa,0x55);}
static void *dark32(void *p){return pattern32(p,0x77,0xdd);}
static void *light32(void *p){return pattern32(p,0x88,0x22);}
static uint32_t pixel32(const uint16_t *c){return 0xff000000u|((c[0]>>8)<<16)|(c[1]&0xff00)|(c[2]>>8);}
static void fill32(short *r,const uint16_t *c){
 struct port *p=port_of(currentPort);if(!p||!p->buf||!r)return;
 uint32_t ink=pixel32(fg32),paper=pixel32(bg32);uint8_t *bits=c==fg32?penBits:backBits;
 for(int y=MAX(0,r[0]);y<MIN(p->h,r[2]);y++){
  uint32_t *dst=G2H(p->buf+y*p->rb);
  for(int x=MAX(0,r[1]);x<MIN(p->w,r[3]);x++)dst[x]=(bits[y&7]&(0x80>>(x&7)))?ink:paper;
 }
}
static void erase32(short *r){fill32(r,bg32);}
static void paint32(short *r){fill32(r,fg32);}
static int beginCG32(g32 port,g32 *out){
 struct port *p=port_of(port);if(!p||!out)return -50;
 CGColorSpaceRef cs=CGColorSpaceCreateDeviceRGB();
 CGContextRef c=CGBitmapContextCreate(G2H(p->buf),p->w,p->h,8,p->rb,cs,kCGBitmapByteOrder32Little|kCGImageAlphaNoneSkipFirst);
 CGColorSpaceRelease(cs);if(!c)return -108;*out=hobj_wrap((void*)c);return 0;}
static int endCG32(g32 port,g32 *out){if(!port_of(port)||!out||!*out)return -50;
 CGContextRef c=hobj_unwrap(*out);CGContextFlush(c);CGContextRelease(c);*out=0;return 0;}
static int layoutTest32(NSWindow *w,g32 handle,g32 rect,g32 out){
 short b[]={10,10,40,180};memcpy(G2H(rect),b,8);
 if(gcall(host_lookup("_CreatePushButtonControl"),4,handle,rect,hobj_wrap(@"Resolution"),out))return 1;
 g32 button=U32AT(out);if(gcall(host_lookup("_GetBestControlRect"),3,button,rect,0)||U16AT(rect+6)<30)return 2;
 g32 m=hobj_wrap([[NSMenu alloc]initWithTitle:@"Test"]);insertItem32(hobj_unwrap(m),@"Options",0,0,8);
 if(gcall(host_lookup("_SetMenuItemProperty"),6,m,1,4,5,8,rect))return 3;
 g32 dst=gcalloc(1,8);
 if(gcall(host_lookup("_GetMenuItemProperty"),7,m,1,4,5,8,out,dst)||U32AT(out)!=8||memcmp(G2H(rect),G2H(dst),8))return 4;
 [((NSMenu*)hobj_unwrap(m)) release];
 g32 port=gcall(host_lookup("_GetWindowPort"),1,handle);
 if(!port||gcall(host_lookup("_QDBeginCGContext"),2,port,out)||!U32AT(out))return 5;
 if(gcall(host_lookup("_QDEndCGContext"),2,port,out)||U32AT(out))return 6;
 setPort32(port);put_rect(rect,0,0,3,3);fore32(205);gcall(host_lookup("_PaintRect"),1,rect);
 if(U32AT(port_of(port)->buf)!=0xffff0000)return 7;
 gcall(host_lookup("_EraseRect"),1,rect);if(U32AT(port_of(port)->buf)!=0xffffffff)return 8;setPort32(0);
 puts("Layout: intrinsic button size, menu data roundtrip, CoreGraphics context, paint/erase pixels passed");return 0;
}
