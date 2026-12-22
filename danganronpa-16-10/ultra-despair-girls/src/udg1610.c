// Danganronpa Another Episode: Ultra Despair Girls - native 16:10 patch
// Copyright (c) 2026 StariiaX. MIT licence, see LICENSE.
//
// Built as dinput8.dll and placed next to game.exe, which loads it by itself (it needs one function from the real DLL, passed through below).
// Only memory is patched, and only after every location has been checked against the exe version this was written for.
//
// The game thinks in a 960x544 picture: camera, mouse and layout all use it. That is left alone. Only while a frame is being drawn does the
// picture become the whole window: the camera sees more at the top and bottom, and every 2D piece is moved to its place on a 960xVH canvas (VH = 600 at 16:10).
//
// Addresses are offsets from the start of the exe. Define UDG_DEV for a build with a log file and the F10 capture key.
#define COBJMACROS
#include <windows.h>
#include <d3d11.h>
#include <stdio.h>
#include <stdarg.h>
#include <string.h>
#include <math.h>
typedef unsigned char u8; typedef unsigned int u32; typedef unsigned long long u64;
static u8*g_base; static char g_dir[MAX_PATH]; static int g_on; static float VH=544,S=1,D=0;
#define P(o) (g_base+(o))
#define F32(o) (*(float*)P(o))
#define I32(o) (*(int*)P(o))
#define PTR(o) (*(void**)P(o))
#ifdef UDG_DEV
static void logf_(const char*f,...){ char p[MAX_PATH+32]; snprintf(p,sizeof p,"%sudg_1610.log",g_dir); FILE*h=fopen(p,"a"); if(!h)return; va_list a; va_start(a,f); vfprintf(h,f,a); va_end(a); fclose(h); }
#else
#define logf_(...) ((void)0)
#endif

/* ---------- the animated 2D files (.pak): which one is behind each handle ---------- */
enum{EVENT,UI,MENU,TOP,BOTTOM,BOX,PEOPLE};                                               // EVENT: story pictures and anything not named below
static const struct{const char*p;int g;}GRP[]={                                   // by how the file name starts; first match counts
  {"act_hp",TOP},{"act_bat_",TOP},{"act_ktdm",BOTTOM},{"act_jeno_",BOTTOM},{"act_get",BOTTOM},{"msg_",BOX},
  {"menu_",MENU},{"file_",MENU},{"system_",MENU},{"skill_",MENU},{"shop_",MENU},{"seq_btnavi",MENU},{"profile",MENU},
  {"act_",UI},{"seq_",UI},{"hdseq_",UI},{"loading",UI},{"continue",UI},{"shokushu_",UI},{"cutin_",UI},{"geno_",UI},{"jeno_",UI},{"result_",UI},{"pzl_",UI},{"map",UI},{"choki_",UI},{"kids_",UI},{"jinbutu_",PEOPLE},{"shoukai_",UI},{"sys_",UI},{"novel_window",UI},{"novel_icon",UI}};
#define NFL 60
static struct{char n[40];int g;}g_fl[NFL]; static char g_open[NFL][40]; static struct{void*p;char n[40];}g_rd[64]; static volatile LONG g_nrd;
static void base_name(char*o,const char*p){ const char*b=p,*q; int i; for(q=p;*q;q++)if(*q=='/'||*q=='\\')b=q+1; for(i=0;i<39&&b[i];i++)o[i]=b[i]>='A'&&b[i]<='Z'?b[i]+32:b[i]; o[i]=0; }
static int(*o_open)(const char*,u64); static u64(*o_read)(const char*,void*,u64,u64); static int(*o_flash)(void*,u64); static u64(*o_draw)(u8*); static u64(*o_draw2)(u8*,u64);
static int hk_open(const char*p,u64 a){ char n[40]; base_name(n,p); int h=o_open(p,a); if(h>=0&&h<NFL)memcpy(g_open[h],n,40); return h; }
static u64 hk_read(const char*p,void*b,u64 a,u64 c){ int i=(InterlockedIncrement(&g_nrd)-1)&63; base_name(g_rd[i].n,p); g_rd[i].p=b; return o_read(p,b,a,c); }
static int hk_flash(void*data,u64 size){
  const char*n="?"; int i; for(i=0;i<NFL;i++)if(*P(0x8042c0+i*0x78)&&*(void**)P(0x8042f0+i*0x78)==data){ n=g_open[i]; break; }
  if(i==NFL)for(i=1;i<=64;i++){ int k=(g_nrd-i)&63; if(g_rd[k].p==data){ n=g_rd[k].n; break; } }
  int h=o_flash(data,size); if(h>=0&&h<NFL){ memcpy(g_fl[h].n,n,strlen(n)+1); g_fl[h].g=EVENT; for(i=0;i<(int)(sizeof GRP/sizeof*GRP);i++)if(!strncmp(n,GRP[i].p,strlen(GRP[i].p))){ g_fl[h].g=GRP[i].g; break; } logf_("2D file %d: %s (group %d)\n",h,g_fl[h].n,g_fl[h].g); }
  return h; }
