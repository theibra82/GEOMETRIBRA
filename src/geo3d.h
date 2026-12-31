#ifndef GEO3D_H
#define GEO3D_H
#include "exact_math.h"

typedef struct { Fraction c[3]; } Vec;
typedef enum { POINT, VECTOR, LINE, PLANE, SCALAR } Kind;
typedef struct {
  Kind kind;
  Vec p;       // point, vecteur, point d'ancrage ou normale
  Vec dir;     // directeur de droite
  Fraction d;  // constante du plan ou scalaire
} Object;
typedef enum {
  SEGMENT, SUM, COMBINE, NORM, COLLINEAR, ALIGNED, COPLANAR, FOUR_POINTS, BASIS,
  DOT_ANGLE, NORMAL_PAIR, NORMAL_ABC, ORTH_LL, ORTH_LP, ORTH_PP,
  LINE_AB, LINE_AU, ON_LINE, PLANE_AN, PLANE_ABC, PLANE_AUV, ON_PLANE,
  MEET_LL, MEET_LP, MEET_PP, MEET_PPP,
  FOOT_PLANE, FOOT_LINE, DIST_PLANES,
  SPHERE_CR, SPHERE_AB, TRIANGLE, TETRA, OP_COUNT
} Operation;
typedef struct { const char *title, *args; } Task;
extern const Task tasks[OP_COUNT];
#define TEXT_WIDTH 41
#define MAX_ROWS 96
#define MAX_RESULTS 5
typedef struct {
  char rows[MAX_ROWS][TEXT_WIDTH+1];
  int count, saved_count;
  Object objects[MAX_RESULTS];
  const char *names[MAX_RESULTS];
  bool failed;
} Report;

Kind arg_kind(char symbol);
Vec vec(Fraction x, Fraction y, Fraction z);
Vec difference(Vec a, Vec b);
Vec sum(Vec a, Vec b);
Vec scale(Vec a, Fraction k);
Fraction dot(Vec a, Vec b);
Vec cross(Vec a, Vec b);
bool is_zero(Vec a);
bool valid_object(Object o);
void describe(Report *report, Object o);
void solve(Report *report, Operation op, const Object *inputs);
#endif
