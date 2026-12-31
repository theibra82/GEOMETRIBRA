#include "geo3d.h"
#include <math.h>
#include <stdarg.h>
#include <string.h>

const Task tasks[OP_COUNT] = {
  {"AB, milieu et distance","AB"}, {"Somme u + v","uv"},
  {"Combinaison a*u + b*v","uvab"}, {"Norme de u","u"},
  {"Colinearite de u et v","uv"}, {"Alignement de A, B, C","ABC"},
  {"Coplanarite de u, v, w","uvw"}, {"Coplanarite de A, B, C, D","ABCD"},
  {"Base (u,v,w) et coord. de s","uvws"},
  {"Produit, orthogonalite, angle","uv"}, {"Normale a partir de u, v","uv"},
  {"Normale au plan (ABC)","ABC"}, {"Orthogonalite de droites","lm"},
  {"Droite perpendiculaire au plan","lP"}, {"Plans perpendiculaires","PQ"},
  {"Droite par A et B","AB"}, {"Droite par A de direction u","Au"},
  {"M sur la droite ?","Ml"}, {"Plan par A de normale n","An"},
  {"Plan par A, B et C","ABC"}, {"Plan par A de directions u, v","Auv"},
  {"M dans le plan ?","MP"}, {"Deux droites","lm"}, {"Droite et plan","lP"},
  {"Deux plans","PQ"}, {"Trois plans (Gauss)","PQR"},
  {"Projete de M sur un plan","MP"}, {"Projete de M sur une droite","Ml"},
  {"Distance de deux plans","PQ"}, {"Sphere de centre C, rayon r","Cr"},
  {"Sphere de diametre [AB]","AB"}, {"Aire du triangle ABC","ABC"},
  {"Volume du tetraedre ABCD","ABCD"}
};

Kind arg_kind(char c) {
  if (c=='l' || c=='m') return LINE;
  if (c=='P' || c=='Q' || c=='R') return PLANE;
  if (c=='a' || c=='b' || c=='r') return SCALAR;
  return c >= 'A' && c <= 'Z' ? POINT : VECTOR;
}

Vec vec(Fraction x, Fraction y, Fraction z) { return (Vec){{x,y,z}}; }
static Vec origin(void) { return vec(Q(0),Q(0),Q(0)); }
Vec sum(Vec a, Vec b) {
  for (int i=0;i<3;i++) a.c[i]=add(a.c[i],b.c[i]);
  return a;
}
Vec difference(Vec a, Vec b) {
  for (int i=0;i<3;i++) a.c[i]=sub(a.c[i],b.c[i]);
  return a;
}
Vec scale(Vec a, Fraction k) {
  for (int i=0;i<3;i++) a.c[i]=mul(a.c[i],k);
  return a;
}
Fraction dot(Vec a, Vec b) {
  Fraction q=Q(0);
  for (int i=0;i<3;i++) q=add(q,mul(a.c[i],b.c[i]));
  return q;
}
Vec cross(Vec a, Vec b) {
  Vec n;
  for (int i=0;i<3;i++) {
    int j=(i+1)%3,k=(i+2)%3;
    n.c[i]=sub(mul(a.c[j],b.c[k]),mul(a.c[k],b.c[j]));
  }
  return n;
}
bool is_zero(Vec v) { return !(v.c[0].num || v.c[1].num || v.c[2].num); }
bool valid_object(Object o) {
  return !(o.kind==LINE && is_zero(o.dir)) && !(o.kind==PLANE && is_zero(o.p));
}
static int pivot(Vec u) {
  for (int i=0;i<3;i++) if (u.c[i].num) return i;
  return -1;
}
static Fraction eval_plane(Object p, Vec m) { return add(dot(p.p,m),p.d); }
static Object point(Vec a) { return (Object){.kind=POINT,.p=a}; }
static Object vector(Vec u) { return (Object){.kind=VECTOR,.p=u}; }
static Object line(Vec a, Vec u) { return (Object){.kind=LINE,.p=a,.dir=u}; }
static Object plane(Vec n, Fraction d) { return (Object){.kind=PLANE,.p=n,.d=d}; }

