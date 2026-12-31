#include "render3d.h"
#include "ui.h"
#include <math.h>
#include <string.h>
#include <stdlib.h>

#define WIDTH 320
#define HEIGHT 188
#define TOP 29
#define STRIP 12
#define NAVY 0x222c
#define GRID 0xdedc
#define VIOLET 0x71ba
#define SKY 0x2559
#define PINE 0x0470
#define CORAL 0xe9a6

typedef struct { float x,y,z; } V3;
typedef struct { float x,y; } Pixel;
typedef struct {
  int x,y,end_x,end_y,dx,dy,sx,error;
  eadk_color_t color;
} Stroke;
typedef struct { int x,y; const char *name; eadk_color_t color; } Caption;

static eadk_color_t pixels[STRIP][WIDTH];
static Stroke strokes[SCENE_LIMIT*10+48];
static Caption labels[SCENE_LIMIT+4];
static int nstrokes,nlabels;
static float cs,sn,ce,se,zoom,extent;

static V3 vector3(Vec v) {
  return (V3){(float)value(v.c[0]),(float)value(v.c[1]),(float)value(v.c[2])};
}
static V3 plus(V3 a,V3 b) { return (V3){a.x+b.x,a.y+b.y,a.z+b.z}; }
static V3 times(V3 a,float t) { return (V3){a.x*t,a.y*t,a.z*t}; }
static V3 product(V3 a,V3 b) {
  return (V3){a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};
}
static float length(V3 v) {
  return sqrtf(v.x*v.x+v.y*v.y+v.z*v.z);
}
static V3 unit(V3 v) {
  float m=fmaxf(fabsf(v.x),fmaxf(fabsf(v.y),fabsf(v.z)));
  if (!m) return (V3){0,0,0};
  V3 a=times(v,1.f/m);
  return times(a,1.f/length(a));
}
static Pixel project(V3 p) {
  return (Pixel){159.5f+zoom*(cs*p.x-sn*p.y),93.5f+zoom*(se*(sn*p.x+cs*p.y)-ce*p.z)};
}

static int region(Pixel p) {
  return (p.x<0?1:p.x>WIDTH-1?2:0) | (p.y<0?4:p.y>HEIGHT-1?8:0);
}

// Cohen-Sutherland avant conversion en entiers. Pas de coordonnee hors ecran.
static bool clip(Pixel *a,Pixel *b) {
  for (int i=0;i<8;i++) {
    int u=region(*a),v=region(*b);
    if (!(u|v)) return true;
    if (u&v) return false;
    int side=u?u:v;
    Pixel p;
    if (side&12) {
      if (b->y==a->y) return false;
      p.y=(side&4)?0:HEIGHT-1;
      p.x=a->x+(b->x-a->x)*((p.y-a->y)/(b->y-a->y));
    } else {
      if (b->x==a->x) return false;
      p.x=(side&1)?0:WIDTH-1;
      p.y=a->y+(b->y-a->y)*((p.x-a->x)/(b->x-a->x));
    }
    if (!isfinite(p.x) || !isfinite(p.y)) return false;
    if (u) *a=p; else *b=p;
  }
  return false;
}

static void stroke(Pixel a,Pixel b,eadk_color_t color) {
  if (nstrokes >= (int)(sizeof(strokes)/sizeof(*strokes)) ||
      !isfinite(a.x) || !isfinite(a.y) || !isfinite(b.x) || !isfinite(b.y) || !clip(&a,&b)) return;
  if (a.y>b.y) { Pixel t=a; a=b; b=t; }
  int x=(int)(a.x+0.5f),y=(int)(a.y+0.5f),xx=(int)(b.x+0.5f),yy=(int)(b.y+0.5f);
  int dx=xx>x?xx-x:x-xx,dy=y-yy;
  strokes[nstrokes++]=(Stroke){x,y,xx,yy,dx,dy,xx>x?1:-1,dx+dy,color};
}
static void segment(V3 a,V3 b,eadk_color_t c) { stroke(project(a),project(b),c); }

// L'etat de Bresenham survit au passage d'une bande a la suivante.
static void paint(void) {
  for (int top=0;top<HEIGHT;top+=STRIP) {
    memset(pixels,255,sizeof(pixels));
    int h=top+STRIP>HEIGHT?HEIGHT-top:STRIP;
    for (int i=0;i<nstrokes;i++) {
      Stroke *s=&strokes[i];
      while (s->y<top+h) {
        pixels[s->y-top][s->x]=s->color;
        if (s->x==s->end_x && s->y==s->end_y) { s->y=HEIGHT; break; }
        int twice=2*s->error;
        if (twice>=s->dy) { s->error+=s->dy; s->x+=s->sx; }
        if (twice<=s->dx) { s->error+=s->dx; s->y++; }
      }
    }
    eadk_display_push_rect((eadk_rect_t){0,TOP+top,WIDTH,h},pixels[0]);
  }
  for (int i=0;i<nlabels;i++) {
    Caption a=labels[i];
    eadk_display_draw_string(a.name,(eadk_point_t){a.x,a.y+TOP},false,a.color,WHITE);
  }
}