#define SLOT(i) P(0x32a3a0+(i)*0x50)                                              // the 256 pieces waiting to be added; +0x4c: in use, +0x4d: unused by the game, holds handle+1
static int used(void){ int i=0; while(i<256&&SLOT(i)[0x4c])i++; return i; }
static void tag(u8*o,int a){ int b=used(); u64 h=(u64)(o-(u8*)PTR(0x3366a0))/0x128; if(h<NFL)for(;a<b;a++)SLOT(a)[0x4d]=(u8)(h+1); }
static u64 hk_draw(u8*o){ int a=used(); u64 r=o_draw(o); tag(o,a); return r; }
static u64 hk_draw2(u8*o,u64 k){ int a=used(); u64 r=o_draw2(o,k); tag(o,a); return r; }

/* ---------- what added each 2D piece ---------- */
#define NQ 0x2000
#define COLA 19                                                                   // where a vertex keeps its opacity
typedef struct{u32 ret,ret2,flags;short id,pri,x,y,w,h;u8 who;}Src;                      // x..h: raw values the game passed in
static Src g_src[2][NQ];                                                          // list 0: plain sprites, list 1: letters and four-colour sprites
static const u32 CNT[2]={0x83408c,0x8340b8}, VTX[2]={0x834090,0x8340c0}; static const int STRIDE[2]={0x14,0x18};
__attribute__((used)) void note_c(u8*prim,u64 ret,int fn,u64*frame){
  int l=fn>=3||(fn>0&&(prim[4]&0x10)); int i=I32(CNT[l]); if((u32)i>=NQ)return; Src*s=&g_src[l][i]; memset(s,0,sizeof*s); s->ret=(u32)(ret-(u64)g_base);
  if(fn<3){ s->flags=*(u32*)(prim+4); short*q=(short*)(prim+8); s->id=q[0];s->pri=q[1]; s->x=q[4];s->y=q[5];s->w=q[6];s->h=q[7]; if(prim>=SLOT(0)&&prim<SLOT(256))s->who=prim[0x4d]; } else { s->id=((short*)prim)[1]; s->flags=0xffffffff; }
#ifdef UDG_DEV
  CONTEXT c; memset(&c,0,sizeof c); c.Rip=ret; c.Rsp=(u64)(frame+2); c.Rbp=frame[0]; u64 ib,est; void*hd; RUNTIME_FUNCTION*rf=RtlLookupFunctionEntry(ret,&ib,0);   // one step further up
  if(rf){ RtlVirtualUnwind(0,ib,ret,rf,&c,&hd,&est,0); s->ret2=(u32)(c.Rip-(u64)g_base); }
#else
  (void)frame;
#endif
}
#define NSTUB(k) __attribute__((naked)) static void stub##k(void){ __asm__( \
  "pushq %rbp\n\tmovq %rsp,%rbp\n\tpushq %rcx\n\tpushq %rdx\n\tpushq %r8\n\tpushq %r9\n\tpushq %rax\n\tpushq %r10\n\tpushq %r11\n\tpushq %rbx\n\tmovq %rsp,%rbx\n\tsubq $0x90,%rsp\n\tandq $-16,%rsp\n\t" \
  "movups %xmm0,0x20(%rsp)\n\tmovups %xmm1,0x30(%rsp)\n\tmovups %xmm2,0x40(%rsp)\n\tmovups %xmm3,0x50(%rsp)\n\tmovups %xmm4,0x60(%rsp)\n\tmovups %xmm5,0x70(%rsp)\n\t" \
  "movq 8(%rbp),%rdx\n\tmovl $" #k ",%r8d\n\tmovq %rbp,%r9\n\tcall note_c\n\t" \
  "movups 0x20(%rsp),%xmm0\n\tmovups 0x30(%rsp),%xmm1\n\tmovups 0x40(%rsp),%xmm2\n\tmovups 0x50(%rsp),%xmm3\n\tmovups 0x60(%rsp),%xmm4\n\tmovups 0x70(%rsp),%xmm5\n\t" \
  "movq %rbx,%rsp\n\tpopq %rbx\n\tpopq %r11\n\tpopq %r10\n\tpopq %rax\n\tpopq %r9\n\tpopq %r8\n\tpopq %rdx\n\tpopq %rcx\n\tpopq %rbp\n\tjmpq *g_add+8*" #k "(%rip)"); }