// PPCM des denominateurs puis PGCD du quadruplet, premier terme positif.
static Object primitive(Object p) {
  Fraction c[4]={p.p.c[0],p.p.c[1],p.p.c[2],p.d};
  Fraction l=Q(1);
  for (int i=0;i<4;i++) {
    int64_t d=c[i].den;
    l=mul(l,Q(d/gcd64(l.num,d)));
  }
  int64_t g=0;
  for (int i=0;i<4;i++) {
    c[i]=mul(c[i],l);
    g=gcd64(g,c[i].num);
  }
  int k=pivot(p.p);
  if (!g || k<0 || math_error) return p;
  if (c[k].num<0) g=-g;
  for (int i=0;i<4;i++) c[i]=Q(c[i].num/g);
  return plane(vec(c[0],c[1],c[2]),c[3]);
}

static void save(Report *r, const char *name, Object o) {
  if (r->saved_count<MAX_RESULTS && valid_object(o)) {
    r->objects[r->saved_count]=o;
    r->names[r->saved_count++]=name;
  }
}

// Mini-formateur borne. # fraction, @ triplet, $ texte.
static void append(char *buf, const char *s) {
  size_t len=strlen(buf);
  if (len+strlen(s)>=512) { math_error=RANGE_ERROR; return; }
  strcpy(buf+len,s);
}

static void row(Report *r, const char *fmt, ...) {
  char buf[512]="", tmp[44];
  va_list ap;
  va_start(ap,fmt);
  for (;*fmt;fmt++) {
    if (*fmt=='#') {
      format_fraction(tmp,va_arg(ap,Fraction)); append(buf,tmp);
    } else if (*fmt=='@') {
      Vec v=va_arg(ap,Vec);
      append(buf,"(");
      for (int j=0;j<3;j++) {
        if (j) append(buf,"; ");
        format_fraction(tmp,v.c[j]); append(buf,tmp);
      }
      append(buf,")");
    } else if (*fmt=='$') append(buf,va_arg(ap,const char *));
    else append(buf,(char[]){*fmt,0});
  }
  va_end(ap);
  const char *s=buf;
  while (*s) {
    if (r->count>=MAX_ROWS) { math_error=RANGE_ERROR; return; }
    int n=(int)strlen(s);
    if (n>TEXT_WIDTH) {
      n=TEXT_WIDTH;
      while (n && s[n]!=' ') n--;
      if (n<8) n=TEXT_WIDTH;
    }
    memcpy(r->rows[r->count],s,n);
    r->rows[r->count++][n]=0;
    s+=n;
    while (*s==' ') s++;
  }
}

static void invalid(Report *r, const char *msg) {
  r->failed=true;
  row(r,"$",msg);
}

static void radical(Report *r, const char *label, Fraction squared) {
  char a[100], b[32];
  format_root(a,exact_sqrt(squared));
  if (math_error) return;
  format_decimal(b,sqrt(value(squared)));
  row(r,"$ = $",label,a);
  row(r,"$ ~ $",label,b);
}

static void equation(Report *r, Object p) {
  char buf[512]="", tmp[44];
  for (int i=0;i<4;i++) {
    Fraction q=i==3 ? p.d : p.p.c[i];
    if (!q.num) continue;
    if (*buf) append(buf,q.num<0 ? " - " : " + ");
    else if (q.num<0) append(buf,"-");
    if (q.num<0) q=neg(q);
    if (i==3 || q.num!=1 || q.den!=1) {
      format_fraction(tmp,q); append(buf,tmp);
      if (i!=3 && q.den!=1) append(buf,"*");
    }
    if (i<3) append(buf,(char[]){"xyz"[i],0});
  }
  row(r,"$ = 0",buf);
}

static void parametric(Report *r, Object l) {
  row(r,"X(t) = A + t*u, t reel");
  row(r,"A = @",l.p);
  row(r,"u = @",l.dir);
  for (int i=0;i<3;i++) {
    Fraction k=l.dir.c[i];
    const char *axis=i==0?"x":i==1?"y":"z";
    if (!k.num) row(r,"$ = #",axis,l.p.c[i]);
    else row(r,"$ = # $ #*t",axis,l.p.c[i],k.num<0?"-":"+",k.num<0?neg(k):k);
  }
}

