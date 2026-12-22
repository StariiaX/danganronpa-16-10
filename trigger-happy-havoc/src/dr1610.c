// Danganronpa: Trigger Happy Havoc - native 16:10 patch
// Copyright (c) 2026 StariiaX. MIT licence, see LICENSE.
//
// Built as d3dx9_43.dll and placed next to DR1_us.exe, which loads it by itself (it needs one function from the real DLL, passed through below).
// Only memory is patched, and only after every location has been checked against the exe version this was written for.
//
// Addresses are those of the exe at its preferred base (0x400000); P() turns them into real ones.
// The game lays everything out on a 960x544 canvas. This patch makes that canvas 960x600 (at 16:10) and decides where each piece goes on it.
//
// Define DR1610_DEV for a build with a log file and the F10 capture key (screenshot + list of everything drawn).
#include <windows.h>
#include <stdio.h>
#include <stdarg.h>
#include <string.h>
#include <math.h>
#define EX
typedef unsigned char u8; typedef unsigned int u32;

static u8 *g_base; static HMODULE g_self; static char g_dir[MAX_PATH];
static int g_on, g_thumb;
static float VH=544, VH1=543, ASP, IASP, LOADY=480, S=1;      // S = 544/VH
static float g_w=1,g_h=1; static float D;                                              // extra virtual rows
#define P(va) (g_base+((u32)(va)-0x400000u))
#define F32(va) (*(float*)P(va))
#define U32(va) (*(u32*)P(va))

#ifdef DR1610_DEV
static void logf_(const char*f,...){ char p[MAX_PATH+32]; snprintf(p,sizeof p,"%sdr1_1610.log",g_dir);
  FILE*h=fopen(p,"a"); if(!h)return; va_list a; va_start(a,f); vfprintf(h,f,a); va_end(a); fclose(h);}
#else
#define logf_(...) ((void)0)
#endif

/* ---------- patch helpers: everything is checked first, then applied ---------- */
typedef struct{u32 at,expect;void*to;int kind;}Patch; // kind 0: absolute operand, 1: rel32 call (at = E8 byte)
static int check(const Patch*p){ if(p->kind==0) return *(u32*)P(p->at)==(u32)P(p->expect);
  return *P(p->at)==0xE8 && P(p->at)+5+*(int*)(P(p->at)+1)==P(p->expect);}
static void put(const Patch*p){ DWORD o; u8*a=P(p->at); VirtualProtect(a,8,PAGE_EXECUTE_READWRITE,&o);
  if(p->kind==0)*(u32*)a=(u32)p->to; else *(int*)(a+1)=(int)((u8*)p->to-(a+5));
  VirtualProtect(a,8,o,&o); FlushInstructionCache(GetCurrentProcess(),a,8);}

/* ---------- sprites ---------- */
#define ENT 0x58
#define MAXE 1024
static u32 g_ret[MAXE][2];
typedef struct{int id,tex,tw,th,lay,kind;float x0,y0,x1,y1;u32 r0,r1;u8 rgba[4];int tri,clip;}Rec;
static Rec g_rec[4096]; static int g_nrec;

static void texdim(int t,int*w,int*h){*w=*h=-1; if((u32)t>0x3ff)return; u8*a=(u8*)U32(0x74c1a4)+t*0x44; if(!a[0x10])return; *w=*(short*)(a+0x1c);*h=*(short*)(a+0x1e);}
// Where a sprite goes depends only on what it is, never on history, so nothing can flip back and forth:
//   field HUD -> top edge; dialogue box and everything on it -> bottom edge; bars on a screen edge (and what sits on them) -> that edge;
//   screen-high pictures -> fill the screen; everything else -> centred, so every menu keeps its own layout.
typedef struct{float x0,y0,x1,y1;}Box;
static int g_dlg; static struct{float y0,y1;int bot;}g_bar[8]; static int g_nbar,g_menu,g_scene,g_box_cg,g_court;  // dialogue on screen; edge bars, known by picture size
static const short BARS[][3]={{898,56,0},{738,68,0},{960,78,0},{960,196,0},{960,108,1},{960,52,1},{960,82,1},{960,30,1}};
static void bounds(u8*e,Box*b){ float*x=(float*)(e+0x28),*y=(float*)(e+0x38); int n=e[4]?3:4,i; b->x0=b->x1=x[0];b->y0=b->y1=y[0];
  for(i=1;i<n;i++){ if(x[i]<b->x0)b->x0=x[i]; if(x[i]>b->x1)b->x1=x[i]; if(y[i]<b->y0)b->y0=y[i]; if(y[i]>b->y1)b->y1=y[i]; } }