__attribute__((used)) void*g_add[5];
NSTUB(0) NSTUB(1) NSTUB(2) NSTUB(3) NSTUB(4)

/* ---------- placement ---------- */
typedef struct{float x0,y0,x1,y1;}Box;
#ifdef UDG_DEV
typedef struct{Src s;Box b;int list,kind;}Rec; static Rec g_rec[4096]; static int g_nrec;
#endif
enum{CENTRE,COVER,ATOP,ABOTTOM,WORLD,HIDDEN,PICTURE};
#define LETTER 0xb9554
#define PORTRAIT 0xa78be
#define LEVELBAR 0xdb78b
static int classify(const Src*s,int list,const Box*b){
  if(list)return WORLD;                                                           // effects: positions in the 3D world, the camera takes care of them
  int full=b->x0<=1&&b->x1>=959&&b->y0<=1&&b->y1>=543; if(!s->who){ if(full&&(s->id>=0x240||s->id<0))return COVER; return s->ret==PORTRAIT?ABOTTOM:CENTRE; }
  int g=g_fl[s->who-1].g; if(full)return s->id<0||g!=EVENT?COVER:PICTURE;
  if(g==TOP)return ATOP; if(g==BOTTOM||g==BOX)return ABOTTOM;
  if(g==MENU){ if(b->y0>=544)return HIDDEN; if(b->y0>=495&&b->y1<=552)return ABOTTOM; if(b->y0<=2&&b->y1>0&&b->y1<=90)return ATOP; }
  if(g==PEOPLE){ float w=b->x1-b->x0,h=b->y1-b->y0; if(b->y0>=544)return HIDDEN;  // the stats wait below the screen until the page is opened
    if(b->x0>=640&&w>=200&&h>=200&&h<543&&!(w>511&&w<513&&h>255&&h<257))return ABOTTOM; }   // the portrait stands on the bottom edge
  return CENTRE; }
