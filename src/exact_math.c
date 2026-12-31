#include "exact_math.h"
#include <string.h>
#include <math.h>

MathError math_error;

static Fraction fail(MathError reason) {
  if (!math_error) math_error = reason;
  return Q(0);
}

// Domaine symetrique [-INT64_MAX, INT64_MAX] pour accepter tout changement de signe.
static int64_t magnitude(int64_t a) {
  if (a == INT64_MIN) { fail(RANGE_ERROR); return 0; }
  return a < 0 ? -a : a;
}

int64_t gcd64(int64_t a, int64_t b) {
  a = magnitude(a);
  b = magnitude(b);
  while (b) { int64_t t = a % b; a = b; b = t; }
  return a;
}

Fraction fraction(int64_t n, int64_t d) {
  if (!d) return fail(ZERO_DIVISOR);
  if (n == INT64_MIN || d == INT64_MIN) return fail(RANGE_ERROR);
  if (d < 0) { n = -n; d = -d; }
  int64_t g = gcd64(n,d);
  return (Fraction){n/g,d/g};
}

static int64_t product(int64_t a, int64_t b) {
  if (b && magnitude(a) > INT64_MAX / magnitude(b)) {
    fail(RANGE_ERROR);
    return 0;
  }
  return a*b;
}

Fraction neg(Fraction a) { return fraction(-a.num, a.den); }

Fraction add(Fraction a, Fraction b) {
  if (math_error) return Q(0);
  int64_t g = gcd64(a.den,b.den);
  int64_t x = product(a.num,b.den/g), y = product(b.num,a.den/g);
  if ((y > 0 && x > INT64_MAX-y) || (y < 0 && x < -INT64_MAX-y))
    return fail(RANGE_ERROR);
  int64_t n = x+y, h = gcd64(n,g);
  int64_t d = product(a.den/g,b.den/h);
  return math_error ? Q(0) : (Fraction){n/h,d};
}

Fraction sub(Fraction a, Fraction b) { return add(a,neg(b)); }

Fraction mul(Fraction a, Fraction b) {
  if (math_error) return Q(0);
  int64_t g = gcd64(a.num,b.den), h = gcd64(b.num,a.den);
  int64_t n = product(a.num/g,b.num/h), d = product(a.den/h,b.den/g);
  return math_error ? Q(0) : (Fraction){n,d};
}

Fraction divide(Fraction a, Fraction b) {
  if (!b.num) return fail(ZERO_DIVISOR);
  return mul(a, fraction(b.den,b.num));
}
Fraction square(Fraction a) { return mul(a,a); }
double value(Fraction a) { return (double)a.num / a.den; }

static bool read_digits(const char **p, int64_t *n) {
  const char *start = *p;
  *n = 0;
  while (**p >= '0' && **p <= '9') {
    int digit = **p - '0';
    if (*n > (INT64_MAX-digit)/10) return false;
    *n = *n*10 + digit;
    ++*p;
  }
  return *p != start;
}

bool parse_fraction(const char *s, Fraction *out) {
  int64_t n, d = 1;
  bool minus = *s == '-';
  if (minus) ++s;
  if (!read_digits(&s,&n)) return false;
  if (*s == '/') {
    ++s;
    if (!read_digits(&s,&d) || !d) return false;
  }
  if (*s) return false;
  *out = fraction(minus ? -n : n,d);
  return true;
}

// Apres retrait des facteurs <= racine cubique du reste,
// celui-ci est premier, ou produit de deux premiers (eventuellement egaux).
static int64_t extract(int64_t *n) {
  int64_t a = 1, b = 1, rest = *n;
  for (int64_t p=2; p*p <= rest/p; p += p==2 ? 1 : 2) {
    while (rest % (p*p) == 0) { rest /= p*p; a *= p; }
    if (rest % p == 0) { rest /= p; b *= p; }
  }
  uint64_t k = (uint64_t)(sqrt((double)rest)+0.5);
  if (k*k == (uint64_t)rest) a *= (int64_t)k;
  else b *= rest;
  *n = b;
  return a;
}

ExactSqrt exact_sqrt(Fraction a) {
  ExactSqrt r = {Q(0),1,1};
  if (a.num < 0) fail(NEGATIVE_ROOT);
  if (a.num <= 0 || math_error) return r;
  int64_t n = a.num, d = a.den;
  int64_t top = extract(&n), bottom = extract(&d);
  r.factor = fraction(top,bottom*d);
  if (n <= INT64_MAX/d) r.rad = n*d;
  else { r.rad = n; r.second = d; }
  return r;
}

// Les fonctions de formatage retournent des chaines ASCII sans allocation.
static char *digits(char *out, int64_t n) {
  if (n < 0) { *out++ = '-'; n = -n; }
  char tmp[20];
  unsigned len = 0;
  do { tmp[len++] = (char)('0'+n%10); n /= 10; } while (n);
  while (len) *out++ = tmp[--len];
  *out = 0;
  return out;
}

void format_fraction(char out[44], Fraction q) {
  char *p = digits(out,q.num);
  if (q.den != 1) { *p++ = '/'; digits(p,q.den); }
}

void format_root(char out[100], ExactSqrt r) {
  if (r.rad == 1 || !r.factor.num) { format_fraction(out,r.factor); return; }
  char *p = out;
  if (r.factor.num == -1) *p++ = '-';
  else if (r.factor.num != 1) { p = digits(p,r.factor.num); *p++ = '*'; }
  memcpy(p,"sqrt(",5);
  p = digits(p+5,r.rad);
  if (r.second != 1) { *p++ = '*'; p = digits(p,r.second); }
  *p++ = ')';
  if (r.factor.den != 1) { *p++ = '/'; p = digits(p,r.factor.den); }
  *p = 0;
}

void format_decimal(char out[32], double x) {
  if (x < 0) { *out++ = '-'; x = -x; }
  if (!(x < 9e15)) { strcpy(out,"hors plage"); return; }
  int64_t n = (int64_t)(x*1000.0 + 0.5);
  char *p = digits(out,n/1000);
  *p++ = ',';
  for (int i=100; i; i/=10) *p++ = (char)('0'+n/i%10);
  *p = 0;
}
