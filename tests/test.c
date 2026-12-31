#include "geo3d.h"
#include "ui.h"
#include "render3d.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <math.h>

#ifdef ARM_TEST
static volatile int failure_line;
#undef assert
#define assert(expr) do { if (!(expr)) { failure_line=__LINE__; return_on_error(); } } while(0)
__attribute__((noreturn,noinline)) static void return_on_error(void) {
  __asm__ volatile ("bkpt 0");
  for (;;) {}
}
#endif

static int scans, strips;
static const int sequence[]={eadk_key_right,eadk_key_up,eadk_key_plus,
  eadk_key_left,eadk_key_minus,eadk_key_down,eadk_key_ok,eadk_key_back};

eadk_keyboard_state_t eadk_keyboard_scan(void) {
  int k=scans++;
  if (k%2 || k/2>=8) return 0;
  return 1ULL<<sequence[k/2];
}
void eadk_timing_msleep(uint32_t ms) { (void)ms; assert(scans<20); }
static void check_rect(eadk_rect_t r) {
  assert(r.width && r.height && r.x+r.width<=320 && r.y+r.height<=240);
}
void eadk_display_push_rect_uniform(eadk_rect_t r,eadk_color_t c) { (void)c; check_rect(r); }
void eadk_display_push_rect(eadk_rect_t r,const eadk_color_t *p) {
  check_rect(r); assert(p); strips++;
}
void eadk_display_draw_string(const char *s,eadk_point_t p,bool large,eadk_color_t fg,eadk_color_t bg) {
  (void)fg; (void)bg;
  assert(!large && p.x+7*strlen(s)<=320 && p.y+14<=240);
}

static void equal(Fraction a,Fraction b) {
  assert(a.den>0 && a.num==b.num && a.den==b.den && !math_error);
}
static void arithmetic(void) {
  Fraction q;
  assert(parse_fraction("-15/30",&q)); equal(q,fraction(1,-2));
  assert(!parse_fraction("1/0",&q) && !parse_fraction("4/",&q));
  assert(!parse_fraction("9223372036854775808",&q));
  assert(!parse_fraction("--1",&q) && !parse_fraction("1//2",&q));
  equal(mul(fraction(INT64_MAX,3),fraction(3,INT64_MAX)),Q(1));
  for (int a=-12;a<=12;a++) for (int b=1;b<=10;b++)
    for (int c=-12;c<=12;c++) for (int d=1;d<=10;d++) {
      Fraction x=fraction(a,b),y=fraction(c,d);
      equal(add(x,y),fraction(a*d+b*c,b*d));
      equal(sub(x,y),fraction(a*d-b*c,b*d));
      equal(mul(x,y),fraction(a*c,b*d));
      if (c) equal(divide(x,y),fraction(a*d,b*c));
    }
  add(Q(INT64_MAX),Q(1)); assert(math_error==RANGE_ERROR); math_error=EXACT_OK;
  mul(Q(INT64_MAX),Q(2)); assert(math_error==RANGE_ERROR); math_error=EXACT_OK;
  divide(Q(1),Q(0)); assert(math_error==ZERO_DIVISOR); math_error=EXACT_OK;
  exact_sqrt(Q(-1)); assert(math_error==NEGATIVE_ROOT); math_error=EXACT_OK;
  for (int n=0;n<2000;n++) for (int d=1;d<=40;d++) {
    Fraction a=fraction(n,d); ExactSqrt r=exact_sqrt(a);
    equal(mul(square(r.factor),Q(r.rad*r.second)),a);
    for (int k=2;k*k<=r.rad;k++) assert(r.rad%(k*k));
  }
  char out[100];
  format_root(out,exact_sqrt(fraction(12,25))); assert(!strcmp(out,"2*sqrt(3)/5"));
  format_root(out,exact_sqrt(fraction(3,2))); assert(!strcmp(out,"sqrt(6)/2"));
  format_root(out,exact_sqrt(Q(2147483647LL*2147483647LL)));
  assert(!strcmp(out,"2147483647"));
  format_decimal(out,sqrt(3)); assert(!strcmp(out,"1,732"));
}

static Vec xyz(int x,int y,int z) { return vec(Q(x),Q(y),Q(z)); }
static Object obj(Kind k,Vec p) {
  Object o={.kind=k,.p=p,.dir={{Q(0),Q(0),Q(0)}},.d=Q(0)};
  return o;
}

static void geometry(void) {
  Report r;
  Vec target=vec(fraction(-1,2),fraction(3,5),fraction(5,7));
  for (int i=1;i<200;i++) {
    Object o[3]={obj(PLANE,xyz(i%5,2,-1)),obj(PLANE,xyz(3,i%9,-2)),obj(PLANE,xyz(1,-2,i%7))};
    for (int j=0;j<3;j++) o[j].d=neg(dot(o[j].p,target));
    bool independent=dot(cross(o[0].p,o[1].p),o[2].p).num!=0;
    solve(&r,MEET_PPP,o);
    assert(!r.failed && r.saved_count==1);
    Object a=r.objects[0];
    assert((a.kind==POINT)==independent);
    for (int j=0;j<3;j++) {
      equal(dot(o[j].p,a.p),neg(o[j].d));
      if (a.kind==LINE) equal(dot(o[j].p,a.dir),Q(0));
    }
    Object proj[]={obj(POINT,xyz(i%6,i%7,-3)),o[0]};
    solve(&r,FOOT_PLANE,proj);
    assert(!r.failed && r.saved_count==2);
    equal(dot(o[0].p,r.objects[0].p),neg(o[0].d));
    assert(is_zero(cross(r.objects[1].p,o[0].p)));
  }
  Object invalid[]={obj(LINE,xyz(0,0,0)),obj(PLANE,xyz(1,1,1))};
  solve(&r,MEET_LP,invalid); assert(r.failed && !r.saved_count);
  Object unit[]={obj(POINT,xyz(0,0,0)),obj(VECTOR,xyz(0,0,0))};
  solve(&r,PLANE_AN,unit); assert(r.failed && !r.saved_count);
  Item items[SCENE_LIMIT];
  for (int i=0;i<SCENE_LIMIT;i++) {
    items[i].object=obj((Kind)(i%4),xyz(2-i,i+1,-2));
    items[i].object.dir=xyz(1,i,-2);
    items[i].connect=-1;
    strcpy(items[i].name,"Z");
  }
  render3d(items,SCENE_LIMIT);
  assert(strips==8*16);
}
int main(void) {
  arithmetic();
  geometry();
#ifndef ARM_TEST
  puts("OK - fractions, racines, Gauss, projections et scene de 32 objets");
#endif
  return 0;
}