// pictures that only exist in menus; without one of these on screen, a screen-high picture is story art (CG)
static const short MENUS[][2]={{898,56},{738,68},{960,78},{960,196},{960,418},{960,240},{500,68},{456,326},{374,544}};
static int is_cursor(int id){ return g_ret[id][1]==0x442a7e; }                    // aiming cursor: must stay lined up with the 3D view
static int is_hud(int id){ u32 r=g_ret[id][1]; return r==0x4411e5||r==0x46391c||r==0x46397b; }
static int is_court(int id){ u32 r=g_ret[id][0]; return r==0x41d9a0||r==0x41b6bf; }   // Court Preparation screen
static int is_book(int id){ return g_ret[id][0]==0x4762a2; }                      // e-Handbook window parts
static int is_script(int id){ u32 r=g_ret[id][1]; return r==0x4cd729||r==0x4c81c4; } // general screen art
static int upright(u8*e){ float*x=(float*)(e+0x28),*y=(float*)(e+0x38); return !e[4]&&fabsf(x[0]-x[1])<.01f&&fabsf(x[2]-x[3])<.01f&&fabsf(y[0]-y[2])<.01f&&fabsf(y[1]-y[3])<.01f; }
// Full-width story pictures (or halves of one) get black strips; while one is up, other story art is cut off at its edges like on a 16:9 screen.
static int cg_size(int w,int h){ return (w>=940&&h>=500&&(h<=600||h==816))||(h==544&&(w==500||w==480)); }
// Verdict per loaded picture: menu background or story art. Made when it first shows and kept until the picture is unloaded, so opening and
// closing menus (when only the background is visible) cannot flip it. A menu loads its pictures together, so its other pieces are looked up
// among the loaded pictures around it, whether or not they are being drawn yet.
static struct{u32 obj;short w,h;u8 v,school;u32 since;}g_pic[1024]; static u32 g_frame;      // v: 0 not seen, 1 story, 2 menu
static int menu_size(int w,int h){ int j; for(j=0;j<(int)(sizeof MENUS/sizeof*MENUS);j++)if(w==MENUS[j][0]&&h==MENUS[j][1])return 1; return 0; }
static void pictures(void){
  u8*tab=(u8*)U32(0x74c1a4),*pool=(u8*)U32(0x74c1ac); int i,j,w,h; g_frame++; if(!tab)return;
  for(i=0;i<1024;i++){ u8*r=tab+i*0x44; u32 o=*(u32*)(r+4); if(!r[0x10]||*(short*)(r+0x1c)!=g_pic[i].w||*(short*)(r+0x1e)!=g_pic[i].h||(o&&g_pic[i].obj&&o!=g_pic[i].obj))g_pic[i].v=0,g_pic[i].school=0,g_pic[i].obj=0;
    g_pic[i].w=*(short*)(r+0x1c);g_pic[i].h=*(short*)(r+0x1e); if(o)g_pic[i].obj=o; }
  for(i=0;i<MAXE;i++){ u8*e=pool+i*ENT; int t=*(short*)(e+0xc); if(!e[0]||t<0||t>1023||!is_script(i)||(g_pic[t].v==2&&g_pic[t].school))continue; Box b; bounds(e,&b); if(b.y1-b.y0<540)continue;
    // School Mode's gym has boards painted into it that sprites (days left, class goal) are written on, so it must keep its size
    if(!g_pic[t].school&&g_pic[t].w==960&&g_pic[t].h==544)for(j=t-80;j<=t+80;j++){ texdim(j,&w,&h); if(w==456&&h==326)g_pic[t].school=1; }
    int near_=-1; for(j=t-80;j<=t+80&&near_<0;j++){ texdim(j,&w,&h); if(j!=t&&w>0&&menu_size(w,h))near_=j; }
    int v=g_menu||near_>=0||g_pic[t].v==2?2:1; if(g_pic[t].v==1&&v==2)logf_("late: picture %d %dx%d story->menu after %u frames (near %d, drawn %d)\n",t,g_pic[t].w,g_pic[t].h,g_frame-g_pic[t].since,near_,g_menu);
    if(!g_pic[t].v){ g_pic[t].since=g_frame; logf_("picture %d %dx%d: %s (near %d, drawn %d, dialogue %d)\n",t,g_pic[t].w,g_pic[t].h,v==2?"menu":"story",near_,g_menu,g_dlg); }
    g_pic[t].v=(u8)v; }
}
static void group(void){
  u8*pool=(u8*)U32(0x74c1ac); int i,w,h; g_dlg=g_nbar=g_menu=g_scene=g_box_cg=g_court=0; if(!pool)return;
  for(i=0;i<MAXE;i++){ u8*e=pool+i*ENT; int t=*(short*)(e+0xc); if(e[0]&&e[0x4b]){ if(is_hud(i)||g_ret[i][1]==0x4447e2)g_scene=1; if(is_court(i))g_court=1; }  // characters / HUD: a scene, not a CG
    if(!e[0]||t<0||!is_script(i))continue; Box b; bounds(e,&b); texdim(t,&w,&h);
    if(menu_size(w,h))g_menu=1; if(!e[0x4b])continue;
    if(((w==936&&h==148)||(w==682&&h==32)||(w==128&&h==260))&&b.y0<544&&b.x1>0&&b.x0<960)g_dlg=1;
    else { int j; for(j=0;j<(int)(sizeof BARS/sizeof*BARS)&&g_nbar<8;j++)if(w==BARS[j][0]&&h==BARS[j][1]){ g_bar[g_nbar].y0=b.y0;g_bar[g_nbar].y1=b.y1;g_bar[g_nbar++].bot=BARS[j][2]; } } }
  pictures(); if(g_menu||g_scene)return;
  for(i=0;i<MAXE;i++){ u8*e=pool+i*ENT; int t=*(short*)(e+0xc); if(!e[0]||!e[0x4b]||t<0||t>1023||!is_script(i)||g_pic[t].v==2)continue; texdim(t,&w,&h); if(!cg_size(w,h)||!upright(e))continue;
    Box b; bounds(e,&b); if(b.y1-b.y0>=500&&b.y0<=20&&b.y1>=500&&(b.x1-b.x0>=940||w<=500)&&b.x1>0&&b.x0<960)g_box_cg=1; }
}
typedef struct{float sx,ox,sy,oy;int kind,et,eb,black,cut;}Xf;                                   // y' = y*sy+oy in 0..VH, x' = x*sx+ox; kind is for the log
static float yoff(int id,Box*b,int script){                                      // for ordinary UI; also used for text (id -1)
  float c=(b->y0+b->y1)/2,h=b->y1-b->y0;
  if(g_dlg&&c>=314)return D;
  if(script){ int j; for(j=0;j<g_nbar;j++)if(c>=g_bar[j].y0-4&&c<=g_bar[j].y1+4&&h<=(g_bar[j].y1-g_bar[j].y0)*2+16)return g_bar[j].bot?D:0; }
  (void)id; return D/2; }
