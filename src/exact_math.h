#ifndef EXACT_MATH_H
#define EXACT_MATH_H
#include <stdbool.h>
#include <stdint.h>

typedef struct { int64_t num, den; } Fraction;
typedef struct {
  Fraction factor;
  int64_t rad, second;  // factor * sqrt(rad * second), sans produit trop grand
} ExactSqrt;

typedef enum { EXACT_OK, RANGE_ERROR, ZERO_DIVISOR, NEGATIVE_ROOT } MathError;
extern MathError math_error;
#define Q(n) ((Fraction){(n),1})
int64_t gcd64(int64_t a, int64_t b);
Fraction fraction(int64_t n, int64_t d);
Fraction add(Fraction a, Fraction b);
Fraction sub(Fraction a, Fraction b);
Fraction neg(Fraction a);
Fraction mul(Fraction a, Fraction b);
Fraction divide(Fraction a, Fraction b);
Fraction square(Fraction a);
double value(Fraction a);
bool parse_fraction(const char *s, Fraction *out);
ExactSqrt exact_sqrt(Fraction a);
void format_fraction(char out[44], Fraction q);
void format_root(char out[100], ExactSqrt r);
void format_decimal(char out[32], double x);
#endif
