#ifndef STUDIO_MATH_H
#define STUDIO_MATH_H
float sinf(float);
float cosf(float);
float tanf(float);
float expf(float);
float powf(float, float);
float log10f(float);
float fabsf(float);
float sqrtf(float);
double sin(double);
double cos(double);
double exp(double);
double log(double);
double log10(double);
double pow(double, double);
double fabs(double);
double sqrt(double);
float floorf(float);
#define floor(x) __builtin_floor(x)      /* one instruction in wasm, nothing to bring in */
float fmodf(float, float);
float tanhf(float);
long lrint(double);
#endif