static void place(void){
  static Box bx[NQ]; static u8 kd[NQ]; Box pan[32]; int np=0,l,i,j,pic=-1,talk=0,menu=0; u8 al=0;
#ifdef UDG_DEV
  g_nrec=0;
#endif
  for(l=0;l<2;l++){ int n=I32(CNT[l]); u8*v=PTR(VTX[l]); if(!v||n<=0||n>NQ)continue;
    for(i=0;i<n;i++){ u8*q=v+(size_t)i*4*STRIDE[l]; float*p[4]; for(j=0;j<4;j++)p[j]=(float*)(q+j*STRIDE[l]); Src*s=&g_src[l][i];
      Box b={p[0][0],p[0][1],p[0][0],p[0][1]}; for(j=1;j<4;j++){ if(p[j][0]<b.x0)b.x0=p[j][0]; if(p[j][0]>b.x1)b.x1=p[j][0]; if(p[j][1]<b.y0)b.y0=p[j][1]; if(p[j][1]>b.y1)b.y1=p[j][1]; }
      int k=classify(s,l,&b); if(!l){ bx[i]=b; kd[i]=(u8)k; if(s->who&&b.y0<544&&b.y1>0&&b.x0<960&&b.x1>0){ int g=g_fl[s->who-1].g; if(g==BOX)talk=1; if(g==MENU)menu=1; } if(k==ABOTTOM&&s->who&&np<32&&b.x1-b.x0>=300&&b.y0>=(g_fl[s->who-1].g==BOX?200:300))pan[np++]=b; if(k==PICTURE){ u8 a=q[COLA]; if(pic<0||a>al){ al=a; pic=i; } } }
#ifdef UDG_DEV
      else if(g_nrec<4096){ Rec*r=&g_rec[g_nrec++]; r->s=*s; r->b=b; r->list=l; r->kind=k; }
#endif
    }
    if(l)continue;
    for(i=0;i<n;i++){ u8*q=v+(size_t)i*4*STRIDE[0]; Src*s=&g_src[0][i]; Box*b=&bx[i]; int k=kd[i];
      if(k==CENTRE&&s->ret==LETTER&&talk&&!menu&&b->y0>=400)k=ABOTTOM;                    // spoken lines stay with the name and arrow, box or no box
      if(k==CENTRE&&(s->ret==LETTER||s->ret==LEVELBAR)){ float x=(b->x0+b->x1)/2,y=(b->y0+b->y1)/2; for(j=0;j<np;j++)if(x>=pan[j].x0&&x<=pan[j].x1&&y>=pan[j].y0&&y<=pan[j].y1){ k=ABOTTOM; break; } }   // text goes with the box it is in
#ifdef UDG_DEV
      if(g_nrec<4096){ Rec*r=&g_rec[g_nrec++]; r->s=*s; r->b=*b; r->list=0; r->kind=k; }
#endif
      if(k==COVER||k==WORLD)continue; float d=k==ATOP?0:k==ABOTTOM||k==HIDDEN?D:D/2; for(j=0;j<4;j++){ float*y=(float*)(q+j*STRIDE[0]+4); *y=(*y+d)*S; } }
    if(pic>=0&&al)for(j=0;j<2;j++){                                               // a full-screen picture keeps its shape: black above and below, as opaque as the picture
      u8 pr[0x50]; memset(pr,0,sizeof pr); *(u32*)pr=(u32)al<<24; *(u32*)(pr+4)=0x21; *(short*)(pr+8)=-1; *(short*)(pr+10)=g_src[0][pic].pri; short*w=(short*)(pr+16); w[2]=960; w[3]=8;
      int m=I32(CNT[0]); ((void(*)(void*))g_add[0])(pr); if(I32(CNT[0])!=m+1)break; float h=D/2*S,t=j?544-h:0; float*f=(float*)(v+(size_t)m*4*STRIDE[0]); int c; for(c=0;c<4;c++)f[c*5+1]=f[c*5+1]>4?t+h:t,((u8*)(f+c*5))[COLA]=al; } } }

/* ---------- drawing a frame ---------- */
static void capture(void);
static void(*o_render)(void); static void(*o_clip)(short*);
static const u32 VPY[4]={0x82b964,0x82b974,0x82b984,0x82b994};                     // the vertical part of the camera matrix
static void size_check(void){ static int lw,lh; int w=I32(0x833d1c),h=I32(0x833d20); if(w==lw&&h==lh)return; lw=w;lh=h; float a=h>0?(float)w/h:0;
  g_on=w>=640&&a>=1.30f&&a<=1.70f; if(g_on){ VH=960.f*h/w; S=544/VH; D=VH-544; } logf_("window %dx%d: %s, canvas 960x%.1f; game picture %.0f,%.0f %.0fx%.0f\n",w,h,g_on?"on":"off",g_on?VH:544,F32(0x833cf4),F32(0x833cf8),F32(0x833cfc),F32(0x833d00)); }
