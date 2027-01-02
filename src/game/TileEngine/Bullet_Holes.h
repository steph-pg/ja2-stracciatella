#pragma once

#include "JA2Types.h"

class SGPSector;
struct BULLET;
struct STRUCTURE;


/* Bullet holes are purely cosmetic sprites on walls. They are saved with
 * the sector. */

// Leave a hole where a bullet hit a wall, if that side of the wall can be seen
void AddBulletHole(BULLET const&, STRUCTURE const&, bool fStopped);

// Remove the holes of a wall that gets destroyed or replaced
void RemoveBulletHoles(GridNo);

// Forget all holes, must be called before the animated tiles are deleted
void RemoveAllBulletHoles();

void SaveBulletHolesToMapTempFile(const SGPSector&);
void LoadBulletHolesFromMapTempFile(const SGPSector&);
