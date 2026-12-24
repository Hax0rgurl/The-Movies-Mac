// IndirectX uses Carbon class 6/0x230000 windows as offscreen targets.
// Represent those drawables by per-context color and depth attachments,
// without ordering auxiliary Cocoa windows in front of the studio.
#import <OpenGL/glext.h>
extern int movies_target32(NSWindow *);
struct rt32 {
 CGLContextObj ctx;
 GLuint fbo,rgba,depth; GLsizei width,height;g32 port;
 struct rt32 *next;
};
static struct rt32 *targets32;
static struct rt32 *lookup_rt32(CGLContextObj c){
 for(struct rt32 *t=targets32;t;t=t->next)if(t->ctx==c)return t;
 return NULL;
}
static void free_rt32(struct rt32 *t){
 glBindFramebufferEXT(GL_FRAMEBUFFER_EXT,0);
 glDeleteFramebuffersEXT(1,&t->fbo);
 glDeleteRenderbuffersEXT(1,&t->rgba);
 glDeleteRenderbuffersEXT(1,&t->depth);
 free(t);
}
static void drop_rt32(CGLContextObj c){
 for(struct rt32 **p=&targets32;*p;p=&(*p)->next)if((*p)->ctx==c){
  CGLContextObj old=CGLGetCurrentContext();
  struct rt32 *t=*p;*p=t->next;
  if(!CGLSetCurrentContext(c)){free_rt32(t);CGLSetCurrentContext(old);}else free(t);
  return;
 }
}
static int attach_rt32(CGLContextObj c,g32 port,NSSize size){
 GLsizei w=(GLsizei)size.width,h=(GLsizei)size.height;
 if(w<1||h<1||w>8192||h>8192)return 0;
 struct rt32 *t=lookup_rt32(c);
 if(t&&t->width==w&&t->height==h&&t->port==port)return 1;
 drop_rt32(c);
 t=calloc(1,sizeof *t);if(!t)return 0;
 CGLContextObj old=CGLGetCurrentContext();
 if(CGLSetCurrentContext(c)){free(t);return 0;}
 t->ctx=c;t->width=w;t->height=h;t->port=port;
 glGenFramebuffersEXT(1,&t->fbo);glBindFramebufferEXT(GL_FRAMEBUFFER_EXT,t->fbo);
 glGenRenderbuffersEXT(1,&t->rgba);glBindRenderbufferEXT(GL_RENDERBUFFER_EXT,t->rgba);
 glRenderbufferStorageEXT(GL_RENDERBUFFER_EXT,GL_RGBA8,w,h);
 glFramebufferRenderbufferEXT(GL_FRAMEBUFFER_EXT,GL_COLOR_ATTACHMENT0_EXT,GL_RENDERBUFFER_EXT,t->rgba);
 glGenRenderbuffersEXT(1,&t->depth);glBindRenderbufferEXT(GL_RENDERBUFFER_EXT,t->depth);
 glRenderbufferStorageEXT(GL_RENDERBUFFER_EXT,GL_DEPTH24_STENCIL8_EXT,w,h);
 glFramebufferRenderbufferEXT(GL_FRAMEBUFFER_EXT,GL_DEPTH_ATTACHMENT_EXT,GL_RENDERBUFFER_EXT,t->depth);
 glFramebufferRenderbufferEXT(GL_FRAMEBUFFER_EXT,GL_STENCIL_ATTACHMENT_EXT,GL_RENDERBUFFER_EXT,t->depth);
 glBindRenderbufferEXT(GL_RENDERBUFFER_EXT,0);
 glReadBuffer(GL_COLOR_ATTACHMENT0_EXT);glDrawBuffer(GL_COLOR_ATTACHMENT0_EXT);
 glViewport(0,0,w,h);
 GLenum status=glCheckFramebufferStatusEXT(GL_FRAMEBUFFER_EXT);
 if(verbose||status!=GL_FRAMEBUFFER_COMPLETE_EXT)fprintf(stderr,"Studio32 offscreen %dx%d status %#x GL %#x\n",w,h,status,status==GL_FRAMEBUFFER_COMPLETE_EXT?0:glGetError());
 if(status==GL_FRAMEBUFFER_COMPLETE_EXT){t->next=targets32;targets32=t;}
 else free_rt32(t);
 CGLSetCurrentContext(old);
 return status==GL_FRAMEBUFFER_COMPLETE_EXT;
}
static GLenum rt_buffer32(GLenum mode){
 if((mode==GL_FRONT||mode==GL_BACK||mode==GL_FRONT_AND_BACK)&&lookup_rt32(CGLGetCurrentContext()))return GL_COLOR_ATTACHMENT0_EXT;
 return mode;
}
static void read_rt32(GLenum mode){glReadBuffer(rt_buffer32(mode));}
static void draw_rt32(GLenum mode){glDrawBuffer(rt_buffer32(mode));}
static void copy_rt32(GLenum target,GLint level,GLenum fmt,GLint x,GLint y,GLsizei w,GLsizei h,GLint border){
 glCopyTexImage2D(target,level,fmt,x,y,w,h,border);
 static unsigned copies;
 if(verbose&&lookup_rt32(CGLGetCurrentContext())&&copies++<10)
  LOG("Studio32 offscreen copy %dx%d target %#x\n",w,h,target);
}
// AGL's surface-to-texture path has independent source and destination
// contexts. Preserve the calling context and client pixel-store settings.
static int surface_texture32(CGLContextObj dest,GLenum target,GLenum format,CGLContextObj src){
 struct rt32 *t=lookup_rt32(src);
 if(!dest||!t||(target!=GL_TEXTURE_2D&&target!=GL_TEXTURE_RECTANGLE_ARB))return 0;
 CGLContextObj old=CGLGetCurrentContext();
 unsigned char *pixels=malloc((size_t)t->width*t->height*4);
 if(!pixels)return 0;
 int ok=0;
 if(!CGLSetCurrentContext(src)){
  glPushClientAttrib(GL_CLIENT_PIXEL_STORE_BIT);
  glPixelStorei(GL_PACK_ALIGNMENT,1);glPixelStorei(GL_PACK_ROW_LENGTH,0);
  glPixelStorei(GL_PACK_SKIP_PIXELS,0);glPixelStorei(GL_PACK_SKIP_ROWS,0);
  glReadPixels(0,0,t->width,t->height,GL_RGBA,GL_UNSIGNED_BYTE,pixels);
  glPopClientAttrib();
  if(!CGLSetCurrentContext(dest)){
   glPushClientAttrib(GL_CLIENT_PIXEL_STORE_BIT);
   glPixelStorei(GL_UNPACK_ALIGNMENT,1);glPixelStorei(GL_UNPACK_ROW_LENGTH,0);
   glPixelStorei(GL_UNPACK_SKIP_PIXELS,0);glPixelStorei(GL_UNPACK_SKIP_ROWS,0);
   glTexImage2D(target,0,format,t->width,t->height,0,GL_RGBA,GL_UNSIGNED_BYTE,pixels);
   glPopClientAttrib();
   GLint width=0;glGetTexLevelParameteriv(target,0,GL_TEXTURE_WIDTH,&width);ok=width==t->width;
   static unsigned reports;
   if(verbose&&reports++<10)LOG("Studio32 surface %dx%d target %#x uploaded %d\n",t->width,t->height,target,ok);
  }
 }
 CGLSetCurrentContext(old);free(pixels);return ok;
}
