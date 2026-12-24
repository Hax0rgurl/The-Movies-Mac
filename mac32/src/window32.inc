#import <Carbon/Carbon.h>
@interface MoviesHostWindow : NSWindow {
@public UInt32 kind,attrs;
 NSMutableDictionary *properties;
 HIObjectRef target;
 BOOL carbonKey;

}
@end
// AGL fullscreen uses the guest's own display, anchored at (0,0).
// AppKit can place the backing window anywhere on the real desktop.
static MoviesHostWindow *surface32;
void bind_surface32(NSView *view){
 if(NSThread.isMainThread&&[view.window isKindOfClass:MoviesHostWindow.class]&&
    ((MoviesHostWindow*)view.window)->kind==13)surface32=(MoviesHostWindow*)view.window;
}
CGRect physical_surface32(void){
 if(!NSThread.isMainThread||!surface32)return CGRectNull;
 NSRect f=[surface32 contentRectForFrameRect:surface32.frame];
 return CGRectMake(NSMinX(f),NSMaxY(NSScreen.screens.firstObject.frame)-NSMaxY(f),NSWidth(f),NSHeight(f));
}
CGPoint guest_mouse32(CGPoint p){
 CGRect f=physical_surface32();
 if(!CGRectIsNull(f)){p.x-=f.origin.x;p.y-=f.origin.y;}
 return p;
}
@implementation MoviesHostWindow
-(BOOL)canBecomeKeyWindow{return kind==13||[super canBecomeKeyWindow];}
-(BOOL)canBecomeMainWindow{return kind==13||[super canBecomeMainWindow];}
-(void)dealloc { if(surface32==self)surface32=nil; [properties release];if(target)CFRelease(target);[super dealloc]; }
@end
static __thread g32 currentPort;
static int newWindow32(UInt32 kind,UInt32 attrs,const short *b,g32 *out){
 if(!b||!out||b[3]<b[1]||b[2]<b[0]||((b[3]==b[1]||b[2]==b[0])&&kind!=13))return -50;
 CGFloat top=NSScreen.screens.firstObject.frame.size.height;
 NSRect rect=NSMakeRect(b[1],top-b[2],b[3]-b[1],b[2]-b[0]);
 NSUInteger style=NSWindowStyleMaskTitled;
 if(attrs&1)style|=NSWindowStyleMaskClosable;
 if(attrs&8)style|=NSWindowStyleMaskMiniaturizable;
 if(attrs&16)style|=NSWindowStyleMaskResizable;
 if(kind==13)style=NSWindowStyleMaskBorderless;
 MoviesHostWindow *w=[[MoviesHostWindow alloc]initWithContentRect:rect styleMask:style backing:NSBackingStoreBuffered defer:NO];
 if(!w)return -108;
 if(kind==13)w.acceptsMouseMovedEvents=YES;
 w.releasedWhenClosed=NO;w->kind=kind;w->attrs=attrs;
 w->properties=[NSMutableDictionary new];
 w.contentView=[[[NSQuickDrawView alloc]initWithFrame:NSMakeRect(0,0,rect.size.width,rect.size.height)] autorelease];
 *out=hobj_wrap(w);
 LOG("Window32: created AppKit window %.0fx%.0f class %u\n",rect.size.width,rect.size.height,kind);return 0;
}
static int custom32(const void *spec,UInt32 kind,UInt32 attrs,const short *bounds,g32 *out){
 if(!spec||!bounds||!out)return -50;
 LOG("Custom32 class %u rect %d %d %d %d\n",kind,bounds[0],bounds[1],bounds[2],bounds[3]);
 return newWindow32(kind,attrs,bounds,out);
}
int movies_target32(NSWindow *w){
 if(![w isKindOfClass:MoviesHostWindow.class])return 0;
 MoviesHostWindow *win=(MoviesHostWindow*)w;return win->kind==6&&win->attrs==0x230000;
}
static void show32(NSWindow *w){if(!movies_target32(w))[w makeKeyAndOrderFront:nil];}
static void setWTitle32(NSWindow *w,const unsigned char *title){
 if(w&&title)w.title=[[[NSString alloc]initWithBytes:title+1 length:title[0] encoding:NSMacOSRomanStringEncoding] autorelease]?:@"";
}
static void hide32(NSWindow *w){[w orderOut:nil];}
static void dispose32(NSWindow *w){if(w==surface32)surface32=nil;[w close];[w release];}
static void setPort32(g32 p){currentPort=p;}
static void getPort32(g32 *out){if(out)*out=currentPort;}
static g32 winPort32(NSWindow *w){return [(NSQuickDrawView*)w.contentView qdPort];}
NSView *moviePortView(g32 port){
 if(port){struct port *p=port_of(port);return p?p->view:nil;}
 for(NSWindow *w in NSApp.orderedWindows)if([w isKindOfClass:MoviesHostWindow.class]&&((MoviesHostWindow*)w)->kind==13&&w.contentView.bounds.size.width>1)return w.contentView;
 return nil;
}
static void usePort32(NSWindow *w){currentPort=winPort32(w);}
static short *winRect32(NSWindow *w,short *r){NSSize s=w.contentView.bounds.size;r[0]=r[1]=0;r[2]=s.height;r[3]=s.width;return r;}
static int title32(NSWindow *w,NSString *s){w.title=s?:@"";return 0;}
static int visible32(NSWindow *w){return w.visible;}
static int active32(NSWindow *w){return w.isKeyWindow;}
static int root32(NSWindow *w,g32 *out){if(out)*out=hobj_wrap(w.contentView);return 0;}
static int attrs32(MoviesHostWindow *w,UInt32 *out){if(!w||!out)return -50;*out=w->attrs;return 0;}
static int kind32(MoviesHostWindow *w,UInt32 *out){if(!w||!out)return -50;*out=w->kind;return 0;}
static NSNumber *key32(UInt32 a,UInt32 b){return @(((uint64_t)a<<32)|b);}
static int put32(MoviesHostWindow *w,UInt32 a,UInt32 b,UInt32 n,void *src){
 if(!w||!src)return -50;w->properties[key32(a,b)]=[NSData dataWithBytes:src length:n];return 0;
}
static int read32(MoviesHostWindow *w,UInt32 a,UInt32 b,UInt32 n,UInt32 *actual,void *dst){
 if(!w)return -50;NSData *d=w->properties[key32(a,b)];if(!d)return -5604;
 if(actual)*actual=d.length;if(dst)memcpy(dst,d.bytes,MIN(n,d.length));return 0;
}
static int size32(MoviesHostWindow *w,UInt32 a,UInt32 b,UInt32 *n){return read32(w,a,b,0,n,NULL);}
static int remove32(MoviesHostWindow *w,UInt32 a,UInt32 b){if(!w)return -50;[w->properties removeObjectForKey:key32(a,b)];return 0;}
#include "windows_batch.inc"
static struct hfn windowAPI[]={
 G("_SetWTitle",setWTitle32,"v:op"),G("_CreateNewWindow",newWindow32,"i:uupp"),G("_ShowWindow",show32,"v:o"),G("_SelectWindow",show32,"v:o"),
 G("_HideWindow",hide32,"v:o"),G("_DisposeWindow",dispose32,"v:o"),G("_SetWindowTitleWithCFString",title32,"i:oo"),
 G("_GetWindowPort",winPort32,"u:o"),G("_GetWindowPortBounds",winRect32,"p:op"),G("_SetPortWindowPort",usePort32,"v:o"),
 G("_GetPort",getPort32,"v:p"),G("_SetPort",setPort32,"v:u"),G("_IsWindowVisible",visible32,"b:o"),G("_IsWindowActive",active32,"b:o"),
 G("_GetRootControl",root32,"i:op"),G("_CreateRootControl",root32,"i:op"),G("_GetWindowClass",kind32,"i:op"),
 G("_GetWindowAttributes",attrs32,"i:op"),G("_SetWindowProperty",put32,"i:ouuup"),G("_GetWindowProperty",read32,"i:ouuupp"),
 G("_RemoveWindowProperty",remove32,"i:ouu"),G("_GetWindowPropertySize",size32,"i:ouup"),G("_GetWindowEventTarget",target32,"o:o")
};