static int is_map(int id){ return g_ret[id][1]==0x458358; }                       // school map and the arrow on it
// CGs keep their original size. Where they end at the old screen edge, the strip up to the new edge is plain black.
static int is_cg(int id,u8*e,Box*b){ int t=*(short*)(e+0xc),w,h; if(!g_box_cg||t<0||t>1023||!is_script(id)||g_pic[t].v==2)return 0; texdim(t,&w,&h); return cg_size(w,h)&&b->y1-b->y0>=500&&upright(e); }
static void cg_edges(int id,u8*e,Box*b,Xf*t){ u8*pool=(u8*)U32(0x74c1ac); int i; if(!upright(e)||!U32(0x69fb1c))return;
  t->black=1; t->et=b->y0>-D/2&&b->y0<=20; t->eb=b->y1<544+D/2&&b->y1>=524;
  for(i=0;i<MAXE;i++){ u8*q=pool+i*ENT; Box o; if(i==id||!q[0]||!q[0x4b])continue; bounds(q,&o); if(!is_cg(i,q,&o)||o.x1<b->x0+8||o.x0>b->x1-8)continue; // the next picture of a scrolling CG is already there
    if(o.y0<=b->y1+1&&o.y0>b->y0+1&&o.y1>544+D/2)t->eb=0; if(o.y1>=b->y0-1&&o.y1<b->y1-1&&o.y0<-D/2)t->et=0; } }
