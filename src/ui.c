#include "ui.h"
#include "render3d.h"
#include <string.h>

#define SLOTS 8
#define PAGE 8
#define COUNT(a) ((int)(sizeof(a)/sizeof((a)[0])))
static Object bank[4][SLOTS];
static bool used[4][SLOTS], visible[4][SLOTS];
static Report report;
static Item scene[SCENE_LIMIT];
static bool leaving;
static uint64_t held;
static int ticks;
static const char *const types[]={"Point","Vecteur","Droite","Plan","Nombre"};
static const char *const modules[]={
  "Vecteurs et bases","Produit scalaire et orthogonalite",
  "Droites et plans","Positions et intersections","Projections et distances",
  "Spheres, aires et volumes","Visualiseur 3D","Banque d'objets"
};
static const int first[]={SEGMENT,DOT_ANGLE,LINE_AB,MEET_LL,FOOT_PLANE,SPHERE_CR,OP_COUNT};

static void rect(int x,int y,int w,int h,eadk_color_t color) {
  eadk_display_push_rect_uniform((eadk_rect_t){x,y,w,h},color);
}
static void label(int x,int y,const char *s,eadk_color_t ink,eadk_color_t bg) {
  eadk_display_draw_string(s,(eadk_point_t){x,y},false,ink,bg);
}

void banner(const char *title, const char *hint) {
  rect(0,0,320,240,WHITE);
  rect(0,0,320,26,INK);
  rect(0,26,320,3,ORANGE);
  label(10,6,title,WHITE,INK);
  rect(0,218,320,22,MIST);
  label(8,222,hint,INK,MIST);
}

// Front montant pour la saisie, repetition pour les fleches et la camera.
int keypress(bool moving) {
  while (!leaving) {
    eadk_timing_msleep(moving?15:10);
    uint64_t state=eadk_keyboard_scan();
    uint64_t down=state & ~held;
    if (state!=held) ticks=0;
    held=state;
    if (state && !down && ++ticks >= (moving?1:32)) {
      down=state & (15ULL | (1ULL<<eadk_key_backspace));
      if (moving) down|=state & ((1ULL<<eadk_key_plus)|(1ULL<<eadk_key_minus));
      ticks=moving?0:25;
    }
    for (int k=0;k<=eadk_key_exe;k++) if ((down>>k)&1) {
      if (k==eadk_key_home) { leaving=true; return eadk_key_back; }
      return k==eadk_key_exe?eadk_key_ok:k;
    }
  }
  return eadk_key_back;
}

static int digit(int k) {
  if (k==eadk_key_zero) return 0;
  if (k>=eadk_key_one && k<=eadk_key_three) return 1+k-eadk_key_one;
  if (k>=eadk_key_four && k<=eadk_key_six) return 4+k-eadk_key_four;
  if (k>=eadk_key_seven && k<=eadk_key_nine) return 7+k-eadk_key_seven;
  return -1;
}

static int menu(const char *title,const char *const *items,int n,int start) {
  int pos=start;
  for (;;) {
    int top=pos/PAGE*PAGE;
    banner(title,n>PAGE?"< > Page    OK Choisir    BACK Retour":"Haut / Bas    OK Ouvrir    BACK Retour");
    for (int j=0;j<PAGE && top+j<n;j++) {
      int i=top+j,y=34+22*j;
      bool selected=pos==i;
      eadk_color_t bg=selected?PALE:WHITE;
      rect(5,y,310,22,bg);
      if (selected) rect(5,y,4,22,ORANGE);
      char num[44]; format_fraction(num,Q(i+1));
      label(14,y+4,num,TEAL,bg);
      label(36,y+4,items[i],INK,bg);
      if (selected) label(301,y+4,">",INK,bg);
    }
    int k=keypress(false),v=digit(k);
    if (k==eadk_key_back) return -1;
    if (v>0 && v<=n) return v-1;
    if (k==eadk_key_ok) return pos;
    if (k==eadk_key_up) pos=(pos+n-1)%n;
    if (k==eadk_key_down) pos=(pos+1)%n;
    if (k==eadk_key_left) pos=pos>=PAGE?pos-PAGE:0;
    if (k==eadk_key_right) pos=pos+PAGE<n?pos+PAGE:n-1;
  }
}

