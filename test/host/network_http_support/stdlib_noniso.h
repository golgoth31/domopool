#pragma once
#ifndef STDLIB_NONISO_H
#define STDLIB_NONISO_H
#ifdef __cplusplus
extern "C" {
#endif
int atoi(const char *s);
long atol(const char *s);
double atof(const char *s);
char *itoa(int val, char *s, int radix);
char *ltoa(long val, char *s, int radix);
char *lltoa(long long val, char *s, int radix);
char *utoa(unsigned int val, char *s, int radix);
char *ultoa(unsigned long val, char *s, int radix);
char *ulltoa(unsigned long long val, char *s, int radix);
char *dtostrf(double val, signed int width, unsigned int prec, char *s);
#ifdef __cplusplus
}
#endif
#endif