// Scenes (trials, minigames): whatever touches the old top or bottom edge continues to the new one; its outermost pixels are repeated, nothing is stretched.
static void reach_edges(u8*e,Box*b,Xf*t){ if(g_menu||!upright(e))return; t->et=b->y0>-D/2&&b->y0<=1.5f&&b->y1>b->y0+8; t->eb=b->y1<544+D/2&&b->y1>=542.5f&&b->y1>b->y0+8; }
static void classify(int id,u8*e,Xf*t){
  Box b; bounds(e,&b); int tex=*(short*)(e+0xc),w,h; float k=VH/544,H=b.y1-b.y0,W=b.x1-b.x0; texdim(tex,&w,&h);
  t->sx=1;t->ox=0;t->sy=1;t->oy=D/2;t->kind=0;
  t->et=t->eb=t->black=t->cut=0; if(is_cursor(id)||is_map(id))return;
  if(g_ret[id][0]==0x4bd18b){ t->sy=k;t->oy=0;t->kind=5; return; }                   // previous-frame trail effect: 1:1 or it creeps down every frame
  if(g_ret[id][1]==0x49f2b0){ t->sy=k;t->oy=0;t->sx=k;t->ox=480*(1-k);t->kind=2; return; } // Bullet Time Battle dance floor
  if(tex>=0&&w==(int)F32(0x6995c4)&&h==(int)F32(0x6995c8)){ t->sy=k;t->oy=0;t->kind=5; return; }     // screen capture
  if(H>=540&&tex<0){ t->sy=k;t->oy=0;t->kind=1; return; }                          // fades and shades cover
  if(is_cg(id,e,&b)){ t->kind=8; cg_edges(id,e,&b,t); return; }
  if(is_script(id)&&tex>=0&&w<=64&&h<=64&&b.x0<=1&&b.x1>=959&&b.y0<=1&&b.y1>=543){ t->sy=k;t->oy=0;t->kind=1; return; } // plain fills cover
  if(is_script(id)&&!g_menu&&H>=540&&tex<1024&&g_pic[tex].v!=2){ t->kind=9; if(g_box_cg)t->cut=1; else reach_edges(e,&b,t); return; }
  if(is_script(id)&&tex<1024&&g_pic[tex].school&&upright(e)){ t->kind=10; t->et=b.y0>-D/2&&b.y0<=20; t->eb=b.y1<544+D/2&&b.y1>=524; return; }
  if(H>=540&&!(is_book(id)&&W<900)){ t->sy=k;t->oy=0;t->sx=k;t->ox=480*(1-k);t->kind=2; return; }    // pictures fill, sides are trimmed
  if(is_hud(id)){ t->oy=0;t->kind=3; return; }
  if(((w==154&&h==38)||(w==160&&h==34)||(w==150&&h==32)||(w==208&&h==32))&&b.y0>=480){ t->oy=D;t->kind=4; return; }                       // HELP / CLOSE / CONTROLS buttons
  if(is_script(id)&&w==960&&h==418){ t->sy=(H+D/2)/H;t->oy=D/2+b.y0-b.y0*t->sy;t->kind=7; return; } // menu backing reaches the bottom
  if(is_court(id)){ t->oy=b.y1<=91?0:b.y0>=480?D:D/2; t->kind=t->oy==0?3:t->oy==D?4:0; return; }
  t->oy=yoff(id,&b,is_script(id)); if(is_script(id)&&tex>=0&&t->oy==D/2){ if(g_box_cg)t->cut=1; else reach_edges(e,&b,t); }
  t->kind=t->oy==0?3:t->oy==D?4:0;
}
/* ---------- text: letters live in their own list, positions relative to a text window ---------- */
typedef struct{int grp;float x0,y0,x1,y1,oy;int on;}Line;
static Line g_ln[512]; static int g_nln; static u8*g_gl[1536]; static short g_gi[1536]; static float g_gs[1536][7]; static int g_ngl;
#define GX(e) F32(0x740640+(e)[1]*60)
#define GY(e) (F32(0x740644+(e)[1]*60)-272)                                     // the game subtracts half its canvas height here
static float text_offset(Line*l){ if(g_court)return (l->y0+l->y1)/2>=500?D:D/2; Box b={l->x0,l->y0,l->x1,l->y1}; u8*pool=(u8*)U32(0x74c1ac); int i; 
  for(i=0;i<MAXE&&!g_dlg;i++)if(pool[i*ENT]&&is_book(i)&&pool[i*ENT+0x4b])return D/2; // handbook text stays with the handbook
  return yoff(-1,&b,1); }