static void hk_render(void){
  size_check(); if(!g_on){ o_render(); capture(); return; }
  float rc[4],m[4]; int i; memcpy(rc,P(0x833cf4),16); for(i=0;i<4;i++){ m[i]=F32(VPY[i]); F32(VPY[i])=m[i]*S; }
  F32(0x833cf4)=0;F32(0x833cf8)=0;F32(0x833cfc)=(float)I32(0x833d1c);F32(0x833d00)=(float)I32(0x833d20);
  place(); o_render();
  memcpy(P(0x833cf4),rc,16); for(i=0;i<4;i++)F32(VPY[i])=m[i]; capture(); }        // the mouse keeps using the game's own picture
static void hk_clip(short*c){                                                     // clip rectangles: x0, y0, x1, y1 on the 960x544 picture; full-height ones stay full height
  if(!g_on||c[0]==-1000){ o_clip(c); return; } short q[8]; memcpy(q,c,8); int d=(int)(D/2+1.5f); if(q[1]<=0)q[1]=(short)-d; if(q[3]>=544)q[3]=(short)(544+d);
  float fh=F32(0x833d00); int top=I32(0x833d10); F32(0x833d00)=fh*S; I32(0x833d10)=top+(int)(fh/VH*D/2+.5f); o_clip(q); F32(0x833d00)=fh; I32(0x833d10)=top; }

#ifdef UDG_DEV
/* ---------- F10 capture ---------- */
static void capture(void){
  static int k10,n; DWORD pid=0; GetWindowThreadProcessId(GetForegroundWindow(),&pid); int d=pid==GetCurrentProcessId()&&GetAsyncKeyState(VK_F10)<0; int go=d&&!k10; k10=d; if(!go)return;
  char p[MAX_PATH+64],nm[64]; SYSTEMTIME t; GetLocalTime(&t); n++; snprintf(nm,sizeof nm,"%02d%02d%02d_%02d",t.wHour,t.wMinute,t.wSecond,n); snprintf(p,sizeof p,"%sudg_1610_captures",g_dir); CreateDirectoryA(p,0);
  ID3D11Device*dev=PTR(0x82c190); ID3D11DeviceContext*cx=PTR(0x82c198); ID3D11RenderTargetView*rv=PTR(0x82c200); ID3D11Resource*rs=0; ID3D11Texture2D*tx=0,*rt=0,*st=0; D3D11_TEXTURE2D_DESC e; memset(&e,0,sizeof e);
  if(dev&&cx&&rv){ ID3D11RenderTargetView_GetResource(rv,&rs); if(rs&&SUCCEEDED(ID3D11Resource_QueryInterface(rs,&IID_ID3D11Texture2D,(void**)&tx))){
    ID3D11Texture2D_GetDesc(tx,&e); D3D11_TEXTURE2D_DESC s=e; s.MipLevels=s.ArraySize=1; s.SampleDesc.Count=1;s.SampleDesc.Quality=0;s.MiscFlags=0; ID3D11Texture2D*from=tx;
    if(e.SampleDesc.Count>1){ s.Usage=D3D11_USAGE_DEFAULT;s.BindFlags=0;s.CPUAccessFlags=0; if(SUCCEEDED(ID3D11Device_CreateTexture2D(dev,&s,0,&rt))){ ID3D11DeviceContext_ResolveSubresource(cx,(ID3D11Resource*)rt,0,(ID3D11Resource*)tx,0,e.Format); from=rt; } }
    s.Usage=D3D11_USAGE_STAGING;s.BindFlags=0;s.CPUAccessFlags=D3D11_CPU_ACCESS_READ; D3D11_MAPPED_SUBRESOURCE mp;
    if(SUCCEEDED(ID3D11Device_CreateTexture2D(dev,&s,0,&st))){ ID3D11DeviceContext_CopyResource(cx,(ID3D11Resource*)st,(ID3D11Resource*)from);
      if(SUCCEEDED(ID3D11DeviceContext_Map(cx,(ID3D11Resource*)st,0,D3D11_MAP_READ,0,&mp))){ int q=e.Width>1500?2:1,W=e.Width/q,H=e.Height/q,sb=(W*3+3)&~3,x,y,bgr=e.Format>=87&&e.Format<=93; u8*o=calloc(sb,1); snprintf(p,sizeof p,"%sudg_1610_captures\\%s.bmp",g_dir,nm); FILE*f=fopen(p,"wb");
        if(f&&o){ BITMAPFILEHEADER fh={0x4d42,54+sb*H,0,0,54}; BITMAPINFOHEADER ih; memset(&ih,0,sizeof ih); ih.biSize=40;ih.biWidth=W;ih.biHeight=H;ih.biPlanes=1;ih.biBitCount=24;ih.biSizeImage=sb*H; fwrite(&fh,14,1,f);fwrite(&ih,40,1,f);
          for(y=H-1;y>=0;y--){ u8*r=(u8*)mp.pData+(size_t)y*q*mp.RowPitch,*r2=q==2?r+mp.RowPitch:r; for(x=0;x<W;x++){ int c; for(c=0;c<3;c++){ int a=r[x*q*4+c]+r2[x*q*4+c]+r[(x*q+q-1)*4+c]+r2[(x*q+q-1)*4+c]; o[x*3+(bgr?c:2-c)]=(u8)(a>>2); } } fwrite(o,sb,1,f); } }
        if(f)fclose(f); free(o); ID3D11DeviceContext_Unmap(cx,(ID3D11Resource*)st,0); } } } }
  if(st)ID3D11Texture2D_Release(st); if(rt)ID3D11Texture2D_Release(rt); if(tx)ID3D11Texture2D_Release(tx); if(rs)ID3D11Resource_Release(rs);
  snprintf(p,sizeof p,"%sudg_1610_captures\\%s.txt",g_dir,nm); FILE*f=fopen(p,"w"); if(!f)return; int i;
  fprintf(f,"window %dx%d VH %.2f pieces %d format %d samples %d\nlist id flags pri kind x0 y0 x1 y1 rawx rawy raww rawh caller caller2 file\n",I32(0x833d1c),I32(0x833d20),VH,g_nrec,e.Format,e.SampleDesc.Count);
  for(i=0;i<g_nrec;i++){ Rec*r=&g_rec[i]; fprintf(f,"%d %d %x %d %d %.1f %.1f %.1f %.1f %d %d %d %d %x %x %s\n",r->list,r->s.id,r->s.flags,r->s.pri,r->kind,r->b.x0,r->b.y0,r->b.x1,r->b.y1,r->s.x,r->s.y,r->s.w,r->s.h,r->s.ret,r->s.ret2,r->s.who?g_fl[r->s.who-1].n:"-"); }
  fclose(f); MessageBeep(MB_OK); }
