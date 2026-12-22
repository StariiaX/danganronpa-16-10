// Danganronpa 2: Goodbye Despair - native 16:10 patch
// Copyright (c) 2026 StariiaX. MIT licence, see LICENSE.
//
// Built as d3dx9_43.dll and placed next to DR2_us.exe, which loads it by itself (it needs one function from the real DLL, passed through below).
// Only memory is patched, and only after every location has been checked against the exe version this was written for.
//
// Addresses are those of the exe at its preferred base (0x400000); P() turns them into real ones.
// The game lays everything out on a 960x544 canvas. This patch makes that canvas 960x600 (at 16:10) and decides where each piece goes on it.
//
// Define DR2610_DEV for a build with a log file and the F10 capture key (screenshot + list of everything drawn).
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

#ifdef DR2610_DEV
static void logf_(const char*f,...){ char p[MAX_PATH+32]; snprintf(p,sizeof p,"%sdr2_1610.log",g_dir);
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

static void texdim(int t,int*w,int*h){*w=*h=-1; if((u32)t>0x3ff)return; u8*a=(u8*)U32(0x7b56e4)+t*0x44; if(!a[0x10])return; *w=*(short*)(a+0x1c);*h=*(short*)(a+0x1e);}
// Where a sprite goes depends only on what it is and what else is on screen, never on earlier frames, so nothing can drift or flip back and forth:
//   HUD pieces go to the edge they belong to; the dialogue box and everything on it to the bottom; story CGs keep their size;
//   screen-high pictures fill the screen or have their edges continued; everything else is centred, so every menu keeps its own layout.
typedef struct{float x0,y0,x1,y1;}Box;
// What is on screen, told by pictures that only exist there.
enum{S_DEBATE=1,S_REBUT=2,S_HANG=4,S_DIVE=8,S_CUTIN=16,S_CTRL=32,S_CHOICE=64,S_CASE=128,S_OVER=256,S_WAVE=512,S_PANIC=1024,S_CLOSING=2048}; static int g_scr;
static const struct{short w,h;int f;}SCENES[]={{472,90,S_DEBATE},{960,192,S_DEBATE},{128,54,S_REBUT},{920,54,S_REBUT},{450,560,S_HANG},{90,90,S_HANG},{142,140,S_DIVE},{228,44,S_DIVE},
  {754,544,S_CUTIN},{288,544,S_CUTIN},{292,544,S_CUTIN},{442,60,S_PANIC},{512,56,S_PANIC},{464,40,S_CTRL},{64,40,S_CHOICE},{222,544,S_CASE}};
// Pieces that belong to the top or bottom edge there: size, range of the middle height, edge (T/B, M = follows the stretched side frame, C = centred).
enum{T,B,M,C}; static const struct{int f;short w,h,lo,hi,to;}PLACE[]={
  {S_CASE,222,544,0,999,B},{S_CASE,598,44,-99,99,T},{S_CASE,140,20,-99,99,C},{S_CASE,240,20,-99,99,C},
  {S_DEBATE,472,90,-200,200,T},{S_DEBATE,44,30,-200,150,T},{S_DEBATE,960,192,300,999,B},{S_DEBATE,1024,38,300,999,B},{S_DEBATE,176,238,200,999,B},{S_DEBATE,272,272,250,999,B},
  {S_DEBATE,332,332,250,999,B},{S_DEBATE,54,194,-99,999,M},{S_DEBATE,24,24,-99,999,M},
  {S_REBUT,128,54,-99,99,T},{S_REBUT,920,54,-99,99,T},{S_REBUT,280,50,-99,99,T},{S_REBUT,42,42,-99,99,T},{S_REBUT,36,36,-99,99,T},{S_REBUT,44,30,-99,99,T},{S_REBUT,26,14,-99,99,T},
  {S_REBUT,120,120,300,999,B},{S_REBUT,280,30,400,999,B},{S_REBUT,64,16,400,999,B},{S_REBUT,48,48,400,999,B},
  {S_HANG,256,36,0,200,T},
  {S_PANIC,442,60,-99,99,T},{S_PANIC,72,72,-99,99,T},{S_PANIC,36,36,-99,99,T},
  {S_PANIC,512,56,400,999,B},{S_PANIC,46,70,400,999,B},{S_PANIC,200,20,480,999,B},{S_PANIC,64,10,480,999,B},{S_PANIC,128,10,480,999,B},
  {S_CLOSING,100,28,-99,60,T},
  {S_DIVE,86,84,-99,150,T},{S_DIVE,46,44,-99,150,T},{S_DIVE,14,16,-99,150,T},{S_DIVE,228,44,-99,150,T},{S_DIVE,88,88,-99,150,T},{S_DIVE,128,10,-99,150,T},
  {S_DIVE,142,140,300,999,B},{S_DIVE,100,102,300,999,B},{S_DIVE,84,84,300,999,B},{S_DIVE,12,12,300,999,B},{S_DIVE,128,10,300,999,B},
  {S_CTRL,128,40,-99,60,T},{S_CTRL,464,40,-99,60,T},{S_CTRL,256,40,-99,60,T},{S_CTRL,68,40,-99,60,T},{S_CTRL,128,48,-99,99,T},
  {S_CTRL,128,42,480,999,B},{S_CTRL,200,42,480,999,B},{S_CTRL,186,44,480,999,B},
  {S_CHOICE,64,40,150,360,B},
  {-1,1024,38,300,999,B},{-1,68,32,440,999,B},{-1,64,32,440,999,B},{-1,960,148,300,999,B},{-1,32,296,0,999,B},{-1,128,260,300,999,B},{-1,128,128,440,999,B}};   // -1: with the dialogue box
static int g_dlg; static int g_menu,g_scene,g_box_cg;  // dialogue / menu / 3D scene / full-screen CG on screen
static void bounds(u8*e,Box*b){ float*x=(float*)(e+0x28),*y=(float*)(e+0x38); int n=e[4]?3:4,i; b->x0=b->x1=x[0];b->y0=b->y1=y[0];
  for(i=1;i<n;i++){ if(x[i]<b->x0)b->x0=x[i]; if(x[i]>b->x1)b->x1=x[i]; if(y[i]<b->y0)b->y0=y[i]; if(y[i]>b->y1)b->y1=y[i]; } }
// pictures that only exist in menus; without one of these on screen, a screen-high picture is story art (CG)
static const short MENUS[][2]={{898,56},{738,68},{960,78},{960,196},{960,418},{960,240},{500,68},{456,326},{374,544}};
static int is_script(int id){ u32 r=g_ret[id][1]; return r==0x4f96f9||r==0x4f39e4; } // general screen art
// Exploration HUD: guitar corner with its ticker (left), chapter plate and radar (right). Known by picture size and corner.
static const short HUDS[][2]={{164,164},{48,132},{34,4},{258,68},{258,22},{150,12},{200,16},{64,10},{128,16},{128,18},{132,132},{168,168}};
static int is_hud(int id){ u8*e=(u8*)U32(0x7b56ec)+id*ENT; Box b; int w,h,j; if(g_ret[id][1]==0x47622c)return 1; if(!is_script(id))return 0;
  bounds(e,&b); texdim(*(short*)(e+0xc),&w,&h); if(b.y1>170||b.y0<-90||(b.x1>170&&b.x0<640))return 0;
  if(w==64&&h==64)return b.x0>=885&&b.x0<=1100&&fabsf(b.y0-10)<.1f&&fabsf(b.y1-74)<.1f;      // radar face
  for(j=0;j<(int)(sizeof HUDS/sizeof*HUDS);j++)if(w==HUDS[j][0]&&h==HUDS[j][1])return 1; return 0; }
static int is_side(void){ return *P(0x7a8276)==4; }                              // side-scrolling walk: the scenery ends at the old bottom edge
static int upright(u8*e){ float*x=(float*)(e+0x28),*y=(float*)(e+0x38); return !e[4]&&fabsf(x[0]-x[1])<.01f&&fabsf(x[2]-x[3])<.01f&&fabsf(y[0]-y[2])<.01f&&fabsf(y[1]-y[3])<.01f; }
// Full-width story pictures (or halves of one) get black strips; while one is up, other story art is cut off at its edges like on a 16:9 screen.
static int cg_size(int w,int h){ return (w>=940&&h>=500&&(h<=600||h==816))||(h==544&&(w==500||w==480)); }
// Verdict per loaded picture: menu background or story art. Made when it first shows and kept until the picture is unloaded, so opening and
// closing menus (when only the background is visible) cannot flip it. A menu loads its pictures together, so its other pieces are looked up
// among the loaded pictures around it, whether or not they are being drawn yet.
static struct{u32 obj;short w,h;u8 v,school;u32 since;}g_pic[1024]; static u32 g_frame; static int g_title;      // v: 0 not seen, 1 story, 2 menu
static int menu_size(int w,int h){ int j; for(j=0;j<(int)(sizeof MENUS/sizeof*MENUS);j++)if(w==MENUS[j][0]&&h==MENUS[j][1])return 1; return 0; }
// Edge for a sprite: T, B, M or -1. Pieces drawn by dedicated game code are known by that code's address.
// These go by the drawing routine itself (first caller): the same piece is drawn from several places as it changes state, and must not move then.
#define FROM(a,b) (r0>=(a)&&r0<(b))
static int place(int id,u8*e,Box*b){ u32 r=g_ret[id][1],r0=g_ret[id][0]; float c=(b->y0+b->y1)/2; int w,h,j; if(g_scr&S_OVER&&!(g_scr&S_CTRL))return -1;
  if(!(g_scr&S_OVER)){
    if(FROM(0x4b7a10,0x4b8b85))return c<200?T:-1;                                               // health and focus gauges
    if(FROM(0x4a4fe0,0x4a5fab)||FROM(0x4b9520,0x4b98af))return B;                                            // truth bullets, speaker portrait
    if(FROM(0x4c0ef0,0x4c1d9f)||FROM(0x4c37c0,0x4c3cb6)||(FROM(0x4c0730,0x4c0ef0)&&c>=350))return B;                                            // truth blades
    // Hangman's Gambit: slots, STOCK and the letters stay with the aiming cursor (centred)
    if(FROM(0x4e4580,0x4e4951))return B;                                                         // speaker portrait, standing on the name bar
    if(r==0x42dd86)return g_dlg?B:-1;                                                // squares behind dialogue
    if(r==0x42eba2)return c<60?T:g_dlg||(g_scr&S_DEBATE)?B:-1; }                       // speaker name
  if(!is_script(id))return -1; texdim(*(short*)(e+0xc),&w,&h);
  if(w==330&&h==38&&c<120)return T;                                                  // clocks and score
  for(j=0;j<(int)(sizeof PLACE/sizeof*PLACE);j++)if(w==PLACE[j].w&&h==PLACE[j].h&&c>=PLACE[j].lo&&c<=PLACE[j].hi&&(PLACE[j].f==-1?g_dlg:g_scr&PLACE[j].f))return PLACE[j].to;
  return -1; }
static void pictures(void){
  u8*tab=(u8*)U32(0x7b56e4),*pool=(u8*)U32(0x7b56ec); int i,j,w,h; g_frame++; g_title=0; if(!tab)return; for(i=0;i<1024;i++){ texdim(i,&w,&h); if(w==568&&h==94)g_title=1; }  // title logo
  for(i=0;i<1024;i++){ u8*r=tab+i*0x44; u32 o=*(u32*)(r+4); if(!r[0x10]||*(short*)(r+0x1c)!=g_pic[i].w||*(short*)(r+0x1e)!=g_pic[i].h||(o&&g_pic[i].obj&&o!=g_pic[i].obj))g_pic[i].v=0,g_pic[i].school=0,g_pic[i].obj=0;
    g_pic[i].w=*(short*)(r+0x1c);g_pic[i].h=*(short*)(r+0x1e); if(o)g_pic[i].obj=o; }
  for(i=0;i<MAXE;i++){ u8*e=pool+i*ENT; int t=*(short*)(e+0xc); if(!e[0]||t<0||t>1023||!is_script(i)||(g_pic[t].v==2&&g_pic[t].school))continue; Box b; bounds(e,&b); if(b.y1-b.y0<540)continue;
    // School Mode's gym has boards painted into it that sprites (days left, class goal) are written on, so it must keep its size
    if(!g_pic[t].school&&g_pic[t].w==960&&g_pic[t].h==544)for(j=t-80;j<=t+80;j++){ texdim(j,&w,&h); if(w==440&&h==120)g_pic[t].school=1; }
    if(g_title&&g_pic[t].w==960&&g_pic[t].h==544)g_pic[t].school=1,g_pic[t].v=2;
    int near_=-1; for(j=t-80;j<=t+80&&near_<0;j++){ texdim(j,&w,&h); if(j!=t&&w>0&&menu_size(w,h))near_=j; }
    int v=g_menu||near_>=0||g_pic[t].v==2?2:1; if(g_pic[t].v==1&&v==2)logf_("late: picture %d %dx%d story->menu after %u frames (near %d, drawn %d)\n",t,g_pic[t].w,g_pic[t].h,g_frame-g_pic[t].since,near_,g_menu);
    if(!g_pic[t].v){ g_pic[t].since=g_frame; logf_("picture %d %dx%d: %s (near %d, drawn %d, dialogue %d)\n",t,g_pic[t].w,g_pic[t].h,v==2?"menu":"story",near_,g_menu,g_dlg); }
    g_pic[t].v=(u8)v; }
}
// Monomi's minigame has its own drawing code. Its wave is a row of tiles that reaches just past the old bottom edge.
static int is_monomi(int id){ return g_ret[id][1]==0x43c39d; }
static int is_wave(int id){ u8*e=(u8*)U32(0x7b56ec)+id*ENT; Box b; if(!is_monomi(id))return 0; bounds(e,&b); return fabsf(b.x1-b.x0-128)<.1f&&fabsf(b.y1-b.y0-128)<.1f&&b.y1>=544; }
static int is_frozen(u32 r){ return r==0x48f0a9||r==0x432473||r==0x432567||r==0x432895||r==0x432987; }   // handbook, load (2), save (2)
static void group(void){
  u8*pool=(u8*)U32(0x7b56ec); int i,w,h; g_scr=g_dlg=g_menu=g_scene=g_box_cg=0; if(!pool)return;
  for(i=0;i<MAXE;i++){ u8*e=pool+i*ENT; int t=*(short*)(e+0xc); if(e[0]&&e[0x4b]){ if(is_hud(i)||g_ret[i][1]==0x476253||g_ret[i][1]==0x48ef1c)g_scene=1; if(g_ret[i][1]==0x48ee8c&&g_ret[i][0]==0x46582d)g_scr|=S_CLOSING;   // comic pages
     
      texdim(t,&w,&h); if(t>=0&&is_frozen(g_ret[i][0])&&w==(int)F32(0x70d7b8)&&h==(int)F32(0x70d7bc))g_scr|=S_OVER; }  // a menu opened over a frozen picture of the game  // characters / HUD: a scene, not a CG
    if(!e[0]||t<0||!is_script(i))continue; Box b; bounds(e,&b); texdim(t,&w,&h);
    if(menu_size(w,h))g_menu=1; if(!e[0x4b])continue;
    { int j; for(j=0;j<(int)(sizeof SCENES/sizeof*SCENES);j++)if(w==SCENES[j].w&&h==SCENES[j].h&&b.x1>-60&&b.x0<1020)g_scr|=SCENES[j].f; }
    if(((w==960&&h==148)||(w==128&&h==544)||(w==128&&h==260)||(w==960&&h==192&&b.y0<480))&&b.y0<544&&b.x1>0&&b.x0<960)g_dlg=1; }
  { int n=0; for(i=0;i<MAXE;i++)if(pool[i*ENT]&&is_wave(i))n++; if(n>=6)g_scr|=S_WAVE; }
  if(g_scr&S_OVER)g_dlg=0; pictures(); if(g_menu||g_scene||g_scr)return;
  for(i=0;i<MAXE;i++){ u8*e=pool+i*ENT; int t=*(short*)(e+0xc); if(!e[0]||!e[0x4b]||t<0||t>1023||!is_script(i)||g_pic[t].v==2)continue; texdim(t,&w,&h); if(!cg_size(w,h)||!upright(e))continue;
    Box b; bounds(e,&b); if(b.y1-b.y0>h*1.5f)continue; if(b.y1-b.y0>=500&&b.y0<=20&&b.y1>=500&&(b.x1-b.x0>=940||w<=500)&&b.x1>0&&b.x0<960)g_box_cg=1; }
}
typedef struct{float sx,ox,sy,oy;int kind,et,eb,black,cut,ext;}Xf;                                   // y' = y*sy+oy in 0..VH, x' = x*sx+ox; kind is for the log
// CGs keep their original size. Where they end at the old screen edge, the strip up to the new edge is plain black.
static int is_cg(int id,u8*e,Box*b){ int t=*(short*)(e+0xc),w,h; if(!g_box_cg||t<0||t>1023||!is_script(id)||g_pic[t].v==2)return 0; texdim(t,&w,&h); return cg_size(w,h)&&b->y1-b->y0>=500&&b->y1-b->y0<=h*1.5f&&upright(e); }
static void cg_edges(int id,u8*e,Box*b,Xf*t){ u8*pool=(u8*)U32(0x7b56ec); int i; if(!upright(e)||!U32(0x713ea4))return;
  t->black=1; t->et=b->y0>-D/2&&b->y0<=20; t->eb=b->y1<544+D/2&&b->y1>=524;
  for(i=0;i<MAXE;i++){ u8*q=pool+i*ENT; Box o; if(i==id||!q[0]||!q[0x4b])continue; bounds(q,&o); if(!is_cg(i,q,&o)||o.x1<b->x0+8||o.x0>b->x1-8)continue; // the next picture of a scrolling CG is already there
    if(o.y0<=b->y1+1&&o.y0>b->y0+1&&o.y1>544+D/2)t->eb=0; if(o.y1>=b->y0-1&&o.y1<b->y1-1&&o.y0<-D/2)t->et=0; } }
// Scenes (trials, minigames): whatever touches the old top or bottom edge continues to the new one; its outermost pixels are repeated, nothing is stretched.
static void reach_edges(u8*e,Box*b,Xf*t){ if(g_menu||!upright(e))return; t->et=b->y0>-D/2&&b->y0<=1.5f&&b->y1>b->y0+8; t->eb=b->y1<544+D/2&&b->y1>=542.5f&&b->y1>b->y0+8; }
static void classify(int id,u8*e,Xf*t){
  Box b; bounds(e,&b); int tex=*(short*)(e+0xc),w,h; float k=VH/544,H=b.y1-b.y0,W=b.x1-b.x0; texdim(tex,&w,&h);
  t->sx=1;t->ox=0;t->sy=1;t->oy=D/2;t->kind=0;
  t->et=t->eb=t->black=t->cut=t->ext=0;
  if(g_ret[id][0]==0x4e83da){ t->sy=k;t->oy=0;t->kind=5; return; }                   // previous-frame trail effect: 1:1 or it creeps down every frame
  if(tex>=0&&w==(int)F32(0x70d7b8)&&h==(int)F32(0x70d7bc)){ t->sy=k;t->oy=0;t->kind=5; return; }     // screen capture
  if(H>=540&&tex<0){ t->sy=k;t->oy=0;t->kind=1; return; }                          // fades and shades cover
  if(is_monomi(id)){ if(g_scr&S_WAVE&&is_wave(id)){ t->oy=D;t->kind=4; return; } if(W>=950&&H<540){ t->ext=1; return; } }
  if(g_ret[id][1]==0x5240db){ t->oy=D/2; return; }                                   // handbook map keeps its size, markers sit on it
  { int p=place(id,e,&b); if(p>=0){ t->oy=p==T?0:p==B?D:p==C?D/2:(b.y0+b.y1)/2*(k-1); t->kind=p==T?3:p==B?4:p==C?0:12;
    if(w==222&&h==544&&upright(e))t->et=1;                                            // the CASE plate above the portrait grows up to the edge
    return; } }
  if(g_scr&S_PANIC&&w==960&&h==544){ t->sy=k;t->oy=0;t->kind=1; return; }              // Panic Talk's frame runs along the screen edges
  if(g_scr&S_CUTIN&&!(g_scr&S_OVER)&&is_script(id)&&tex>=0){ t->sy=k;t->oy=0;t->sx=k;t->ox=480*(1-k);t->kind=2; return; } // cut-ins grow as one picture
  if(g_scr&S_DEBATE&&w==246&&h==544){ t->sy=k;t->oy=0;t->kind=1; return; }             // slanted side frame joins the top and bottom pieces
  if(is_script(id)&&w==128&&h==544&&b.x0<=1){ t->oy=D;t->kind=4; if(upright(e))t->et=1; return; } // speaker strip stands on the bottom edge
  if(is_cg(id,e,&b)){ t->kind=8; cg_edges(id,e,&b,t); return; }
  if(is_script(id)&&tex>=0&&w<=64&&h<=64&&b.x0<=1&&b.x1>=959&&b.y0<=1&&b.y1>=543){ t->sy=k;t->oy=0;t->kind=1; return; } // plain fills cover
  if(is_script(id)&&!g_menu&&H>=540&&tex<1024&&g_pic[tex].v!=2){ t->kind=9; if(g_box_cg)t->cut=1; else reach_edges(e,&b,t); return; }
  if(is_script(id)&&tex<1024&&g_pic[tex].school&&upright(e)){ t->kind=10; t->et=b.y0>-D/2&&b.y0<=20; t->eb=b.y1<544+D/2&&b.y1>=524; return; }
  if(H>=540){ t->sy=k;t->oy=0;t->sx=k;t->ox=480*(1-k);t->kind=2; return; }    // pictures fill, sides are trimmed
  if(is_hud(id)){ t->oy=0;t->kind=3; return; }
  if(tex<0&&W>=950){ t->sy=k;t->oy=0;t->kind=1; return; }                          // half-screen shades meet in the middle and cover
  if(g_dlg&&w==32&&h==296){ t->oy=D;t->kind=4; return; }                           // speaker name, written upwards
  if(w==58&&h==58&&fabsf(b.x0-460)<1){ t->oy=b.y0<100?0:D; t->kind=t->oy==0?3:4; return; } // look up / look down arrows
  if(is_script(id)&&W>=300&&b.y0>=544){ t->oy=D;t->kind=4; return; }               // waiting below the screen
  if(is_side()&&((w==84&&h==84)||(w==320&&h==40))){ t->oy=D;t->kind=4; return; }   // pointer over a place, moves with the scenery
  if(is_script(id)&&w==32&&h==32&&W<=33&&H>=100&&!upright(e)){ t->ext=1; return; } // crosshair lines run to the edges
  if(((w==154&&h==38)||(w==160&&h==34)||(w==150&&h==32)||(w==208&&h==32)||(w==194&&h==44)||(w==172&&h==44)||(w==156&&h==76))&&b.y0>=445){ t->oy=D;t->kind=4; return; }                       // HELP / CLOSE / CONTROLS buttons
  if(is_script(id)&&w==960&&h==418){ t->sy=(H+D/2)/H;t->oy=D/2+b.y0-b.y0*t->sy;t->kind=7; return; } // menu backing reaches the bottom
  if(is_script(id)&&tex>=0){ if(g_box_cg)t->cut=1; else reach_edges(e,&b,t); }           // everything else is centred
}
/* ---------- text: letters live in their own list, positions relative to a text window ---------- */
typedef struct{int grp;float x0,y0,x1,y1,oy;int on;}Line;
static Line g_ln[512]; static int g_nln; static u8*g_gl[1536]; static short g_gi[1536]; static float g_gs[1536][7]; static int g_ngl;
#define GX(e) F32(0x7a98c8+(e)[1]*60)
#define GY(e) (F32(0x7a98cc+(e)[1]*60)-272)                                     // the game subtracts half its canvas height here
static float text_offset(Line*l){ float c=(l->y0+l->y1)/2; if(g_scr&S_CTRL&&c<=90)return 0;       // title of the controls page
  return g_dlg&&(c>=350||(g_scr&S_CHOICE&&c>=180))?D:D/2; }                       // dialogue and answers go down with the box
static void text_begin(void){
  u8*pool=(u8*)U32(0x7a98ac); short*list=(short*)P(0x7adf60); int i,j; g_ngl=g_nln=0; if(!pool)return;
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
static int __cdecl hk_text(int layer){ int r; if(!g_on||g_thumb)return ((int(*)(int))P(0x4fac70))(layer); text_begin(); r=((int(*)(int))P(0x4fac70))(layer); text_end(); return r; }
typedef int(*Build)(int,void*,int);
static int __cdecl hk_build(int id,void*buf,int slot){
  Build o=(Build)P(0x509220); if(!g_on||g_thumb||(u32)id>=MAXE)return o(id,buf,slot);
  u8*e=(u8*)U32(0x7b56ec)+id*ENT; float sv[8]; short v[4]; Xf t; int i;
  memcpy(sv,e+0x28,32); memcpy(v,e+0x20,8); classify(id,e,&t);
  if(g_nrec<4096){ Rec*r=&g_rec[g_nrec++]; r->id=id;r->tex=*(short*)(e+0xc);texdim(r->tex,&r->tw,&r->th);r->lay=e[8]|(e[5]<<8);r->kind=t.kind;
    r->x0=sv[0];r->y0=sv[4];r->x1=sv[3];r->y1=sv[7];if(e[4]){r->x1=sv[2];r->y1=sv[6];}r->r0=g_ret[id][0];r->r1=g_ret[id][1];memcpy(r->rgba,e+0x48,4);r->tri=e[4];r->clip=e[9];}
  float*x=(float*)(e+0x28),*y=(float*)(e+0x38);
  if(t.et||t.eb){ short*q=(short*)(e+0x20); int a=y[0]<=y[1]?0:1,b=1-a; float k=(q[b]-q[a])/(y[b]-y[a]),va=q[a],vb=q[b],ya=y[a],yb=y[b];  // q[0],q[2] top row of the texture, q[1],q[3] bottom
    if(t.et){ float n=-t.oy; q[a]=q[a+2]=(short)floorf(va+(n-ya)*k+.5f); y[a]=y[a+2]=n; } if(t.eb){ float n=544+D/2; q[b]=q[b+2]=(short)floorf(vb+(n-yb)*k+.5f); y[b]=y[b+2]=n; } }
  if(t.ext)for(i=0;i<4;i++){ if(y[i]<=.5f)y[i]=-D/2; else if(y[i]>=543.5f)y[i]=544+D/2; }
  for(i=0;i<4;i++){ x[i]=x[i]*t.sx+t.ox; y[i]=(y[i]*t.sy+t.oy)*S; }   // shader divides by 272, so go back to 0..544
  for(i=0;i<4;i++)if(fabsf(x[i]-960)<.3f)x[i]=960.5f;                                // or the last column of pixels stays unpainted
  if(t.kind==5) for(i=0;i<4;i++)((short*)(e+0x20))[i]=(short)(v[i]*VH/544+.5f);
  i=o(id,buf,slot); memcpy(e+0x28,sv,32); memcpy(e+0x20,v,8); return i;
}
static int g_mirror;
static int __cdecl hk_draw(int id,int a,int b){
  Build o=(Build)P(0x509760); u8*e=(u8*)U32(0x7b56ec)+id*ENT; if(!g_on||g_thumb||(u32)id>=MAXE)return o(id,(void*)a,b);
  short*c=(short*)(e+0xe),sv[4]; Xf t; int r; classify(id,e,&t); g_mirror=t.black?2:t.kind==10&&(t.et||t.eb)?3:(t.et||t.eb)?1:0; memcpy(sv,c,8); u8 clip=e[9];
  if(t.cut&&!e[9]&&e[6]!=6){ e[9]=1; c[0]=-2000;c[1]=2000;c[2]=(short)ceilf(D/2*S);c[3]=(short)floorf((544+D/2)*S); } else
  if(e[9]){ c[0]=(short)floorf(c[0]*t.sx+t.ox); c[1]=(short)ceilf(c[1]*t.sx+t.ox);                         // clip box, order x0,x1,y0,y1
    int c2=c[2],c3=c[3]; c[2]=c2<=0&&c2>-1000?0:(short)floorf((c2*t.sy+t.oy)*S); if(c3>=543&&c3<2000)c[3]=544; else c[3]=(short)ceilf((c3*t.sy+t.oy)*S); }
  r=o(id,(void*)a,b); memcpy(c,sv,8); e[9]=clip; g_mirror=0; return r;
}
static void __cdecl hk_bind(int tex,int filt,int addr){                           // texture binding for sprites; g_mirror 1 = repeat edge pixels, 2 = black outside, 3 = mirror
  void(*o)(int,int,int)=(void*)P(0x50af00); if(!g_mirror){o(tex,filt,addr);return;}
  U32(0x7b676c)=0xffffffff; o(tex,0,2); u8*rec=(u8*)U32(0x7b56e4)+tex*0x44; if((u32)tex>0x3ff||rec[0x10]!=1||rec[0x14]||*(short*)(rec+0x22)>0)return;
  int f=*(int*)(*(u8**)(*(u8**)(rec+4)+0x48)+0x2c); u8*ctx=((u8*(*)(void))P(0x4ed6d0))();
  ((void(__thiscall*)(void*,void*,int,int,int,int,int))P(0x571220))(*(void**)(ctx+0xc),rec,f,f,1,g_mirror,0); U32(0x7b676c)=0xffffffff; }
// Runs inside the game's Direct3D sampler code (edi = its renderer, ebp-0x20 = stage). Enum -> D3DTADDRESS: 0 wrap, 1 clamp, 2 = ours: solid black outside the picture, 3 = ours: mirror.
static int __cdecl __attribute__((used)) addr_c(u8*rend,int v,u8*bp){ if(v==0)return 1; if(v==3)return 2; if(v!=2)return 3;
  void*dev=*(void**)(rend+0x4a0); int stage=*(int*)(bp-0x20); (*(HRESULT(WINAPI***)(void*,DWORD,DWORD,DWORD))dev)[69](dev,stage,4,0xFF000000); return 4; }
static void __attribute__((naked)) hk_addr(void){ __asm__("pushl %ebp\n\tpushl 8(%esp)\n\tpushl %edi\n\tcall _addr_c\n\taddl $12,%esp\n\tret"); }
static void*__cdecl hk_alloc(void*p){                                   // remember which game code made each sprite
  void*r=((void*(*)(void*))P(0x5099b0))(p); u32*f=(u32*)__builtin_frame_address(0);
  if(r){ u32 id=((u8*)r-(u8*)U32(0x7b56ec))/ENT; if(id<MAXE){ u32*f1=(u32*)f[0]; g_ret[id][0]=f1[1]-(u32)g_base+0x400000;
    u32*f2=(u32*)f1[0]; g_ret[id][1]=((u8*)f2>(u8*)f1&&(u8*)f2<(u8*)f1+0x10000)?f2[1]-(u32)g_base+0x400000:0; } }
  return r;
}
/* ---------- 3D ---------- */
// Also used for the glow: a separate pass that draws only the shining parts of the scene and is laid over it.
static void __cdecl hk_vp(int which){                                   // uploaded copy only; game logic keeps its own camera
  ((void(*)(int))P(0x4ed6e0))(which); if(!g_on)return;
  float*m=(float*)U32(which==0?0x7b6dd0:which==1?0x7b6dd4:0x7b6dd8); int i; float d=is_side()?1-S:0; for(i=1;i<16;i+=4)m[i]=m[i]*S-m[i+2]*d;   // side view: keep the bottom edge, all the extra room is sky
}
static void __cdecl hk_aspect(float w,float h){ ((void(*)(float,float))P(0x4ea2d0))(w,g_on?h*S:h); }
/* ---------- screen grabs / save thumbnails ---------- */
static int __cdecl hk_grab(int t,int y,int h,int f){ if(g_on&&h==544)h=(int)(VH+.5f); return ((int(*)(int,int,int,int))P(0x50a350))(t,y,h,f); }
static void __cdecl hk_th1(void){ g_thumb=1; ((void(*)(void))P(0x4efc60))(); g_thumb=0; }

static void __cdecl hk_quad(u32*info,int stride){                              // the original quad starts a quarter pixel low: top row never painted
  u8*bp=(u8*)((u32*)__builtin_frame_address(0))[0];
  if(U32(0x713ea4)){ *(float*)(bp-0x34)=1/g_h; *(float*)(bp-0x30)=-1/g_w; *(float*)(bp-0x20)=0; info[3]=4; info[2]=6; }
  ((void(*)(u32*,int))P(0x514ff0))(info,stride); }
static const Patch PT[]={
 {0x4ed97e,0x6788d8,&VH,0},{0x50aaca,0x6788d8,&VH,0},{0x4ee1c4,0x69a17c,&ASP,0},{0x4ee2e3,0x69a178,&IASP,0},
 {0x4ee81f,0x698df8,&VH1,0},{0x4ee8bc,0x698df8,&VH1,0},{0x4eedac,0x698df8,&VH1,0},{0x4eee20,0x698df8,&VH1,0},
 {0x4244e7,0x67a114,&LOADY,0},
 {0x4ee779,0x4ed6e0,hk_vp,1},{0x4ee7e3,0x4ed6e0,hk_vp,1},{0x4ee880,0x4ed6e0,hk_vp,1},{0x4ee91e,0x4ed6e0,hk_vp,1},
 {0x4ed485,0x4ea2d0,hk_aspect,1},{0x4ef1f5,0x4ea2d0,hk_aspect,1},
 {0x50b3af,0x509220,hk_build,1},{0x50c54f,0x509220,hk_build,1},{0x50b423,0x509760,hk_draw,1},{0x50c5fe,0x509760,hk_draw,1},
 {0x4ee5c5,0x4efc60,hk_th1,1},{0x4ef5a9,0x4ed6e0,hk_vp,1},
 {0x42881b,0x50a350,hk_grab,1},{0x428957,0x50a350,hk_grab,1},{0x4289fb,0x50a350,hk_grab,1},{0x428b37,0x50a350,hk_grab,1},{0x428c45,0x50a350,hk_grab,1},{0x428d82,0x50a350,hk_grab,1},{0x428eb3,0x50a350,hk_grab,1},{0x4292c7,0x50a350,hk_grab,1},{0x42b8d0,0x50a350,hk_grab,1},{0x430742,0x50a350,hk_grab,1},{0x4307bb,0x50a350,hk_grab,1},{0x43239d,0x50a350,hk_grab,1},{0x4326f4,0x50a350,hk_grab,1},{0x433e24,0x50a350,hk_grab,1},{0x433e53,0x50a350,hk_grab,1},{0x468761,0x50a350,hk_grab,1},{0x47afff,0x50a350,hk_grab,1},{0x47b02e,0x50a350,hk_grab,1},{0x4b1b27,0x50a350,hk_grab,1},{0x4b1bf7,0x50a350,hk_grab,1},{0x4f01de,0x50a350,hk_grab,1},{0x5033fc,0x50a350,hk_grab,1},{0x518340,0x50a350,hk_grab,1},{0x51db21,0x50a350,hk_grab,1},{0x53f3db,0x50a350,hk_grab,1},
 {0x5098c6,0x50af00,hk_bind,1},{0x5098da,0x50af00,hk_bind,1},{0x5ba861,0x609000,hk_addr,1},{0x5ba89e,0x609000,hk_addr,1},
 {0x4edc7e,0x514ff0,hk_quad,1},{0x50c5df,0x4fac70,hk_text,1},{0x50c627,0x4fac70,hk_text,1},
 {0x509f7d,0x5099b0,hk_alloc,1},{0x50a10d,0x5099b0,hk_alloc,1},{0x50b472,0x5099b0,hk_alloc,1},{0x50b87d,0x5099b0,hk_alloc,1},{0x50bb96,0x5099b0,hk_alloc,1},{0x50c0c3,0x5099b0,hk_alloc,1},{0x50c683,0x5099b0,hk_alloc,1},{0x50cec3,0x5099b0,hk_alloc,1},{0x50d4f3,0x5099b0,hk_alloc,1},{0x50d82b,0x5099b0,hk_alloc,1},{0x50e82e,0x5099b0,hk_alloc,1},
};
#define NP (int)(sizeof PT/sizeof*PT)
// The dr2610_* exports exist only for testing the layout code outside the game, and are not in the release build.
EX void __cdecl dr2610_group(void*ret){memcpy(g_ret,ret,sizeof g_ret);group();}
EX void __cdecl dr2610_text(int end){end?text_end():text_begin();}
EX int __cdecl dr2610_setup(u8*base,int w,int h){
  int i,bad=0; g_base=base; for(i=0;i<NP;i++) if(!check(&PT[i])){logf_("unexpected bytes at %x\n",PT[i].at);bad++;}
  if(bad)return -1;
  float a=(float)w/h; if(w<640||a<1.30f||a>1.70f){logf_("window %dx%d is not 16:10-like, staying off\n",w,h);return 0;}
  VH=960.f*h/w+0.001f; VH1=VH-1; S=544/VH; D=VH-544; LOADY=480+D; ASP=(1.f/h)*w; IASP=(float)h/w;
  g_w=w;g_h=h; for(i=0;i<NP;i++)put(&PT[i]);
  g_on=1; logf_("active: window %dx%d, virtual canvas 960x%.1f\n",w,h,VH); return 1;
}
#ifdef DR2610_DEV
/* ---------- F10 capture ---------- */
static void capture(void){
  static int n; char p[MAX_PATH+64]; snprintf(p,sizeof p,"%sdr2_1610_captures",g_dir); CreateDirectoryA(p,0);
  int i; RECT r; HWND hw=GetForegroundWindow(); GetClientRect(hw,&r); int w=r.right,h=r.bottom; if(w<16||h<16)return;
  POINT o={0,0}; ClientToScreen(hw,&o); SYSTEMTIME t; GetLocalTime(&t); n++; char nm[64]; snprintf(nm,sizeof nm,"%02d%02d%02d_%02d",t.wHour,t.wMinute,t.wSecond,n);
  int q=w>1500?2:1,W=w/q,H=h/q,st=(W*3+3)&~3; FILE*f;
  BITMAPINFO bi; memset(&bi,0,sizeof bi); bi.bmiHeader.biSize=40;bi.bmiHeader.biWidth=W;bi.bmiHeader.biHeight=H;bi.bmiHeader.biPlanes=1;bi.bmiHeader.biBitCount=24;bi.bmiHeader.biSizeImage=st*H;
  void*bits=0; HDC sd=GetDC(0),md=CreateCompatibleDC(sd); HBITMAP bm=CreateDIBSection(sd,&bi,DIB_RGB_COLORS,&bits,0,0);
  if(bm){ HGDIOBJ old=SelectObject(md,bm); SetStretchBltMode(md,HALFTONE); StretchBlt(md,0,0,W,H,sd,o.x,o.y,w,h,SRCCOPY); GdiFlush();
    snprintf(p,sizeof p,"%sdr2_1610_captures\\%s.bmp",g_dir,nm); f=fopen(p,"wb");
    if(f){ BITMAPFILEHEADER fh={0x4d42,54+st*H,0,0,54}; fwrite(&fh,14,1,f);fwrite(&bi.bmiHeader,40,1,f);fwrite(bits,st*H,1,f);fclose(f);} SelectObject(md,old);DeleteObject(bm);} DeleteDC(md);ReleaseDC(0,sd);
  snprintf(p,sizeof p,"%sdr2_1610_captures\\%s.txt",g_dir,nm); f=fopen(p,"w"); if(!f)return;
  fprintf(f,"window %dx%d VH %.2f sprites %d view %d\nid tex texsize layer kind x0 y0 x1 y1 tri clip rgba caller caller2\n",w,h,VH,g_nrec,*P(0x7a8276));
  for(i=0;i<g_nrec;i++){Rec*c=&g_rec[i];fprintf(f,"%d %d %dx%d %x %d %.1f %.1f %.1f %.1f %d %d %02x%02x%02x%02x %x %x\n",c->id,c->tex,c->tw,c->th,c->lay,c->kind,c->x0,c->y0,c->x1,c->y1,c->tri,c->clip,c->rgba[0],c->rgba[1],c->rgba[2],c->rgba[3],c->r0,c->r1);}
  fprintf(f,"text lines %d\n",g_nln); for(i=0;i<g_nln;i++)fprintf(f,"T %d %.1f %.1f %.1f %.1f moved %.1f\n",g_ln[i].grp,g_ln[i].x0,g_ln[i].y0,g_ln[i].x1,g_ln[i].y1,g_ln[i].oy);
  fclose(f); MessageBeep(MB_OK);
}
#endif
static void __cdecl hk_frame(void){
  g_nrec=0; if(g_on)group(); ((void(*)(void))P(0x4ee350))();
#ifdef DR2610_DEV
  static int k10; DWORD pid=0; GetWindowThreadProcessId(GetForegroundWindow(),&pid); if(pid!=GetCurrentProcessId())return;
  int b=GetAsyncKeyState(VK_F10)<0; if(b&&!k10)capture(); k10=b;
#endif
}
/* ---------- start-up: the game asks its display object for the width, right before sizing its buffers ---------- */
static const Patch PF={0x4eeb14,0x4ee350,hk_frame,1};
static int __fastcall hk_width(int*disp,int edx){ static int done; (void)edx; int w=disp[2],h=disp[3],full=disp[8];
  if(!done){ done=1; int r[4]={0,0,w,h}; if(full)((void*(*)(int*))P(0x5726b0))(r);
    logf_("display %dx%d, fullscreen %d, desktop %dx%d, renderer %s\n",w,h,full,r[2],r[3],U32(0x713ea4)?"Direct3D 9":"OpenGL");
    dr2610_setup(g_base,r[2],r[3]); if(check(&PF))put(&PF); }
  return w; }
static const Patch PI={0x4ed925,0x57d120,hk_width,1};
typedef HRESULT(WINAPI*Cmp)(const char*,UINT,const void*,void*,const char*,const char*,DWORD,void**,void**,void**);
HRESULT WINAPI my_D3DXCompileShader(const char*a,UINT b,const void*c,void*d,const char*e,const char*f,DWORD g,void**h,void**i,void**j){
  static Cmp r; if(!r){char p[MAX_PATH+20];GetSystemDirectoryA(p,MAX_PATH);strcat(p,"\\d3dx9_43.dll");HMODULE m=LoadLibraryA(p);r=m?(Cmp)GetProcAddress(m,"D3DXCompileShader"):0;}
  return r?r(a,b,c,d,e,f,g,h,i,j):E_FAIL; }
BOOL WINAPI DllMain(HINSTANCE h,DWORD why,LPVOID x){ (void)x; if(why==DLL_PROCESS_ATTACH){
  g_self=h; DisableThreadLibraryCalls(h); GetModuleFileNameA(h,g_dir,MAX_PATH); char*s=strrchr(g_dir,'\\'); if(s)s[1]=0;
  char ex[MAX_PATH]; GetModuleFileNameA(0,ex,MAX_PATH); s=strrchr(ex,'\\'); if(s&&!_stricmp(s+1,"DR2_us.exe")){
    g_base=(u8*)GetModuleHandleA(0);
#ifdef DR2610_DEV
    char p[MAX_PATH+32]; snprintf(p,sizeof p,"%sdr2_1610.log",g_dir); DeleteFileA(p);
#endif
    logf_("DR2 16:10 patch, dev build\n");
    if(((IMAGE_NT_HEADERS*)(g_base+((IMAGE_DOS_HEADER*)g_base)->e_lfanew))->OptionalHeader.SizeOfImage>0x469000&&check(&PI))put(&PI); else logf_("game exe not recognised, staying off\n"); } }
  return TRUE; }