static void text_begin(void){
  u8*pool=(u8*)U32(0x744c80); short*list=(short*)P(0x744d00); int i,j; g_ngl=g_nln=0; if(!pool)return;
  for(i=0;i<1536;i++){ int id=list[i]; if(id<0||id>=4096)continue; u8*e=pool+id*ENT; if(!e[0]||e[0]==2)continue;
    for(j=g_ngl-1;j>=0&&g_gl[j]!=e;j--)if(g_ngl-j>64){j=-1;break;} if(j>=0)continue;
    float*x=(float*)(e+0x14),*y=(float*)(e+0x24),ox=GX(e),oy=GY(e),x0=x[0]+ox,x1=x0,y0=y[0]+oy,y1=y0;
    for(j=1;j<4;j++){ if(x[j]+ox<x0)x0=x[j]+ox; if(x[j]+ox>x1)x1=x[j]+ox; if(y[j]+oy<y0)y0=y[j]+oy; if(y[j]+oy>y1)y1=y[j]+oy; }
    float c=(y0+y1)/2; Line*l=0; for(j=g_nln-1;j>=0;j--){ Line*q=&g_ln[j]; if(q->grp==e[1]&&fabsf((q->y0+q->y1)/2-c)<12&&x0<=q->x1+40&&x1>=q->x0-40){l=q;break;} }
    if(!l){ if(g_nln>=512)continue; l=&g_ln[g_nln++]; l->grp=e[1];l->x0=x0;l->x1=x1;l->y0=y0;l->y1=y1; }
    if(x0<l->x0)l->x0=x0; if(x1>l->x1)l->x1=x1; if(y0<l->y0)l->y0=y0; if(y1>l->y1)l->y1=y1; g_gi[g_ngl]=(short)(l-g_ln); g_gl[g_ngl++]=e; }
  for(i=0;i<g_nln;i++)g_ln[i].oy=text_offset(&g_ln[i]);
  for(i=0;i<g_ngl;i++){ u8*e=g_gl[i]; float*y=(float*)(e+0x24),*o=(float*)(e+0x44),*c=(float*)(e+0x48),oy=GY(e),a=g_ln[g_gi[i]].oy,*v=g_gs[i];
    for(j=0;j<4;j++){v[j]=y[j];y[j]=(y[j]+oy+a)*S-oy;} v[4]=*o;*o*=S; v[5]=c[1];v[6]=c[3]; if(e[0xf]){c[1]=(c[1]+a)*S;c[3]=(c[3]+a)*S;} }
}
static void text_end(void){ int i,j; for(i=g_ngl-1;i>=0;i--){ u8*e=g_gl[i]; float*v=g_gs[i]; for(j=0;j<4;j++)((float*)(e+0x24))[j]=v[j]; *(float*)(e+0x44)=v[4]; ((float*)(e+0x48))[1]=v[5]; ((float*)(e+0x48))[3]=v[6]; } g_ngl=0; }
static int __cdecl hk_text(int layer){ int r; if(!g_on||g_thumb)return ((int(*)(int))P(0x4ceba0))(layer); text_begin(); r=((int(*)(int))P(0x4ceba0))(layer); text_end(); return r; }
typedef int(*Build)(int,void*,int);
static int __cdecl hk_build(int id,void*buf,int slot){
  Build o=(Build)P(0x4dbcb0); if(!g_on||g_thumb||(u32)id>=MAXE)return o(id,buf,slot);
  u8*e=(u8*)U32(0x74c1ac)+id*ENT; float sv[8]; short v[4]; Xf t; int i;
  memcpy(sv,e+0x28,32); memcpy(v,e+0x20,8); classify(id,e,&t);
  if(g_nrec<4096){ Rec*r=&g_rec[g_nrec++]; r->id=id;r->tex=*(short*)(e+0xc);texdim(r->tex,&r->tw,&r->th);r->lay=e[8]|(e[5]<<8);r->kind=t.kind;
    r->x0=sv[0];r->y0=sv[4];r->x1=sv[3];r->y1=sv[7];if(e[4]){r->x1=sv[2];r->y1=sv[6];}r->r0=g_ret[id][0];r->r1=g_ret[id][1];memcpy(r->rgba,e+0x48,4);r->tri=e[4];r->clip=e[9];}
  float*x=(float*)(e+0x28),*y=(float*)(e+0x38);
  if(t.et||t.eb){ short*q=(short*)(e+0x20); int a=y[0]<=y[1]?0:1,b=1-a; float k=(q[b]-q[a])/(y[b]-y[a]),va=q[a],vb=q[b],ya=y[a],yb=y[b];  // q[0],q[2] top row of the texture, q[1],q[3] bottom
    if(t.et){ float n=-D/2; q[a]=q[a+2]=(short)floorf(va+(n-ya)*k+.5f); y[a]=y[a+2]=n; } if(t.eb){ float n=544+D/2; q[b]=q[b+2]=(short)floorf(vb+(n-yb)*k+.5f); y[b]=y[b+2]=n; } }
  for(i=0;i<4;i++){ x[i]=x[i]*t.sx+t.ox; y[i]=(y[i]*t.sy+t.oy)*S; }   // shader divides by 272, so go back to 0..544
  for(i=0;i<4;i++)if(fabsf(x[i]-960)<.3f)x[i]=960.5f;                                // or the last column of pixels stays unpainted
  if(t.kind==5) for(i=0;i<4;i++)((short*)(e+0x20))[i]=(short)(v[i]*VH/544+.5f);
  i=o(id,buf,slot); memcpy(e+0x28,sv,32); memcpy(e+0x20,v,8); return i;
}
static int g_mirror;
static int __cdecl hk_draw(int id,int a,int b){
  Build o=(Build)P(0x4dc1f0); u8*e=(u8*)U32(0x74c1ac)+id*ENT; if(!g_on||g_thumb||(u32)id>=MAXE)return o(id,(void*)a,b);
  short*c=(short*)(e+0xe),sv[4]; Xf t; int r; classify(id,e,&t); g_mirror=t.black?2:t.kind==10&&(t.et||t.eb)?3:(t.et||t.eb)?1:0; memcpy(sv,c,8); u8 clip=e[9];
  if(t.cut&&!e[9]&&e[6]!=6){ e[9]=1; c[0]=-2000;c[1]=2000;c[2]=(short)ceilf(D/2*S);c[3]=(short)floorf((544+D/2)*S); } else
  if(e[9]){ c[0]=(short)floorf(c[0]*t.sx+t.ox); c[1]=(short)ceilf(c[1]*t.sx+t.ox);                         // clip box, order x0,x1,y0,y1
    c[2]=(short)floorf((c[2]*t.sy+t.oy)*S); c[3]=(short)ceilf((c[3]*t.sy+t.oy)*S); }
  r=o(id,(void*)a,b); memcpy(c,sv,8); e[9]=clip; g_mirror=0; return r;
}
static void __cdecl hk_bind(int tex,int filt,int addr){                           // texture binding for sprites; g_mirror 1 = repeat edge pixels, 2 = black outside, 3 = mirror
  void(*o)(int,int,int)=(void*)P(0x4dda10); if(!g_mirror){o(tex,filt,addr);return;}
  U32(0x74d22c)=0xffffffff; o(tex,0,2); u8*rec=(u8*)U32(0x74c1a4)+tex*0x44; if((u32)tex>0x3ff||rec[0x10]!=1||rec[0x14]||*(short*)(rec+0x22)>0)return;
  int f=*(int*)(*(u8**)(*(u8**)(rec+4)+0x48)+0x2c); u8*ctx=((u8*(*)(void))P(0x4c2120))();
  ((void(__thiscall*)(void*,void*,int,int,int,int,int))P(0x510d10))(*(void**)(ctx+0xc),rec,f,f,1,g_mirror,0); U32(0x74d22c)=0xffffffff; }