#else
static void capture(void){}
#endif

/* ---------- start-up ---------- */
#include "sites_draw.h"
#include "sites_files.h"
static const u32 FN[5]={0x11fa00,0x11fb30,0x11fcb0,0x11f170,0x11f4d0}; static const u32 REN[2]={0x122652,0x122670};
#define NADD (int)(sizeof ADD/sizeof*ADD)
static int is_call(u32 at,u8 op,u32 to){ return *P(at)==op&&P(at)+5+*(int*)(P(at)+1)==P(to); }
static void redirect(u32 at,u8*to){ DWORD o; u8*a=P(at); VirtualProtect(a,8,PAGE_EXECUTE_READWRITE,&o); *(int*)(a+1)=(int)(to-(a+5)); VirtualProtect(a,8,o,&o); FlushInstructionCache(GetCurrentProcess(),a,8); }
static u8*near_page(void){ SYSTEM_INFO si; GetSystemInfo(&si); u64 g=si.dwAllocationGranularity,a=(u64)g_base&~(g-1); int i; void*p;     // calls reach 2 GB, so the jump table must live close to the exe
  for(i=1;i<0x7000;i++){ if(a>i*g&&(p=VirtualAlloc((void*)(a-i*g),4096,MEM_COMMIT|MEM_RESERVE,PAGE_EXECUTE_READWRITE)))return p; } return 0; }
