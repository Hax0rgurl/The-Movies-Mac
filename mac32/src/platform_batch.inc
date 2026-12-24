// Guest 68k-aligned GDevice and PixMap handles. Preserve actual display IDs.
static uint32_t nDisplays32;
static CGDirectDisplayID displays32[32];
static g32 devices32[32];
static void screens32(void){
 if(nDisplays32)return;
 if(CGGetActiveDisplayList(32,displays32,&nDisplays32)!=kCGErrorSuccess)return;
 for(int i=(int)nDisplays32-1;i>=0;i--){
  g32 slot=gcalloc(1,4+68+4+50),g=slot+4,pm=g+72;
  devices32[i]=slot;U32AT(slot)=g;U32AT(g+68)=pm;
  U16AT(g+2)=i;U16AT(g+4)=2;U16AT(g+20)=0x8000|0x2000|(i?0:0x0800);
  g32 a=g+68;memcpy(G2H(g+22),&a,4);
  if((unsigned)i+1<nDisplays32)memcpy(G2H(g+30),devices32+i+1,4);
  CGRect f=CGDisplayBounds(displays32[i]);
  put_rect(g+34,CGRectGetMinY(f),CGRectGetMinX(f),CGRectGetMaxY(f),CGRectGetMaxX(f));
  memcpy(G2H(pm+6),G2H(g+34),8);U16AT(pm+30)=16;U16AT(pm+32)=32;U16AT(pm+34)=3;U16AT(pm+36)=8;
 }
}
static g32 first32(void){screens32();return devices32[0];}
static g32 firstScreen32(int active){return first32();}
static g32 nextDevice32(g32 d){screens32();for(unsigned i=0;i+1<nDisplays32;i++)if(devices32[i]==d)return devices32[i+1];return 0;}
static g32 nextScreen32(g32 d,int active){return nextDevice32(d);}
static int deviceID32(g32 d,uint32_t *idOut,int fallback){
 screens32();if(!idOut)return -50;
 for(unsigned i=0;i<nDisplays32;i++)if(devices32[i]==d){*idOut=displays32[i];return 0;}
 if(!fallback)return -50;*idOut=CGMainDisplayID();return 0;}
static int byID32(uint32_t d,g32 *out,int fallback){
 screens32();if(!out)return -50;
 for(unsigned i=0;i<nDisplays32;i++)if(displays32[i]==d){*out=devices32[i];return 0;}
 if(!fallback)return -50;*out=first32();return 0;}
static int testAttr32(g32 d,short bit){
 uint32_t idOut;if(bit<0||bit>15||deviceID32(d,&idOut,0))return 0;
 return !!(U16AT(U32AT(d)+20)&(1u<<bit));}
static NSString *pasText32(const uint8_t *s){return s?[[[NSString alloc]initWithBytes:s+1 length:*s encoding:NSMacOSRomanStringEncoding]autorelease]:@"";}
static NSAlert *alertMake32(int type,NSString *msg,NSString *detail,uint8_t *params,int cf){
 NSAlert *a=[NSAlert new];a.messageText=msg?:@"";a.informativeText=detail?:@"";
 a.alertStyle=type==0?NSAlertStyleCritical:NSAlertStyleInformational;
 for(int i=0;i<3;i++){
  g32 value=0;if(params)memcpy(&value,params+6+4*i,4);
  if(i&&!value)continue;
  NSString *title=i==0?@"OK":i==1?@"Cancel":@"Other";
  if(value>4096&&value<0xffff0000)title=cf?hobj_unwrap(value):pasText32(G2H(value));
  NSButton *button=[a addButtonWithTitle:title?:@"OK"];objc_setAssociatedObject(button,@selector(alertStyle),@(i+1),OBJC_ASSOCIATION_RETAIN_NONATOMIC);if(i==1)button.keyEquivalent=@"\033";
 }
 return a;
}
static int alertCreate32(int type,NSString *msg,NSString *detail,uint8_t *params,g32 *out){
 if(!out)return -50;*out=hobj_wrap(alertMake32(type,msg,detail,params,1));return 0;}