// Runs inside the game's Direct3D sampler code (edi = its renderer, ebp-0x20 = stage). Enum -> D3DTADDRESS: 0 wrap, 1 clamp, 2 = ours: solid black outside the picture, 3 = ours: mirror.
static int __cdecl __attribute__((used)) addr_c(u8*rend,int v,u8*bp){ if(v==0)return 1; if(v==3)return 2; if(v!=2)return 3;
  void*dev=*(void**)(rend+0x4a0); int stage=*(int*)(bp-0x20); (*(HRESULT(WINAPI***)(void*,DWORD,DWORD,DWORD))dev)[69](dev,stage,4,0xFF000000); return 4; }
static void __attribute__((naked)) hk_addr(void){ __asm__("pushl %ebp\n\tpushl 8(%esp)\n\tpushl %edi\n\tcall _addr_c\n\taddl $12,%esp\n\tret"); }
static void*__cdecl hk_alloc(void*p){                                   // remember which game code made each sprite
  void*r=((void*(*)(void*))P(0x4dc440))(p); u32*f=(u32*)__builtin_frame_address(0);
  if(r){ u32 id=((u8*)r-(u8*)U32(0x74c1ac))/ENT; if(id<MAXE){ u32*f1=(u32*)f[0]; g_ret[id][0]=f1[1]-(u32)g_base+0x400000;
    u32*f2=(u32*)f1[0]; g_ret[id][1]=((u8*)f2>(u8*)f1&&(u8*)f2<(u8*)f1+0x10000)?f2[1]-(u32)g_base+0x400000:0; } }
  return r;
}
/* ---------- 3D ---------- */
// Also used for the glow: a separate pass that draws only the shining parts of the scene and is laid over it.
static void __cdecl hk_vp(int which){                                   // uploaded copy only; game logic keeps its own camera
  ((void(*)(int))P(0x4c2130))(which); if(!g_on)return;
  float*m=(float*)U32(which==0?0x74d890:which==1?0x74d894:0x74d898); m[1]*=S;m[5]*=S;m[9]*=S;m[13]*=S;
}
static void __cdecl hk_aspect(float w,float h){ ((void(*)(float,float))P(0x4bee80))(w,g_on?h*S:h); }
/* ---------- screen grabs / save thumbnails ---------- */
static int __cdecl hk_grab(int t,int y,int h,int f){ if(g_on&&h==544)h=(int)(VH+.5f); return ((int(*)(int,int,int,int))P(0x4dcdf0))(t,y,h,f); }
static void __cdecl hk_th1(void){ g_thumb=1; ((void(*)(void))P(0x4c4640))(); g_thumb=0; }

static void __cdecl hk_quad(u32*info,int stride){                              // the original quad starts a quarter pixel low: top row never painted
  u8*bp=(u8*)((u32*)__builtin_frame_address(0))[0];
  if(U32(0x69fb1c)){ *(float*)(bp-0x5c)=1/g_h; *(float*)(bp-0x50)=-1/g_w; *(float*)(bp-0x40)=0; info[3]=4; info[2]=6; }
  ((void(*)(u32*,int))P(0x4e7090))(info,stride); }