static void caption(Pixel p,const char *name,eadk_color_t c) {
  if (!isfinite(p.x) || !isfinite(p.y) || region(p)) return;
  int x=(int)p.x+5,y=(int)p.y-13,w=7*(int)strlen(name);
  if (x+w>=WIDTH) x=(int)p.x-w-4;
  if (y<0) y=0;
  if (y>HEIGHT-15) y=HEIGHT-15;
  for (int i=0;i<nlabels;i++) {
    if (abs(labels[i].x-x)<w+5 && abs(labels[i].y-y)<14) y+=15;
  }
  if (y<=HEIGHT-15) labels[nlabels++]=(Caption){x,y,name,c};
}

static void arrow(V3 v,const char *name,eadk_color_t c) {
  Pixel a=project((V3){0,0,0}),b=project(v);
  stroke(a,b,c);
  float x=b.x-a.x,y=b.y-a.y,l=sqrtf(x*x+y*y);
  if (l>4) {
    x/=l; y/=l;
    stroke(b,(Pixel){b.x-6*x+3*y,b.y-6*y-3*x},c);
    stroke(b,(Pixel){b.x-6*x-3*y,b.y-6*y+3*x},c);
  }
  caption(b,name,c);
}

static V3 anchor(Object o) {
  if (o.kind!=PLANE) return vector3(o.p);
  double x=value(o.p.c[0]), y=value(o.p.c[1]), z=value(o.p.c[2]);
  double k=-value(o.d)/(x*x+y*y+z*z);
  return (V3){(float)(k*x),(float)(k*y),(float)(k*z)};
}

static void draw_item(const Item *items,int i) {
  Object o=items[i].object;
  const char *name=items[i].name;
  V3 a=anchor(o);
  if (o.kind==POINT) {
    Pixel p=project(a);
    if (items[i].connect>=0) segment(a,anchor(items[items[i].connect].object),ORANGE);
    for (int j=-2;j<=2;j++)
      stroke((Pixel){p.x-2,p.y+j},(Pixel){p.x+2,p.y+j},CORAL);
    caption(p,name,CORAL);
  } else if (o.kind==VECTOR) arrow(a,name,VIOLET);
  else if (o.kind==LINE) {
    V3 u=unit(vector3(o.dir));
    Pixel p=project(a),q=project(plus(a,times(u,extent)));
    float dx=q.x-p.x,dy=q.y-p.y,m=fmaxf(fabsf(dx),fabsf(dy));
    if (m>0.0001f) {
      float t=(WIDTH+fabsf(p.x)+fabsf(p.y))/m;
      stroke((Pixel){p.x-dx*t,p.y-dy*t},(Pixel){p.x+dx*t,p.y+dy*t},SKY);
    } else stroke(p,p,SKY);
    caption(project(plus(a,times(u,extent*.45f))),name,SKY);
  } else if (o.kind==PLANE) {
    V3 n=unit(vector3(o.p));
    V3 axis=fabsf(n.z)<.9f?(V3){0,0,1}:(V3){1,0,0};
    V3 u=times(unit(product(n,axis)),extent*.78f),v=product(n,u);
    for (int j=-2;j<=2;j++) {
      V3 b=plus(a,times(u,j*.5f)),d=plus(a,times(v,j*.5f));
      eadk_color_t col=(j==-2 || j==2)?PINE:0x9e99;
      segment(plus(b,times(v,-1)),plus(b,v),col);
      segment(plus(d,times(u,-1)),plus(d,u),col);
    }
    caption(project(plus(a,plus(u,v))),name,PINE);
  }
}

void render3d(const Item *items,int count) {
  float az=.72f,el=.48f,ratio=1;
  extent=1;
  for (int i=0;i<count;i++) {
    V3 a=anchor(items[i].object);
    extent=fmaxf(extent,fmaxf(fabsf(a.x),fmaxf(fabsf(a.y),fabsf(a.z))));
  }
  extent=fminf(extent,1.0e37f);
  banner("Geo3D Term    /    Repere 3D","Fleches Rotation   +/- Zoom   OK Reset");
  for (;;) {
    cs=cosf(az); sn=sinf(az); ce=cosf(el); se=sinf(el);
    zoom=ratio*70.f/extent;
    nlabels=nstrokes=0;
    float e=extent;
    for (int i=-4;i<=4;i++) {
      float k=i*.25f*e;
      segment((V3){-e,k,0},(V3){e,k,0},GRID);
      segment((V3){k,-e,0},(V3){k,e,0},GRID);
    }
    for (int i=0;i<count;i++) if (items[i].object.kind==PLANE) draw_item(items,i);
    arrow((V3){e,0,0},"i",CORAL);
    arrow((V3){0,e,0},"j",PINE);
    arrow((V3){0,0,e},"k",NAVY);
    caption(project((V3){0,0,0}),"O",NAVY);
    for (int i=0;i<count;i++) if (items[i].object.kind!=PLANE) draw_item(items,i);
    paint();
    int k=keypress(true);
    if (k==eadk_key_back) break;
    if (k==eadk_key_ok) { az=.72f; el=.48f; ratio=1; }
    if (k==eadk_key_left) az-=.075f;
    if (k==eadk_key_right) az+=.075f;
    if (k==eadk_key_up) el=fminf(1.57f,el+.07f);
    if (k==eadk_key_down) el=fmaxf(-1.57f,el-.07f);
    if (k==eadk_key_plus) ratio=fminf(64.f,ratio*1.14f);
    if (k==eadk_key_minus) ratio=fmaxf(.08f,ratio/1.14f);
  }
}