static void reset(Report *r) {
  math_error=EXACT_OK;
  r->count=r->saved_count=0;
  r->failed=false;
}
void describe(Report *r, Object o) {
  reset(r);
  if (o.kind==PLANE) { equation(r,o); row(r,"Normale n = @",o.p); }
  else if (o.kind==LINE) parametric(r,o);
  else if (o.kind==SCALAR) row(r,"#",o.d);
  else row(r,"@",o.p);
}

static void collinearity(Report *r, Vec u, Vec v, bool points) {
  Vec n=cross(u,v);
  row(r,"Mineurs (u x v) = @",n);
  bool yes=is_zero(n);
  row(r,yes?"Tous les mineurs sont nuls.":"Au moins un mineur est non nul.");
  if (yes && !is_zero(u)) {
    int i=pivot(u);
    row(r,"v = k*u avec k = #",divide(v.c[i],u.c[i]));
  } else if (is_zero(u)) row(r,"u est nul, donc colineaire a v.");
  if (points) row(r,yes?"A, B, C sont alignes.":"A, B, C ne sont pas alignes.");
  else row(r,yes?"Vecteurs colineaires.":"Vecteurs non colineaires.");
}

// Reduction de Gauss-Jordan d'un systeme de 2 ou 3 lignes, 2 ou 3 inconnues.
typedef struct { Fraction a[3][4]; int col[3], rank; bool empty; } System;
static void reduce(System *s, int m, int n) {
  s->rank=0;
  s->empty=false;
  for (int j=0;j<n && s->rank<m;j++) {
    int k=s->rank, h=k;
    while (h<m && !s->a[h][j].num) h++;
    if (h==m) continue;
    Fraction d=s->a[h][j];
    for (int i=0;i<=n;i++) {
      Fraction t=s->a[k][i];
      s->a[k][i]=s->a[h][i];
      s->a[h][i]=t;
      s->a[k][i]=divide(s->a[k][i],d);
    }
    for (int i=0;i<m;i++) if (i!=k) {
      Fraction f=s->a[i][j];
      for (int b=j;b<=n;b++) s->a[i][b]=sub(s->a[i][b],mul(f,s->a[k][b]));
    }
    s->col[s->rank++]=j;
  }
  for (int i=s->rank;i<m;i++) if (s->a[i][n].num) s->empty=true;
}

static void show_system(Report *r, System *s, int m, int n) {
  row(r,"Gauss : matrice reduite");
  for (int i=0;i<m;i++) {
    Fraction *a=s->a[i];
    if (n==3) row(r,"[ #  #  # | # ]",a[0],a[1],a[2],a[3]);
    else row(r,"[ #  # | # ]",a[0],a[1],a[2]);
  }
  row(r,"Rang des coefficients = #",Q(s->rank));
}

static Vec particular(System *s, int n) {
  Vec a=origin();
  for (int i=0;i<s->rank;i++) a.c[s->col[i]]=s->a[i][n];
  return a;
}

static void decomposition(Report *r, Vec u, Vec v, Vec w, Vec target, bool base) {
  Fraction det=dot(cross(u,v),w);
  row(r,"det(u,v,w) = (u x v).w = #",det);
  if (base && !det.num) { invalid(r,"Determinant nul : ce n'est pas une base."); return; }
  if (!base && det.num) { row(r,"Non coplanaires (det non nul)."); return; }
  if (!base) row(r,"Coplanaires (det nul).");
  int n=base?3:2;
  row(r,base?"On resout s = a*u + b*v + c*w.":"On cherche w = a*u + b*v.");
  System s;
  for (int i=0;i<3;i++) {
    s.a[i][0]=u.c[i]; s.a[i][1]=v.c[i]; s.a[i][2]=w.c[i];
    s.a[i][3]=target.c[i];
  }
  reduce(&s,3,n);
  show_system(r,&s,3,n);
  if (s.empty) { row(r,"u et v sont lies. w est hors de Vect(u,v)."); return; }
  if (s.rank<n) row(r,"Solutions multiples. Parametres libres fixes a 0.");
  Vec x=particular(&s,n);
  if (base) row(r,"Coordonnees (a,b,c) = @",x);
  else row(r,"a = # et b = #",x.c[0],x.c[1]);
}