#if defined UDG_DEV||defined UDG_TEST
__declspec(dllexport)
#else
static
#endif
int udg_setup(u8*base){
  int i,bad=0; g_base=base; for(i=0;i<NADD;i++)if(!is_call(ADD[i].at,ADD[i].op,FN[ADD[i].fn])){ bad++; logf_("unexpected bytes at %x\n",ADD[i].at); }
  for(i=0;i<2;i++)if(!is_call(REN[i],0xe8,0x121d10)){ bad++; logf_("unexpected bytes at %x\n",REN[i]); }
#define EACH(X) X(S_OPEN,0x10db80,6) X(S_READ,0x10da20,7) X(S_FLASH,0x7fe20,8) X(S_DRAW,0x80d00,9) X(S_DRAW2,0x82290,10)
#define CHECK(s,f,k) for(i=0;i<(int)(sizeof s/sizeof*s);i++)if(!is_call(s[i].at,s[i].op,f)){ bad++; logf_("unexpected bytes at %x\n",s[i].at); }
#define APPLY(s,f,k) for(i=0;i<(int)(sizeof s/sizeof*s);i++)redirect(s[i].at,t+k*16);
  EACH(CHECK)
  if((u8*)PTR(0x30aed0+8*11)!=P(0x11df40)){ bad++; logf_("clip handler not where expected\n"); }
  if(bad)return -1; u8*t=near_page(); if(!t){ logf_("no room near the exe\n"); return -2; }
  void*to[11]={stub0,stub1,stub2,stub3,stub4,hk_render,hk_open,hk_read,hk_flash,hk_draw,hk_draw2}; for(i=0;i<11;i++){ u8*q=t+i*16; q[0]=0xff;q[1]=0x25;*(u32*)(q+2)=0;*(void**)(q+6)=to[i]; }
  for(i=0;i<5;i++)g_add[i]=P(FN[i]); o_render=(void*)P(0x121d10); o_clip=(void*)P(0x11df40); o_open=(void*)P(0x10db80); o_read=(void*)P(0x10da20); o_flash=(void*)P(0x7fe20); o_draw=(void*)P(0x80d00); o_draw2=(void*)P(0x82290);
  EACH(APPLY)
  for(i=0;i<NADD;i++)redirect(ADD[i].at,t+ADD[i].fn*16); for(i=0;i<2;i++)redirect(REN[i],t+5*16);
  DWORD o; void**h=(void**)P(0x30aed0+8*11); VirtualProtect(h,8,PAGE_READWRITE,&o); *h=hk_clip; VirtualProtect(h,8,o,&o);
  logf_("installed\n"); return 1; }
typedef HRESULT(WINAPI*DI8)(HINSTANCE,DWORD,REFIID,LPVOID*,LPUNKNOWN);
HRESULT WINAPI my_DirectInput8Create(HINSTANCE a,DWORD b,REFIID c,LPVOID*d,LPUNKNOWN e){ static DI8 r; if(!r){ char p[MAX_PATH+20]; GetSystemDirectoryA(p,MAX_PATH); strcat(p,"\\dinput8.dll"); HMODULE m=LoadLibraryA(p); r=m?(DI8)(void*)GetProcAddress(m,"DirectInput8Create"):0; } return r?r(a,b,c,d,e):E_FAIL; }
BOOL WINAPI DllMain(HINSTANCE h,DWORD why,LPVOID x){ (void)x; if(why==DLL_PROCESS_ATTACH){ DisableThreadLibraryCalls(h); GetModuleFileNameA(h,g_dir,MAX_PATH); char*s=strrchr(g_dir,'\\'); if(s)s[1]=0;
  char ex[MAX_PATH]; GetModuleFileNameA(0,ex,MAX_PATH); s=strrchr(ex,'\\'); u8*b=(u8*)GetModuleHandleA(0); IMAGE_NT_HEADERS*nt=(void*)(b+((IMAGE_DOS_HEADER*)b)->e_lfanew);
  if(s&&!_stricmp(s+1,"game.exe")&&nt->OptionalHeader.SizeOfImage==0xe72000&&nt->FileHeader.TimeDateStamp==1499340463){
#ifdef UDG_DEV
    char p[MAX_PATH+32]; snprintf(p,sizeof p,"%sudg_1610.log",g_dir); DeleteFileA(p);
#endif
    logf_("UDG 16:10 patch 1.0.0\n"); udg_setup(b); } else logf_("not the exe this was made for, staying off\n"); }
  return TRUE; }
