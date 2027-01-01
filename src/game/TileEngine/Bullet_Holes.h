#pragma once

#include "JA2Types.h"

struct BULLET;
struct STRUCTURE;


/* Bullet holes are purely cosmetic sprites on walls. They are not saved and
 * disappear when the sector is unloaded. */

// Leave a hole where a bullet hit a wall, if that side of the wall can be seen
void AddBulletHole(BULLET const&, STRUCTURE const&, bool fStopped);

// Remove the holes of a wall that gets destroyed or replaced
void RemoveBulletHoles(GridNo);

// Forget all holes, must be called before the animated tiles are deleted
void RemoveAllBulletHoles();
