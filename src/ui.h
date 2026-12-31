#ifndef UI_H
#define UI_H
#include "geo3d.h"
#include <eadk.h>

#define INK 0x1968
#define WHITE 0xffff
#define ORANGE 0xfcc0
#define TEAL 0x0390
#define MIST 0xef7e
#define PALE 0xddff
#define ERROR_COLOR 0xb1c4

void ui_run(void);
void banner(const char *title, const char *hint);
int keypress(bool moving);
#endif
