// Shared print / browser metadata. The native game only links the compact map.
#include <math.h>
#include <stdio.h>
#include <string.h>
enum { W = 349, H = 409 };
#define LEN(a) ((int)(sizeof(a) / sizeof(*(a))))
typedef struct {
    int pos, rank;
    const char *name;
} Site;
typedef struct {
    int a, b;
    const char *name;
} Link;
typedef struct {
    const char *kind;
    double x, y, size;
    int angle;
    const char *name;
} Label;
#include "../Sources/HexCore/map.inc"
#include "art.inc"
_Static_assert(LEN(offsets) == LEN(sites), "regenerate artwork");