static void slot_name(char *s,Kind type,int i) {
  if (type==POINT || type==VECTOR) {
    s[0]=(type==POINT?"ABCDEFGH":"uvwstnpq")[i]; s[1]=0;
  } else {
    s[0]=type==LINE?'d':'P'; s[1]=(char)('1'+i); s[2]=0;
  }
}

static int slots(Kind type,const char *title,bool recall) {
  char rows[SLOTS][38];
  const char *list[SLOTS];
  int map[SLOTS],n=0;
  for (int i=0;i<SLOTS;i++) {
    if (recall && !used[type][i]) continue;
    slot_name(rows[n],type,i);
    strcat(rows[n],used[type][i]?(visible[type][i]?"    en banque   + 3D":"    en banque"):"    libre");
    map[n]=i; list[n]=rows[n]; n++;
  }
  if (!n) {
    banner(title,"OK ou BACK   Retour");
    label(12,86,"Aucun objet de ce type en banque.",INK,WHITE);
    keypress(false);
    return -1;
  }
  int j=menu(title,list,n,0);
  return j<0?-1:map[j];
}

static void store_object(Object o) {
  int i=slots(o.kind,"Enregistrer sous",false);
  if (i<0) return;
  const char *choices[]={"Annuler","Remplacer cet objet"};
  if (used[o.kind][i] && menu("Emplacement occupe",choices,2,0)!=1) return;
  bank[o.kind][i]=o;
  used[o.kind][i]=visible[o.kind][i]=true;
}

static Fraction *field(Object *o,int i) {
  if (o->kind==SCALAR || (o->kind==PLANE && i==3)) return &o->d;
  return i<3?&o->p.c[i]:&o->dir.c[i-3];
}

static int field_count(Kind type) {
  return type==LINE?6:type==PLANE?4:type==SCALAR?1:3;
}
static const char *field_label(Kind type,int i) {
  static const char *const xyz[]={"x","y","z"};
  static const char *const line[]={"Ax","Ay","Az","ux","uy","uz"};
  static const char *const plane[]={"a","b","c","d"};
  return type==LINE?line[i]:type==PLANE?plane[i]:type==SCALAR?"=":xyz[i];
}

static Object blank(Kind type) {
  Object o={.kind=type,.d=Q(0)};
  o.p=o.dir=vec(Q(0),Q(0),Q(0));
  return o;
}