static const Patch PT[]={
 {0x4c2430,0x61189c,&VH,0},{0x4dd5ba,0x61189c,&VH,0},{0x4c2c8e,0x6304a4,&ASP,0},{0x4c2dad,0x6304a0,&IASP,0},
 {0x4c32ef,0x627ae4,&VH1,0},{0x4c338c,0x627ae4,&VH1,0},{0x4c386c,0x627ae4,&VH1,0},{0x4c38e0,0x627ae4,&VH1,0},
 {0x4bbe3a,0x62345c,&LOADY,0},
 {0x4c3249,0x4c2130,hk_vp,1},{0x4c32b3,0x4c2130,hk_vp,1},{0x4c3350,0x4c2130,hk_vp,1},{0x4c33ee,0x4c2130,hk_vp,1},
 {0x4c1ce5,0x4bee80,hk_aspect,1},{0x4c3cc5,0x4bee80,hk_aspect,1},
 {0x4ddeef,0x4dbcb0,hk_build,1},{0x4dea0f,0x4dbcb0,hk_build,1},{0x4ddf63,0x4dc1f0,hk_draw,1},{0x4deabe,0x4dc1f0,hk_draw,1},
 {0x4c3095,0x4c4640,hk_th1,1},{0x4c4079,0x4c2130,hk_vp,1},
 {0x43ec31,0x4dcdf0,hk_grab,1},{0x43efae,0x4dcdf0,hk_grab,1},{0x44a8c5,0x4dcdf0,hk_grab,1},{0x4721f6,0x4dcdf0,hk_grab,1},{0x494797,0x4dcdf0,hk_grab,1},
 {0x4a7e04,0x4dcdf0,hk_grab,1},{0x4bc39b,0x4dcdf0,hk_grab,1},{0x4c4b7e,0x4dcdf0,hk_grab,1},{0x4d698e,0x4dcdf0,hk_grab,1},
 {0x4dc360,0x4dda10,hk_bind,1},{0x4dc374,0x4dda10,hk_bind,1},{0x55ddf1,0x5a2f40,hk_addr,1},{0x55de2e,0x5a2f40,hk_addr,1},
 {0x4c273e,0x4e7090,hk_quad,1},{0x4dea9f,0x4ceba0,hk_text,1},{0x4deae7,0x4ceba0,hk_text,1},
 {0x4dca1d,0x4dc440,hk_alloc,1},{0x4dcbad,0x4dc440,hk_alloc,1},{0x4ddfb2,0x4dc440,hk_alloc,1},{0x4de3d9,0x4dc440,hk_alloc,1},{0x4deb43,0x4dc440,hk_alloc,1},{0x4df539,0x4dc440,hk_alloc,1},{0x4e0546,0x4dc440,hk_alloc,1},
};
#define NP (int)(sizeof PT/sizeof*PT)
// The dr1610_* exports exist only for testing the layout code outside the game, and are not in the release build.
EX void __cdecl dr1610_group(void*ret){memcpy(g_ret,ret,sizeof g_ret);group();}
EX void __cdecl dr1610_text(int end){end?text_end():text_begin();}
EX int __cdecl dr1610_setup(u8*base,int w,int h){
  int i,bad=0; g_base=base; for(i=0;i<NP;i++) if(!check(&PT[i])){logf_("unexpected bytes at %x\n",PT[i].at);bad++;}
  if(bad)return -1;
  float a=(float)w/h; if(w<640||a<1.30f||a>1.70f){logf_("window %dx%d is not 16:10-like, staying off\n",w,h);return 0;}
  VH=960.f*h/w+0.001f; VH1=VH-1; S=544/VH; D=VH-544; LOADY=480+D; ASP=(1.f/h)*w; IASP=(float)h/w;
  g_w=w;g_h=h; for(i=0;i<NP;i++)put(&PT[i]);
  g_on=1; logf_("active: window %dx%d, virtual canvas 960x%.1f\n",w,h,VH); return 1;
}
#ifdef DR1610_DEV
/* ---------- F10 capture ---------- */
static void capture(void){
  static int n; char p[MAX_PATH+64]; snprintf(p,sizeof p,"%sdr1_1610_captures",g_dir); CreateDirectoryA(p,0);
  int i; RECT r; HWND hw=GetForegroundWindow(); GetClientRect(hw,&r); int w=r.right,h=r.bottom; if(w<16||h<16)return;
  POINT o={0,0}; ClientToScreen(hw,&o); SYSTEMTIME t; GetLocalTime(&t); n++; char nm[64]; snprintf(nm,sizeof nm,"%02d%02d%02d_%02d",t.wHour,t.wMinute,t.wSecond,n);
  int q=w>1500?2:1,W=w/q,H=h/q,st=(W*3+3)&~3; FILE*f;
  BITMAPINFO bi; memset(&bi,0,sizeof bi); bi.bmiHeader.biSize=40;bi.bmiHeader.biWidth=W;bi.bmiHeader.biHeight=H;bi.bmiHeader.biPlanes=1;bi.bmiHeader.biBitCount=24;bi.bmiHeader.biSizeImage=st*H;
  void*bits=0; HDC sd=GetDC(0),md=CreateCompatibleDC(sd); HBITMAP bm=CreateDIBSection(sd,&bi,DIB_RGB_COLORS,&bits,0,0);
  if(bm){ HGDIOBJ old=SelectObject(md,bm); SetStretchBltMode(md,HALFTONE); StretchBlt(md,0,0,W,H,sd,o.x,o.y,w,h,SRCCOPY); GdiFlush();
    snprintf(p,sizeof p,"%sdr1_1610_captures\\%s.bmp",g_dir,nm); f=fopen(p,"wb");
    if(f){ BITMAPFILEHEADER fh={0x4d42,54+st*H,0,0,54}; fwrite(&fh,14,1,f);fwrite(&bi.bmiHeader,40,1,f);fwrite(bits,st*H,1,f);fclose(f);} SelectObject(md,old);DeleteObject(bm);} DeleteDC(md);ReleaseDC(0,sd);
  snprintf(p,sizeof p,"%sdr1_1610_captures\\%s.txt",g_dir,nm); f=fopen(p,"w"); if(!f)return;
  fprintf(f,"window %dx%d VH %.2f sprites %d\nid tex texsize layer kind x0 y0 x1 y1 tri clip rgba caller caller2\n",w,h,VH,g_nrec);
  for(i=0;i<g_nrec;i++){Rec*c=&g_rec[i];fprintf(f,"%d %d %dx%d %x %d %.1f %.1f %.1f %.1f %d %d %02x%02x%02x%02x %x %x\n",c->id,c->tex,c->tw,c->th,c->lay,c->kind,c->x0,c->y0,c->x1,c->y1,c->tri,c->clip,c->rgba[0],c->rgba[1],c->rgba[2],c->rgba[3],c->r0,c->r1);}
  fprintf(f,"text lines %d\n",g_nln); for(i=0;i<g_nln;i++)fprintf(f,"T %d %.1f %.1f %.1f %.1f moved %.1f\n",g_ln[i].grp,g_ln[i].x0,g_ln[i].y0,g_ln[i].x1,g_ln[i].y1,g_ln[i].oy);
  fclose(f); MessageBeep(MB_OK);
}
#endif
static void __cdecl hk_frame(void){
  g_nrec=0; if(g_on)group(); ((void(*)(void))P(0x4c2e20))();
#ifdef DR1610_DEV
  static int k10; DWORD pid=0; GetWindowThreadProcessId(GetForegroundWindow(),&pid); if(pid!=GetCurrentProcessId())return;
  int b=GetAsyncKeyState(VK_F10)<0; if(b&&!k10)capture(); k10=b;
#endif
}
/* ---------- start-up: the game asks its display object for the width, right before sizing its buffers ---------- */
static const Patch PF={0x4c35d5,0x4c2e20,hk_frame,1};
static int __fastcall hk_width(int*disp,int edx){ static int done; (void)edx; int w=disp[2],h=disp[3],full=disp[8];
  if(!done){ done=1; int r[4]={0,0,w,h}; if(full)((void*(*)(int*))P(0x5121b0))(r);
    logf_("display %dx%d, fullscreen %d, desktop %dx%d, renderer %s\n",w,h,full,r[2],r[3],U32(0x69fb1c)?"Direct3D 9":"OpenGL");
    dr1610_setup(g_base,r[2],r[3]); if(check(&PF))put(&PF); }
  return w; }