static void angle(Report *r, Vec u, Vec v) {
  Fraction p=dot(u,v);
  row(r,"u.v = ux*vx + uy*vy + uz*vz");
  row(r,"= (#)*(#) + (#)*(#) + (#)*(#)",u.c[0],v.c[0],u.c[1],v.c[1],u.c[2],v.c[2]);
  row(r,"u.v = #",p);
  row(r,p.num?"Vecteurs non orthogonaux.":"Vecteurs orthogonaux.");
  if (is_zero(u) || is_zero(v)) { row(r,"Vecteur nul : angle non defini."); return; }
  Fraction a=dot(u,u),b=dot(v,v);
  row(r,"||u||^2 = # et ||v||^2 = #",a,b);
  row(r,"cos(theta) = u.v / (||u||*||v||)");
  Fraction c2=mul(divide(p,a),divide(p,b));
  ExactSqrt cosinus=exact_sqrt(c2);
  if (p.num<0) cosinus.factor=neg(cosinus.factor);
  char t[100];
  format_root(t,cosinus);
  row(r,"cos(theta) = $",t);
  if (math_error) return;
  double theta=acos((p.num<0?-1.0:1.0)*sqrt(value(c2)));
  char deg[32],rad[32];
  format_decimal(deg,theta*180.0/3.141592653589793);
  format_decimal(rad,theta);
  row(r,"theta ~ $ deg ~ $ rad",deg,rad);
}

static void meet_lines(Report *r, Object l, Object m) {
  Vec u=l.dir,v=m.dir,w=difference(m.p,l.p);
  Vec n=cross(u,v);
  row(r,"A + t*u = B + s*v");
  row(r,"AB = @",w);
  row(r,"u x v = @",n);
  if (is_zero(n)) {
    row(r,"Directeurs colineaires.");
    Vec c=cross(w,u);
    row(r,"AB x u = @",c);
    row(r,is_zero(c)?"Droites confondues.":"Droites strictement paralleles.");
    return;
  }
  Fraction d=dot(n,w);
  row(r,"det(u,v,AB) = #",d);
  if (d.num) { row(r,"Droites non coplanaires."); return; }
  System sys;
  for (int i=0;i<3;i++) {
    sys.a[i][0]=u.c[i]; sys.a[i][1]=neg(v.c[i]); sys.a[i][2]=w.c[i];
  }
  row(r,"On resout t*u - s*v = AB.");
  reduce(&sys,3,2);
  show_system(r,&sys,3,2);
  Vec x=particular(&sys,2);
  Vec i=sum(l.p,scale(u,x.c[0]));
  row(r,"Secantes pour t = # et s = #",x.c[0],x.c[1]);
  row(r,"I = @",i);
  save(r,"Intersection I",point(i));
}

static void meet_planes(Report *r, const Object *o, int m) {
  System s;
  for (int i=0;i<m;i++) {
    for (int j=0;j<3;j++) s.a[i][j]=o[i].p.c[j];
    s.a[i][3]=neg(o[i].d);
  }
  row(r,"On resout n.X = -d pour chaque plan.");
  reduce(&s,m,3);
  show_system(r,&s,m,3);
  if (s.empty) {
    row(r,"Ligne 0 = constante non nulle.");
    row(r,m==2?"Plans strictement paralleles.":"Intersection vide.");
  } else if (s.rank==3) {
    Vec a=particular(&s,3);
    row(r,"Point unique I = @",a);
    save(r,"Intersection I",point(a));
  } else if (s.rank==2) {
    int free_col=3-s.col[0]-s.col[1];
    Vec u=origin();
    u.c[free_col]=Q(1);
    for (int i=0;i<2;i++) u.c[s.col[i]]=neg(s.a[i][free_col]);
    row(r,"Droite d'intersection. On pose $ = t.",free_col==0?"x":free_col==1?"y":"z");
    Object l=line(particular(&s,3),u);
    parametric(r,l);
    save(r,"Intersection",l);
  } else {
    row(r,"Plans confondus. Plan commun");
    Object p=primitive(o[0]);
    equation(r,p);
    save(r,"Plan commun",p);
  }
}