static bool edit(Object *dest,const char *title,bool allow_bank) {
  Object o=*dest;
  Kind type=o.kind;
  int n=field_count(type),pos=0;
  char text[6][44];
  for (int i=0;i<n;i++) format_fraction(text[i],*field(&o,i));
  bool replace=true;
  const char *error=NULL;
  for (;;) {
    banner(title,allow_bank && type!=SCALAR?"VAR Banque   OK Suivant   BACK Retour":"- Signe   / Fraction   OK Suivant");
    const char *hint=type==LINE?"A + t*u     A point, u directeur":
      type==PLANE?"a*x + b*y + c*z + d = 0":"Entier ou fraction, par ex. -3/4";
    label(10,36,hint,TEAL,WHITE);
    for (int i=0;i<n;i++) {
      int y=57+i*22;
      eadk_color_t bg=i==pos?PALE:MIST;
      rect(8,y,304,20,bg);
      if (i==pos) rect(8,y,4,20,ORANGE);
      label(17,y+3,field_label(type,i),INK,bg);
      int len=(int)strlen(text[i]);
      label(44,y+3,text[i]+(len>37?len-37:0),INK,bg);
      if (i==pos && !replace) rect(45+7*(len>37?37:len),y+17,6,2,TEAL);
    }
    label(10,195,error?error:pos==n-1?"OK Valider    DEL Effacer":"Fleches Changer de champ    DEL Effacer",error?ERROR_COLOR:INK,WHITE);
    int k=keypress(false),v=digit(k);
    error=NULL;
    if (k==eadk_key_back) return false;
    if (k==eadk_key_var && allow_bank && type!=SCALAR) {
      int i=slots(type,"Rappeler depuis la banque",true);
      if (i>=0) {
        o=bank[type][i];
        for (int j=0;j<n;j++) format_fraction(text[j],*field(&o,j));
        pos=n-1; replace=true;
      }
      continue;
    }
    if (k==eadk_key_ok || k<=eadk_key_right) {
      if (k==eadk_key_ok && !parse_fraction(text[pos],field(&o,pos))) {
        error="Nombre invalide ou denominateur nul.";
        replace=true;
        continue;
      }
      bool done=k==eadk_key_ok && pos==n-1;
      if (done) {
        int j=0;
        for (;j<n;j++) if (!parse_fraction(text[j],field(&o,j))) break;
        if (j<n) { pos=j; error="Nombre invalide ou denominateur nul."; replace=true; continue; }
        if (!valid_object(o)) {
          error=type==LINE?"Le directeur ne peut pas etre nul.":"La normale ne peut pas etre nulle.";
          pos=type==LINE?3:0; replace=true; continue;
        }
        *dest=o;
        return true;
      }
      int delta=k==eadk_key_left||k==eadk_key_up?-1:1;
      pos=(pos+n+delta)%n; replace=true;
      continue;
    }
    char *s=text[pos];
    int len=(int)strlen(s);
    if (k==eadk_key_backspace) { if (len) s[len-1]=0; replace=false; continue; }
    if (v>=0 || k==eadk_key_minus || k==eadk_key_division) {
      if (replace && k!=eadk_key_division) { s[0]=0; len=0; }
      replace=false;
      if (len>=40) { error="Champ plein."; continue; }
      if (k==eadk_key_minus && len) continue;
      if (k==eadk_key_division && (!len || strchr(s,'/') || s[len-1]=='-')) continue;
      s[len]=v>=0?(char)('0'+v):k==eadk_key_minus?'-':'/';
      s[len+1]=0;
    }
  }
}

static void add_item(int *n,Object obj,const char *name) {
  if (obj.kind==SCALAR || *n>=SCENE_LIMIT) return;
  scene[*n].object=obj;
  scene[*n].connect=-1;
  strcpy(scene[*n].name,name);
  (*n)++;
}

static void bank_view(void) {
  int n=0;
  for (int t=0;t<4;t++) for (int j=0;j<SLOTS;j++) if (used[t][j] && visible[t][j]) {
    char name[4]; slot_name(name,(Kind)t,j);
    add_item(&n,bank[t][j],name);
  }
  render3d(scene,n);
}

