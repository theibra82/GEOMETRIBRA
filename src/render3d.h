#ifndef RENDER3D_H
#define RENDER3D_H
#include "geo3d.h"

#define SCENE_LIMIT 32
typedef struct { Object object; char name[12]; int connect; } Item;
void render3d(const Item *items, int count);
#endif