static const Patch PI={0x4c23d7,0x519cf0,hk_width,1};
typedef HRESULT(WINAPI*Cmp)(const char*,UINT,const void*,void*,const char*,const char*,DWORD,void**,void**,void**);
HRESULT WINAPI my_D3DXCompileShader(const char*a,UINT b,const void*c,void*d,const char*e,const char*f,DWORD g,void**h,void**i,void**j){
  static Cmp r; if(!r){char p[MAX_PATH+20];GetSystemDirectoryA(p,MAX_PATH);strcat(p,"\\d3dx9_43.dll");HMODULE m=LoadLibraryA(p);r=m?(Cmp)GetProcAddress(m,"D3DXCompileShader"):0;}
  return r?r(a,b,c,d,e,f,g,h,i,j):E_FAIL; }
BOOL WINAPI DllMain(HINSTANCE h,DWORD why,LPVOID x){ (void)x; if(why==DLL_PROCESS_ATTACH){
  g_self=h; DisableThreadLibraryCalls(h); GetModuleFileNameA(h,g_dir,MAX_PATH); char*s=strrchr(g_dir,'\\'); if(s)s[1]=0;
  char ex[MAX_PATH]; GetModuleFileNameA(0,ex,MAX_PATH); s=strrchr(ex,'\\'); if(s&&!_stricmp(s+1,"DR1_us.exe")){
    g_base=(u8*)GetModuleHandleA(0);
#ifdef DR1610_DEV
    char p[MAX_PATH+32]; snprintf(p,sizeof p,"%sdr1_1610.log",g_dir); DeleteFileA(p);
#endif
    logf_("DR1 16:10 patch, dev build\n");
    if(((IMAGE_NT_HEADERS*)(g_base+((IMAGE_DOS_HEADER*)g_base)->e_lfanew))->OptionalHeader.SizeOfImage>0x3e9000&&check(&PI))put(&PI); else logf_("game exe not recognised, staying off\n"); } }
  return TRUE; }