static int alertRun32(NSAlert *a,void *unused,short *hit){
 if(!a)return -50;LOG("Alert32: %s %s\n",a.messageText.UTF8String,a.informativeText.UTF8String);
 NSInteger i=[a runModal]-NSAlertFirstButtonReturn;
 if(hit)*hit=i>=0&&i<(NSInteger)a.buttons.count?[objc_getAssociatedObject(a.buttons[i],@selector(alertStyle)) intValue]:0;
 [a release];return 0;}
static int alert32(int type,uint8_t *msg,uint8_t *detail,uint8_t *params,short *hit){
 return alertRun32(alertMake32(type,pasText32(msg),pasText32(detail),params,0),NULL,hit);}
static int createFile32(const FSRef *dir,UInt32 n,const UniChar *name,UInt32 flags,const uint8_t *src,FSRef *out,uint8_t *spec){
 UInt8 path[4096];if(!dir||!name||n>255||FSRefMakePath(dir,path,sizeof path))return paramErr;
 NSString *root=[[NSString stringWithUTF8String:getenv("HOME")]stringByAppendingString:@"/"];
 if(![[NSString stringWithUTF8String:(char*)path]hasPrefix:root])return permErr;
 FSCatalogInfo ci={0};if(src){memcpy(&ci,src,68);memcpy(ci.finderInfo,src+72,72);}
 FSRef ref;OSStatus e=FSCreateFileUnicode(dir,n,name,flags,src?&ci:NULL,&ref,NULL);
 if(!e&&out)*out=ref;
 if(!e&&spec){
  e=FSGetCatalogInfo(&ref,kFSCatInfoVolume|kFSCatInfoParentDirID,&ci,NULL,NULL,NULL);
  if(!e){memcpy(spec,&ci.volume,2);memcpy(spec+2,&ci.parentDirID,4);
   if(!CFStringGetPascalString((CFStringRef)[NSString stringWithCharacters:name length:n],spec+6,64,kCFStringEncodingMacRoman))spec[6]=0;}
 }
 return e;
}
static int platformTest32(void){
 g32 out=gcalloc(1,16),d=gcall(host_lookup("_DMGetFirstScreenDevice"),1,1);
 if(!d||gcall(host_lookup("_DMGetDisplayIDByGDevice"),3,d,out,0))return 1;
 if(gcall(host_lookup("_DMGetGDeviceByDisplayID"),3,U32AT(out),out+4,0)||U32AT(out+4)!=d)return 2;
 if(!gcall(host_lookup("_DMGetGDeviceByDisplayID"),3,0,out+4,0))return 3;
 if(gcall(host_lookup("_CreateStandardAlert"),5,0,hobj_wrap(@"Test"),hobj_wrap(@"Detail"),0,out))return 4;
 NSAlert *a=hobj_unwrap(U32AT(out));if(![a.messageText isEqualToString:@"Test"]||a.buttons.count!=1||a.buttons.firstObject.tag!=NSAlertFirstButtonReturn||[objc_getAssociatedObject(a.buttons.firstObject,@selector(alertStyle)) intValue]!=1)return 5;[a release];
 uint8_t ap[24]={0};ap[10]=1;
 NSAlert *pair=alertMake32(1,@"Test",@"",ap,1);
 if(pair.buttons.count!=2||pair.buttons[1].tag!=NSAlertSecondButtonReturn||[objc_getAssociatedObject(pair.buttons[1],@selector(alertStyle)) intValue]!=2)return 8;
 [pair release];
 if(gcall(host_lookup("_TECCreateConverter"),3,out,kTextEncodingMacRoman,CreateTextEncoding(kTextEncodingUnicodeDefault,0,kUnicodeUTF8Format)))return 6;
 g32 converter=U32AT(out),src=gcalloc(1,16);*(uint8_t*)G2H(src)=0x8e;
 if(gcall(host_lookup("_TECConvertText"),7,converter,src,1,out+4,src+4,8,out+8)||U32AT(out+8)!=2||memcmp(G2H(src+4),"\xc3\xa9",2))return 7;
 TECDisposeConverter(hobj_unwrap(converter));
 if(createFile32(NULL,0,NULL,0,NULL,NULL,NULL)!=paramErr)return 8;
 puts("Platform: display round trip and invalid ID, alert text, MacRoman to UTF-8, invalid file request passed");return 0;
}
