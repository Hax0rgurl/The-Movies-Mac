// The guest supplies FSSpec (vRefNum, parent ID, Str63). Verify names and
// parent IDs before resolving against the current application bundle.
static NSString *iconPath32(uint8_t *spec){
 if(!spec||spec[6]>63||!spec[6])return nil;
 int16_t vol;uint32_t parent;memcpy(&vol,spec,2);memcpy(&parent,spec+2,4);
 NSString *name=pasText32(spec+6);if([name containsString:@"/"])return nil;
 NSString *p=[NSString stringWithFormat:@"/.vol/%u/%u/%@",(unsigned)(uint16_t)vol,parent,name];
 if([NSFileManager.defaultManager fileExistsAtPath:p])return p;
 if(!g_argv)return nil;
 p=[NSString stringWithUTF8String:G2H(U32AT(g_argv))];
 while(p.length>1){
  if([name isEqual:p.lastPathComponent]){
   FSRef ref;FSCatalogInfo ci;
   if(!FSPathMakeRef((UInt8*)p.fileSystemRepresentation,&ref,NULL)&&!FSGetCatalogInfo(&ref,kFSCatInfoVolume|kFSCatInfoParentDirID,&ci,NULL,NULL,NULL)&&ci.volume==vol&&ci.parentDirID==parent)return p;
  }
  p=p.stringByDeletingLastPathComponent;
 }
 return nil;
}
static int iconFile32(uint8_t *spec,g32 *out,short *label){
 if(!out)return -50;*out=0;NSString *p=iconPath32(spec);
 if(!p)return -43;
 NSImage *image=[NSWorkspace.sharedWorkspace iconForFile:p];
 if(!image)return -192;
 if(label){NSNumber *v=nil;[[NSURL fileURLWithPath:p]getResourceValue:&v forKey:NSURLLabelNumberKey error:NULL];*label=v.shortValue;}
 *out=hobj_wrap([image retain]);return 0;
}
static int iconKind32(short vol,unsigned creator,unsigned kind,g32 *out){
 if(!out)return -50;
 NSImage *image=[NSWorkspace.sharedWorkspace iconForFileType:NSFileTypeForHFSTypeCode(kind)];
 *out=hobj_wrap([image retain]);return image?0:-192;
}
static int acquireIcon32(NSImage *i){if(!i)return -50;[i retain];return 0;}
static int releaseIcon32(NSImage *i){if(!i)return -50;[i release];return 0;}
static int iconPlot32(short *b,short alignment,short transform,unsigned flags,NSImage *i){
 if(!b||!i)return -50;
 struct port *p=port_of(currentPort);if(!p)return -50;
 g32 ctx=0;int e=beginCG32(currentPort,&ctx);if(e)return e;
 CGContextRef c=hobj_unwrap(ctx);CGImageRef img=[i CGImageForProposedRect:NULL context:nil hints:nil];
 if(img)CGContextDrawImage(c,box32(b,p->h),img);
 endCG32(currentPort,&ctx);return img?0:-192;
}
static int infoIcon32(const FSRef *ref,unsigned n,const UniChar *name,unsigned mask,const void *info,unsigned flags,g32 *out,short *label){
 if(!ref||!out)return -50;
 *out=0;UInt8 path[4096];int err=FSRefMakePath(ref,path,sizeof path);if(err)return err;
 NSString *p=[NSFileManager.defaultManager stringWithFileSystemRepresentation:(char*)path length:strlen((char*)path)];
 NSImage *img=[NSWorkspace.sharedWorkspace iconForFile:p];if(!img)return -192;
 if(label){NSNumber *v=nil;[[NSURL fileURLWithPath:p]getResourceValue:&v forKey:NSURLLabelNumberKey error:NULL];*label=v.shortValue;}
 *out=hobj_wrap([img retain]);return 0;
}
// Encode the actual AppKit file icon as an icns family with a PNG member.
static int family32(NSImage *img,unsigned selector,g32 *out){
 if(!img||!out)return -50;
 *out=0;NSBitmapImageRep *bitmap=[[[NSBitmapImageRep alloc]initWithBitmapDataPlanes:NULL pixelsWide:128 pixelsHigh:128 bitsPerSample:8 samplesPerPixel:4 hasAlpha:YES isPlanar:NO colorSpaceName:NSDeviceRGBColorSpace bytesPerRow:0 bitsPerPixel:0]autorelease];
 if(!bitmap)return -108;
 [NSGraphicsContext saveGraphicsState];NSGraphicsContext.currentContext=[NSGraphicsContext graphicsContextWithBitmapImageRep:bitmap];
 [img drawInRect:NSMakeRect(0,0,128,128)];
 [NSGraphicsContext restoreGraphicsState];
 NSData *png=[bitmap representationUsingType:NSBitmapImageFileTypePNG properties:@{}];if(!png.length)return -192;
 uint32_t n=(uint32_t)png.length+16;
 g32 h=gcalloc(1,4);U32AT(h)=gmalloc(n);uint32_t *p=G2H(U32AT(h));
 p[0]=htonl('icns');p[1]=htonl(n);p[2]=htonl('ic07');p[3]=htonl(n-8);
 memcpy(p+4,png.bytes,png.length);*out=h;return 0;
}
static int readFamily32(const FSRef *ref,g32 *out){
 g32 img=0;int e=infoIcon32(ref,0,NULL,0,NULL,0,&img,NULL);if(e)return e;
 NSImage *image=hobj_unwrap(img);e=family32(image,~0u,out);[image release];return e;
}
static int familyData32(g32 *h,uint32_t kind,g32 *out){
 if(!h||!*h||!out||gmalloc_size(*h)<8)return -50;
 uint8_t *p=G2H(*h);uint32_t len=ntohl(((uint32_t*)p)[1]);if(len>gmalloc_size(*h))return -50;
 for(uint32_t i=8;i+8<=len;){
  uint32_t k,n;memcpy(&k,p+i,4);memcpy(&n,p+i+4,4);n=ntohl(n);
  if(n<8||n>len-i)return -50;
  if(ntohl(k)==kind){g32 addr=gmalloc(n-8);memcpy(G2H(addr),p+i+8,n-8);if(*out)gfree(*out);*out=addr;return 0;}
  i+=n;
 }
 return -192;
}
static int iconTest32(NSWindow *w,g32 rect,g32 out){
 NSString *app=@"/Applications/The Movies - Superstar Edition/The Movies - Superstar.app";
 FSRef ref;FSCatalogInfo ci;
 if(FSPathMakeRef((const UInt8*)app.fileSystemRepresentation,&ref,NULL)||FSGetCatalogInfo(&ref,kFSCatInfoVolume|kFSCatInfoParentDirID,&ci,NULL,NULL,NULL))return 1;
 g32 fs=gcalloc(1,sizeof ref);memcpy(G2H(fs),&ref,sizeof ref);
 if(gcall(host_lookup("_GetIconRefFromFileInfo"),8,fs,0,0,0,0,0,out,0)||!U32AT(out))return 7;
 g32 fam=gcalloc(1,4),chunk=gcalloc(1,4);
 if(gcall(host_lookup("_IconRefToIconFamily"),3,U32AT(out),~0u,fam)||gcall(host_lookup("_GetIconFamilyData"),3,U32AT(fam),'ic07',chunk)||!U32AT(chunk))return 8;
 gcall(host_lookup("_DisposeHandle"),1,U32AT(fam));gcall(host_lookup("_DisposeHandle"),1,chunk);gfree(fam);
 gcall(host_lookup("_ReleaseIconRef"),1,U32AT(out));gfree(fs);
 g32 spec=gcalloc(1,70);uint8_t *v=G2H(spec);
 if((int)gcall(host_lookup("_GetIconRefFromFile"),3,spec,out,0)!=-43)return 2;
 memcpy(v,&ci.volume,2);memcpy(v+2,&ci.parentDirID,4);
 CFStringGetPascalString((CFStringRef)app.lastPathComponent,v+6,64,kCFStringEncodingMacRoman);
 g_argv=gcalloc(2,4);U32AT(g_argv)=guest_cstr(app.fileSystemRepresentation);
 if(gcall(host_lookup("_GetIconRefFromFile"),3,spec,out,0)||!U32AT(out))return 3;
 g32 image=U32AT(out);if(gcall(host_lookup("_AcquireIconRef"),1,image))return 4;
 usePort32(w);put_rect(rect,0,0,64,64);
 if(gcall(host_lookup("_PlotIconRef"),5,rect,0,0,0,image))return 5;
 struct port *p=port_of(currentPort);int pixels=0;
 for(int y=4;y<64;y++)for(int x=4;x<64;x++)if(U32AT(p->buf+y*p->rb+4*x))pixels++;
 if(!pixels)return 6;
 gcall(host_lookup("_ReleaseIconRef"),1,image);gcall(host_lookup("_ReleaseIconRef"),1,image);setPort32(0);
 puts("Icons: invalid spec, installed app lookup, retain, drawing and release passed");return 0;
}