static void results(const char *title,const Object *inputs,const char *args) {
  int top=0;
  const int page=10;
  for (;;) {
    banner(title,inputs?"OK Stocker   + Vue 3D   BACK Retour":"Haut / Bas Defiler     BACK Retour");
    rect(5,34,310,179,report.failed?ERROR_COLOR:TEAL);
    rect(7,36,306,175,WHITE);
    for (int i=0;i<page && top+i<report.count;i++) {
      int j=top+i;
      eadk_color_t bg=j==report.count-1 && !report.failed?PALE:WHITE;
      if (bg!=WHITE) rect(8,38+i*17,302,17,bg);
      label(12,39+i*17,report.rows[j],report.failed?ERROR_COLOR:INK,bg);
    }
    if (report.count>page) {
      int h=171*page/report.count;
      rect(306,38+top*(171-h)/(report.count-page),4,h,ORANGE);
    }
    int k=keypress(false);
    if (k==eadk_key_back || (!inputs && k==eadk_key_ok)) return;
    if (k==eadk_key_down) top++;
    if (k==eadk_key_up) top--;
    if (k==eadk_key_left) top-=page;
    if (k==eadk_key_right) top+=page;
    if (top>report.count-page) top=report.count-page;
    if (top<0) top=0;
    if (!inputs) continue;
    if (k==eadk_key_ok || k==eadk_key_var || k==eadk_key_plus) {
      const char *list[MAX_RESULTS+4];
      const Object *objects[MAX_RESULTS+4];
      char desc[4][24];
      int n=0,ns=0;
      for (int i=0;args[i];i++) if (inputs[i].kind!=SCALAR) {
        char sym[]={args[i],0};
        strcpy(desc[i],"Saisie - "); strcat(desc[i],types[inputs[i].kind]);
        strcat(desc[i]," "); strcat(desc[i],sym);
        add_item(&ns,inputs[i],sym);
      }
      for (int i=0;i<report.saved_count;i++) {
        objects[n]=&report.objects[i]; list[n++]=report.names[i];
        const char *s=strrchr(report.names[i],' ');
        add_item(&ns,report.objects[i],s && strlen(s+1)==1?s+1:"Res");
        if (!strcmp(scene[ns-1].name,"H")) {
          for (int j=0;j<ns-1;j++) if (scene[j].object.kind==POINT &&
              (!strcmp(scene[j].name,"M") || !strcmp(scene[j].name,"D")))
            scene[ns-1].connect=j;
        }
      }
      for (int i=0;args[i];i++) if (inputs[i].kind!=SCALAR) {
        objects[n]=&inputs[i]; list[n++]=desc[i];
      }
      if (k==eadk_key_plus) render3d(scene,ns);
      else if (n) {
        int j=menu("Choisir un objet",list,n,0);
        if (j>=0) store_object(*objects[j]);
      }
    }
  }
}

static void manage(void) {
  int t=0;
  while ((t=menu("Banque - session en cours",types,4,t))>=0) {
    for (;;) {
      int i=slots((Kind)t,types[t],false);
      if (i<0) break;
      char name[4]; slot_name(name,(Kind)t,i);
      if (!used[t][i]) {
        Object o=blank((Kind)t);
        if (edit(&o,name,false)) {
          bank[t][i]=o;
          visible[t][i]=used[t][i]=true;
        }
        continue;
      }
      const char *options[]={"Consulter","Modifier",visible[t][i]?"Masquer en 3D":"Afficher en 3D","Supprimer"};
      int action=menu(name,options,4,0);
      if (action==0) { describe(&report,bank[t][i]); results(name,NULL,NULL); }
      if (action==1) edit(&bank[t][i],name,false);
      if (action==2) visible[t][i]=!visible[t][i];
      if (action==3) {
        const char *confirm[]={"Annuler","Supprimer"};
        if (menu(name,confirm,2,0)==1) used[t][i]=false;
      }
    }
  }
}

static void exercise(Operation op) {
  const Task *task=&tasks[op];
  Object o[4];
  int count=(int)strlen(task->args);
  for (int i=0;i<count;i++) o[i]=blank(arg_kind(task->args[i]));
  int i=0;
  while (i>=0 && !leaving) {
    char title[48]={(char)('1'+i),'/',(char)('0'+count),' ',' ',task->args[i],' ','-', ' ',0};
    strcat(title,types[o[i].kind]);
    if (strlen(task->title)+strlen(title)<39) { strcat(title,"   "); strcat(title,task->title); }
    if (!edit(&o[i],title,true)) { i--; continue; }
    if (++i==count) {
      solve(&report,op,o);
      results(task->title,o,task->args);
      i--;
    }
  }
}

void ui_run(void) {
  memset(used,0,sizeof(used));
  held=eadk_keyboard_scan(); ticks=0; leaving=false;
  math_error=EXACT_OK;
  int mod=0;
  while ((mod=menu("Geo3D Term      /      Espace",modules,COUNT(modules),mod))>=0) {
    if (mod==6) bank_view();
    else if (mod==7) manage();
    else {
      const char *list[OP_COUNT];
      int n=first[mod+1]-first[mod];
      for (int j=0;j<n;j++) list[j]=tasks[first[mod]+j].title;
      int choice=0;
      while ((choice=menu(modules[mod],list,n,choice))>=0)
        exercise((Operation)(first[mod]+choice));
    }
  }
}
