// Offscreen QuickDraw records use the same packed guest PixMap as window ports.
// A world made from a buffer borrows it, including its exact row stride.
static int world_new(g32 *out,uint32_t fmt,const int16_t *r,g32 table,g32 device,
                     uint32_t flags,g32 data,int stride){
 if(!out||!r)return -50;
 *out=0;
 int w=r[3]-r[1],h=r[2]-r[0];
 int depth=(fmt==32||fmt=='BGRA')?32:(fmt==16?16:0);
 if(!depth||w<1||h<1||w>8192||h>8192)return -50;
 int bytes=w*(depth/8);
 if(!data)stride=(bytes+15)&~15;
 if(stride<bytes||stride>65535||(uint64_t)data+((uint64_t)stride*h)>UINT32_MAX)return -50;
 struct port *p=calloc(1,sizeof *p);if(!p)return -108;
 p->w=w;p->h=h;p->rb=stride;p->borrowed=data!=0;
 p->buf=data?data:gcalloc(stride,h);p->g=gcalloc(1,P_SIZE);
 if(!p->g||!p->buf){if(!data)gfree(p->buf);gfree(p->g);free(p);return -108;}
 g32 pm=p->g+P_PIXMAP;
 U32AT(p->g)='qdpt';U32AT(p->g+P_MASTER)=pm;
 U32AT(pm)=p->buf;U16AT(pm+4)=0x8000|(stride&0x3fff);
 memcpy(G2H(pm+6),r,8);U32AT(pm+22)=U32AT(pm+26)=72<<16;
 U16AT(pm+30)=16;U16AT(pm+32)=depth;U16AT(pm+34)=3;U16AT(pm+36)=depth==32?8:5;
 U32AT(pm+38)=depth==32?'BGRA':'L555';
 pthread_mutex_lock(&plk);p->next=ports;ports=p;pthread_mutex_unlock(&plk);
 *out=p->g;return 0;
}
static int world_owned(g32 *out,uint32_t fmt,const int16_t *r,g32 table,g32 device,uint32_t flags){
 return world_new(out,fmt,r,table,device,flags,0,0);
}
static int world_borrowed(g32 *out,uint32_t fmt,const int16_t *r,g32 table,g32 device,uint32_t flags,g32 data,int stride){
 return data?world_new(out,fmt,r,table,device,flags,data,stride):-50;
}
static void world_dispose(g32 id){
 if(!id)return;
 pthread_mutex_lock(&plk);
 struct port **link=&ports;
 while(*link&&(*link)->g!=id)link=&(*link)->next;
 struct port *p=*link;
 if(p&&!p->view)*link=p->next;else p=NULL;
 pthread_mutex_unlock(&plk);
 if(!p)return;
 if(currentPort==id)currentPort=0;
 if(!p->borrowed)gfree(p->buf);
 gfree(p->g);free(p);
}
static int world_lock(g32 handle){
 struct port *p=port_of(handle-P_MASTER);
 // Guest buffers have fixed addresses and cannot be purged.
 return p&&p->buf&&U32AT(handle)==p->g+P_PIXMAP;
}
static int16_t *world_bounds(g32 handle,int16_t *out){
 if(!out||!world_lock(handle))return NULL;
 memcpy(out,G2H(U32AT(handle)+6),8);return out;
}
static void background_index32(int col){
 uint16_t old[3];memcpy(old,fg32,6);fore32(col);memcpy(bg32,fg32,6);memcpy(fg32,old,6);
}
// Scale srcCopy into the clipped destination rectangle. Both media output and
// the game's 32-bit texture upload use byte order B,G,R,A on Intel.
static void blit32(const uint8_t *src,int pitch,int sw,int sh,int sbpp,
                   struct port *dst,int left,int top,int width,int height,
                   int clipL,int clipT,int clipR,int clipB){
 int dbpp=U16AT(dst->g+P_PIXMAP+32)/8;
 if(!src||sw<=0||sh<=0||width<=0||height<=0||pitch<sw*sbpp)return;
 int x0=MAX(0,MAX(left,clipL)),x1=MIN(dst->w,MIN(left+width,clipR));
 int y0=MAX(0,MAX(top,clipT)),y1=MIN(dst->h,MIN(top+height,clipB));
 if(x0>=x1||y0>=y1)return;
 for(int y=y0;y<y1;y++){
  const uint8_t *s=src+(size_t)((y-top)*sh/height)*pitch;
  uint8_t *d=G2H(dst->buf+y*dst->rb);
  if(width==sw&&sbpp==dbpp){
   memcpy(d+x0*dbpp,s+(x0-left)*sbpp,(x1-x0)*dbpp);continue;
  }
  for(int x=x0;x<x1;x++){
   const uint8_t *a=s+(x-left)*sw/width*sbpp;uint32_t pixel;
   if(sbpp==4)memcpy(&pixel,a,4);
   else {uint16_t v;memcpy(&v,a,2);pixel=0xff000000|((v&0x7c00)<<9)|((v&0x3e0)<<6)|((v&31)<<3);pixel|=(pixel>>5)&0x070707;}
   if(dbpp==4)memcpy(d+x*4,&pixel,4);
   else {uint16_t v=((pixel>>9)&0x7c00)|((pixel>>6)&0x3e0)|((pixel>>3)&31);memcpy(d+x*2,&v,2);}
  }
 }
}
static void movie_bits(g32 src,g32 dst,const int16_t *sr,const int16_t *dr,int mode,g32 mask){
 struct port *a=port_of(src-P_PIXMAP),*b=port_of(dst-P_PIXMAP);
 if(!a||!b||!sr||!dr||(mode&63)!=0)return;
 int16_t *ar=G2H(src+6),*br=G2H(dst+6);
 int l=sr[1]-ar[1],t=sr[0]-ar[0],w=sr[3]-sr[1],h=sr[2]-sr[0];
 if(l<0||t<0||w<=0||h<=0||l+w>a->w||t+h>a->h)return;
 int sbpp=U16AT(src+32)/8;
 int16_t *box=mask?G2H(rgn_box(mask)):br;if(!box)return;
 const uint8_t *pixels=G2H(a->buf+t*a->rb+l*sbpp);
 uint8_t *tmp=NULL;
 if(a==b){tmp=malloc((size_t)h*a->rb);if(!tmp)return;
  for(int y=0;y<h;y++)memcpy(tmp+y*a->rb,pixels+y*a->rb,w*sbpp);
  pixels=tmp;
 }
 blit32(pixels,a->rb,w,h,sbpp,b,dr[1]-br[1],dr[0]-br[0],dr[3]-dr[1],dr[2]-dr[0],
        box[1]-br[1],box[0]-br[0],box[3]-br[1],box[2]-br[0]);
 free(tmp);
}
int video_frame32(g32 id,const uint8_t *data,int pitch,int width,int height){
 struct port *p=port_of(id);
 if(!p||!data||width<1||height<1||pitch<width*4)return -50;
 blit32(data,pitch,width,height,4,p,0,0,p->w,p->h,0,0,p->w,p->h);
 return 0;
}
