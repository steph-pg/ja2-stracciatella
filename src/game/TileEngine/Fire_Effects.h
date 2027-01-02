#pragma once

#include "JA2Types.h"

class SGPSector;
struct LIGHT_SPRITE;
struct SOLDIERTYPE;


/* Fires left behind by explosions, see explosion_fire_chance. They burn on
 * single ground level tiles for a few turns, hurt everyone in them, fill tiles
 * around them with smoke and turn furniture into rubble right away. */

// Is there something on this tile, or a wall at its edge, that can burn?
bool IsTileFlammable(GridNo);

// Start a fire, or keep an existing one going. Call BurnDownFurniture() and
// UpdateFireLights() once the explosion is over.
void StartFire(GridNo, SOLDIERTYPE* owner);

// Turn the furniture in all fires into rubble. Returns whether there was any.
bool BurnDownFurniture();

// Light up new fires. Returns whether the lighting changed.
bool UpdateFireLights();

bool IsTileOnFire(GridNo, INT8 level);

// Would the soldier get burnt here? Everyone is burnt only once per turn.
bool CanFireHurtSoldier(SOLDIERTYPE const&);
void BurnSoldier(SOLDIERTYPE&, SOLDIERTYPE* owner);

// Burn whoever stands in a fire, renew the smoke and put out the old fires
void DecayFires(UINT32 uiTime, bool updateSightings);

// If the light belongs to a fire then create it anew and return true
bool RefreshFireLight(LIGHT_SPRITE const*);

// Must be called before the animated tiles are deleted
void RemoveAllFires();

void SaveFiresToMapTempFile(const SGPSector&);
void LoadFiresFromMapTempFile(const SGPSector&);