static Vec project_plane(Report *r, Vec m, Object p) {
  Fraction f=eval_plane(p,m),n2=dot(p.p,p.p);
  row(r,"F(M) = n.M + d = #",f);
  row(r,"n.n = #",n2);
  Fraction k=divide(f,n2);
  row(r,"H = M - k*n, k = F(M)/(n.n) = #",k);
  return difference(m,scale(p.p,k));
}

static void sphere(Report *r, Vec c, Fraction r2) {
  row(r,"Centre C = @",c);
  radical(r,"Rayon",r2);
  row(r,"CM^2 = r^2 donne");
  for (int i=0;i<3;i++) {
    Fraction f=c.c[i];
    const char *axis=i==0?"x":i==1?"y":"z";
    if (!f.num) row(r,"$$^2",i?"+ ":"",axis);
    else row(r,"$($ $ #)^2",i?"+ ":"",axis,f.num<0?"+":"-",f.num<0?neg(f):f);
  }
  row(r,"= #",r2);
  if (!r2.num) row(r,"Rayon nul : le centre seul.");
  save(r,"Centre C",point(c));
}

static void calculate(Report *r, Operation op, const Object *o) {
  Vec a=o[0].p,b=origin(),c=origin(),d=origin();
  const char *args=tasks[op].args;
  int count=(int)strlen(args);
  for (int i=0;i<count;i++) {
    if (o[i].kind!=arg_kind(args[i]) || !valid_object(o[i])) {
      invalid(r,"Verifier le type, la normale ou le directeur non nul.");
      return;
    }
  }
  if (count>1) b=o[1].p;
  if (count>2) c=o[2].p;
  if (count>3) d=o[3].p;
  Vec u=a,v=b,w=c;
  if (op==ALIGNED || op==FOUR_POINTS || op==NORMAL_ABC || op==PLANE_ABC ||
      op==TRIANGLE || op==TETRA) {
    u=difference(b,a); v=difference(c,a);
    row(r,"u = AB = @",u); row(r,"v = AC = @",v);
    if (count==4) { w=difference(d,a); row(r,"w = AD = @",w); }
  }
  switch (op) {
    case SEGMENT: {
      Vec ab=difference(b,a),i=scale(sum(a,b),fraction(1,2));
      row(r,"AB = B - A = @",ab);
      row(r,"I = (A + B)/2 = @",i);
      row(r,"AB^2 = AB.AB = #",dot(ab,ab));
      radical(r,"AB",dot(ab,ab));
      if (is_zero(ab)) row(r,"A et B sont confondus.");
      save(r,"Vecteur AB",vector(ab)); save(r,"Milieu I",point(i));
      break;
    }
    case SUM: case COMBINE: {
      Fraction x=op==SUM?Q(1):o[2].d, y=op==SUM?Q(1):o[3].d;
      Vec p=scale(a,x),q=scale(b,y);
      row(r,"Coordonnee par coordonnee");
      row(r,"(#)*u = @",x,p); row(r,"(#)*v = @",y,q);
      row(r,"Somme = @",sum(p,q)); save(r,"Somme",vector(sum(p,q)));
      break;
    }
    case NORM:
      row(r,"u.u = x^2 + y^2 + z^2 = #",dot(a,a));
      radical(r,"||u||",dot(a,a)); break;
    case COLLINEAR: case ALIGNED: collinearity(r,u,v,op==ALIGNED); break;
    case COPLANAR: case FOUR_POINTS: case BASIS: decomposition(r,u,v,w,d,op==BASIS); break;
    case DOT_ANGLE: angle(r,a,b); break;
    case NORMAL_PAIR: case NORMAL_ABC: case PLANE_AN: case PLANE_ABC: case PLANE_AUV: {
      if (op==PLANE_AUV) { u=b; v=c; }
      Vec n=op==PLANE_AN?b:cross(u,v);
      if (is_zero(n)) {
        invalid(r,op==PLANE_AN?"Normale nulle : plan non defini.":"Directions colineaires. Pas de plan unique.");
        break;
      }
      if (op!=PLANE_AN) {
        row(r,"Mineurs : (uy*vz-uz*vy, uz*vx-ux*vz, ux*vy-uy*vx)");
        row(r,"Les mineurs donnent n = u x v = @",n);
        row(r,"n.u = 0 et n.v = 0 : n est normal.");
      }
      save(r,"Normale n",vector(n));
      if (op==NORMAL_PAIR || op==NORMAL_ABC) break;
      Fraction k=neg(dot(n,a));
      row(r,"n.AX = 0 donc d = -n.A = #",k);
      Object p=primitive(plane(n,k));
      row(r,"PPCM puis PGCD des coefficients");
      equation(r,p); save(r,"Plan",p);
      break;
    }
    case ORTH_LL: case ORTH_PP: {
      bool ll=op==ORTH_LL;
      Fraction f=ll?dot(o[0].dir,o[1].dir):dot(a,b);
      row(r,ll?"Produit des directeurs = #":"Produit des normales = #",f);
      row(r,f.num?"Produit non nul : non orthogonaux.":"Produit nul : orthogonalite.");
      if (ll && !f.num) {
        Fraction det=dot(cross(o[0].dir,o[1].dir),difference(b,a));
        row(r,"det(u,v,AB) = #",det);
        row(r,det.num?"Non secantes, donc pas perpendiculaires.":"Secantes et perpendiculaires.");
      }
      break;
    }
    case ORTH_LP: {
      Vec n=cross(o[0].dir,b);
      row(r,"Directeur u et normale n");
      row(r,"u x n = @",n);
      row(r,is_zero(n)?"Colineaires : droite perpendiculaire au plan.":"Non colineaires : pas de perpendicularite.");
      break;
    }
    case LINE_AB: case LINE_AU: {
      Vec dir=op==LINE_AB?difference(b,a):b;
      if (is_zero(dir)) { invalid(r,op==LINE_AB?"A = B : droite non unique.":"Directeur nul : droite non definie."); break; }
      if (op==LINE_AB) row(r,"On prend u = B - A.");
      Object l=line(a,dir);
      parametric(r,l); save(r,"Droite",l); save(r,"Directeur",vector(dir));
      break;
    }
    case ON_LINE: {
      Vec am=difference(a,b),dir=o[1].dir;
      int k=pivot(dir);
      Fraction t=divide(am.c[k],dir.c[k]);
      row(r,"AM = @. On cherche AM = t*u.",am);
      row(r,"Sur l'axe $, t = # / (#) = #",k==0?"x":k==1?"y":"z",am.c[k],dir.c[k],t);
      Vec delta=difference(am,scale(dir,t));
      row(r,"AM - t*u = @",delta);
      row(r,is_zero(delta)?"M est sur la droite.":"Aucun t ne convient. M est hors de la droite.");
      break;
    }
    case ON_PLANE: {
      Fraction f=eval_plane(o[1],a);
      row(r,"On remplace x, y, z par ceux de M.");
      row(r,"a*xM + b*yM + c*zM + d = #",f);
      row(r,f.num?"M est hors du plan.":"M appartient au plan.");
      break;
    }
    case MEET_LL: meet_lines(r,o[0],o[1]); break;
    case MEET_LP: {
      Fraction f=eval_plane(o[1],a),k=dot(b,o[0].dir);
      row(r,"F(A + t*u) = F(A) + t*(n.u)");
      row(r,"F(A) = # et n.u = #",f,k);
      if (!k.num) {
        row(r,f.num?"Droite strictement parallele au plan.":"Droite incluse dans le plan.");
      } else {
        Fraction t=divide(neg(f),k);
        Vec i=sum(a,scale(o[0].dir,t));
        row(r,"Secante pour t = -F(A)/(n.u) = #",t);
        row(r,"I = A + t*u = @",i);
        save(r,"Intersection I",point(i));
      }
      break;
    }
    case MEET_PP: case MEET_PPP: meet_planes(r,o,count); break;
    case FOOT_PLANE: case FOOT_LINE: case DIST_PLANES: {
      Vec m=a,h;
      if (op==DIST_PLANES) {
        Vec n=cross(a,b);
        row(r,"n1 x n2 = @",n);
        if (!is_zero(n)) { row(r,"Plans secants. Distance nulle."); break; }
        int j=pivot(a);
        m=origin(); m.c[j]=divide(neg(o[0].d),a.c[j]);
        row(r,"On choisit M sur P = premier plan.");
        row(r,"M = @",m); save(r,"Point M",point(m));
      }
      if (op==FOOT_LINE) {
        Vec dir=o[1].dir;
        Fraction t=divide(dot(difference(m,b),dir),dot(dir,dir));
        row(r,"H = A + t*u et MH.u = 0");
        row(r,"t = (AM.u)/(u.u) = #",t);
        h=sum(b,scale(dir,t));
      } else h=project_plane(r,m,o[1]);
      row(r,"H = @",h);
      Vec mh=difference(h,m);
      if (is_zero(mh)) row(r,op==DIST_PLANES?"Plans confondus.":"M est son propre projete.");
      row(r,"MH^2 = #",dot(mh,mh));
      radical(r,"Distance MH",dot(mh,mh));
      save(r,"Projete H",point(h)); save(r,"Vecteur MH",vector(mh));
      break;
    }
    case SPHERE_CR:
      if (o[1].d.num<0) invalid(r,"Un rayon doit etre positif ou nul.");
      else sphere(r,a,square(o[1].d));
      break;
    case SPHERE_AB: {
      Vec ab=difference(b,a);
      row(r,"C = (A+B)/2 et r^2 = AB^2/4");
      sphere(r,scale(sum(a,b),fraction(1,2)),divide(dot(ab,ab),Q(4)));
      break;
    }
    case TRIANGLE: case TETRA: {
      Vec n=cross(u,v);
      row(r,"n = AB x AC = @",n);
      row(r,"Aire ABC = ||n|| / 2");
      radical(r,"Aire ABC",divide(dot(n,n),Q(4)));
      if (is_zero(n)) {
        row(r,"Base degeneree : A, B, C alignes.");
        if (op==TETRA) row(r,"Volume = 0. Plan de base et hauteur non uniques.");
        break;
      }
      if (op==TRIANGLE) break;
      Object p=primitive(plane(n,neg(dot(n,a))));
      row(r,"Base (ABC), avec M = D");
      equation(r,p);
      Vec h=project_plane(r,d,p),dh=difference(d,h);
      row(r,"Pied H = @",h);
      radical(r,"Hauteur DH",dot(dh,dh));
      Fraction det=dot(n,w);
      row(r,"V = Aire ABC * DH / 3");
      row(r,"det(AB,AC,AD) = #",det);
      row(r,"V = |det|/6 = #",divide(det.num<0?neg(det):det,Q(6)));
      if (!det.num) row(r,"D appartient au plan (ABC).");
      save(r,"Base (ABC)",p); save(r,"Projete H",point(h));
      break;
    }
    default: invalid(r,"Operation inconnue.");
  }
}

void solve(Report *r, Operation op, const Object *inputs) {
  reset(r);
  if ((unsigned)op>=OP_COUNT) { invalid(r,"Operation inconnue."); return; }
  calculate(r,op,inputs);
  if (math_error) {
    r->count=r->saved_count=0;
    invalid(r,math_error==RANGE_ERROR?"Capacite 64 bits depassee. Simplifier les donnees.":
              math_error==ZERO_DIVISOR?"Division impossible : diviseur nul.":"Racine negative impossible.");
  }
}
