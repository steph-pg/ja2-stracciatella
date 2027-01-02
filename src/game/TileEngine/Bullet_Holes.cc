#include "Bullet_Holes.h"

#include "Bullets.h"
#include "Campaign_Types.h"
#include "GameInstance.h"
#include "ContentManager.h"
#include "GamePolicy.h"
#include "Isometric_Utils.h"
#include "LOS.h"
#include "LoadSaveData.h"
#include "Random.h"
#include "RenderWorld.h"
#include "SGPFile.h"
#include "Structure.h"
#include "Structure_Internals.h"
#include "Tactical_Save.h"
#include "TileDef.h"
#include "Tile_Animation.h"
#include "WorldDef.h"

#include <algorithm>
#include <cmath>
#include <deque>


#define BULLET_HOLES_STI "sti/tilecache/bullet-holes.sti"

// The sprite sheet has this many variants for each of the materials below
constexpr int NUM_HOLE_VARIANTS = 4;

enum HoleMaterial
{
	HOLE_WOOD,
	HOLE_STONE,
	HOLE_METAL,
	NUM_HOLE_MATERIALS
};

constexpr int NUM_HOLE_FRAMES = NUM_HOLE_MATERIALS * NUM_HOLE_VARIANTS;

constexpr size_t MAX_HOLES_PER_WALL = 12;
constexpr size_t MAX_HOLES          = 400;

constexpr size_t HOLE_SAVE_SIZE     = 10;

// Keep holes off the edges of the wall
constexpr double MIN_HOLE_HEIGHT = 4;
constexpr double MAX_HOLE_HEIGHT = WALL_HEIGHT - 4;

// Oldest first
static std::deque<ANITILE*> gBulletHoles;


static HoleMaterial GetHoleMaterial(STRUCTURE const& wall)
{
	switch (wall.pDBStructureRef->pDBStructure->ubArmour)
	{
		case MATERIAL_WOOD_WALL:
		case MATERIAL_PLYWOOD_WALL:
		case MATERIAL_LIVE_WOOD:
		case MATERIAL_FURNITURE:
			return HOLE_WOOD;

		case MATERIAL_LIGHT_METAL:
		case MATERIAL_THICKER_METAL:
		case MATERIAL_HEAVY_METAL:
		case MATERIAL_INDESTRUCTABLE_METAL:
		case MATERIAL_THICKER_METAL_WITH_SCREEN_WINDOWS:
			return HOLE_METAL;

		default:
			return HOLE_STONE;
	}
}


static void RemoveHole(std::deque<ANITILE*>::iterator const i)
{
	DeleteAniTile(*i);
	gBulletHoles.erase(i);
}


// Make room for another hole by removing the oldest ones
static void EnforceLimits(GridNo const grid_no)
{
	auto const on_wall = [grid_no](ANITILE const* const a) { return a->sGridNo == grid_no; };

	if (static_cast<size_t>(std::count_if(gBulletHoles.begin(), gBulletHoles.end(), on_wall)) >= MAX_HOLES_PER_WALL)
	{
		RemoveHole(std::find_if(gBulletHoles.begin(), gBulletHoles.end(), on_wall));
	}
	if (gBulletHoles.size() >= MAX_HOLES) RemoveHole(gBulletHoles.begin());
}


static void CreateHole(GridNo const grid_no, INT16 const x, INT16 const y, INT16 const z, INT16 const frame)
{
	EnforceLimits(grid_no);

	ANITILE_PARAMS a{};
	a.zCachedFile = BULLET_HOLES_STI;
	a.sGridNo     = grid_no;
	a.ubLevelID   = ANI_STRUCT_LEVEL;
	a.uiFlags     = ANITILE_PAUSED | ANITILE_WALL_DECAL;
	a.sStartFrame = frame;
	a.sX          = x;
	a.sY          = y;
	a.sZ          = z;

	ANITILE* const hole = CreateAnimationTile(&a);
	if (!hole) return;

	// It never changes, so let it be drawn together with the wall
	hole->pLevelNode->uiFlags &= ~(LEVELNODE_LASTDYNAMIC | LEVELNODE_UPDATESAVEBUFFERONCE);
	gBulletHoles.push_back(hole);

	SetRenderFlags(RENDER_FLAG_FULL);
}


void AddBulletHole(BULLET const& b, STRUCTURE const& wall, bool const fStopped)
{
	if (!gamepolicy(bullet_holes)) return;

	// Doors move and windows have their own graphics for being hit
	if (!(wall.fFlags & STRUCTURE_WALL)) return;
	if (wall.fFlags & (STRUCTURE_WALLNWINDOW | STRUCTURE_ANYDOOR)) return;

	bool const left = wall.ubWallOrientation & ORIENT_LEFT;
	if (!left && !(wall.ubWallOrientation & ORIENT_RIGHT)) return;

	double const scale = FIXEDPT_FRACTIONAL_RESOLUTION;
	double const dx = b.qIncrX / scale;
	double const dy = b.qIncrY / scale;
	double const dz = b.qIncrZ / scale;
	double       x  = b.qCurrX / scale;
	double       y  = b.qCurrY / scale;
	double       z  = b.qCurrZ / scale;

	/* Left walls are on the south edge of their tile and right walls on the east
	 * edge. Only these sides face the camera, so a bullet from behind has to get
	 * through the wall to leave a visible hole. */
	double const towards_camera = left ? dy : dx;
	if (towards_camera == 0)             return;
	if (towards_camera > 0 && fStopped)  return;

	INT16 tile_x;
	INT16 tile_y;
	ConvertGridNoToCellXY(wall.sGridNo, &tile_x, &tile_y);

	// Follow the path of the bullet to where it crosses the surface of the wall
	double const surface = (left ? tile_y : tile_x) + CELL_X_SIZE;
	double const steps   = (surface - (left ? y : x)) / towards_camera;
	x += dx * steps;
	y += dy * steps;
	z += dz * steps;

	// A bullet grazing the wall can cross the surface beyond the end of the wall
	double const along = left ? x - tile_x : y - tile_y;
	if (along < 0 || along >= CELL_X_SIZE) return;

	double const height = CONVERT_HEIGHTUNITS_TO_PIXELS(z) - gpWorldLevelData[wall.sGridNo].sHeight;
	if (height < MIN_HOLE_HEIGHT || MAX_HOLE_HEIGHT < height) return;

	INT16 const frame = GetHoleMaterial(wall) * NUM_HOLE_VARIANTS + Random(NUM_HOLE_VARIANTS);

	CreateHole(wall.sGridNo,
		static_cast<INT16>(std::lround(x)),
		static_cast<INT16>(std::lround(y)),
		static_cast<INT16>(std::lround(height)),
		frame);
}


void RemoveBulletHoles(GridNo const grid_no)
{
	for (auto i = gBulletHoles.begin(); i != gBulletHoles.end();)
	{
		if ((*i)->sGridNo == grid_no)
		{
			DeleteAniTile(*i);
			i = gBulletHoles.erase(i);
		}
		else
		{
			++i;
		}
	}
}


void RemoveAllBulletHoles()
{
	for (ANITILE* const i : gBulletHoles) DeleteAniTile(i);
	gBulletHoles.clear();
}


void SaveBulletHolesToMapTempFile(const SGPSector& sector)
{
	ST::string const filename = GetMapTempFileName(SF_BULLET_HOLES_TEMP_FILE_EXISTS, sector);
	GCM->tempFiles()->deleteFile(filename);

	if (gBulletHoles.empty())
	{
		ReSetSectorFlag(sector, SF_BULLET_HOLES_TEMP_FILE_EXISTS);
		return;
	}

	AutoSGPFile f(GCM->tempFiles()->openForWriting(filename, true));

	UINT32 const count = static_cast<UINT32>(gBulletHoles.size());
	f->write(&count, sizeof(count));
	for (ANITILE const* const i : gBulletHoles)
	{
		BYTE data[HOLE_SAVE_SIZE];
		DataWriter d{data};
		INJ_I16(d, i->sGridNo)
		INJ_I16(d, i->sRelativeX)
		INJ_I16(d, i->sRelativeY)
		INJ_I16(d, i->pLevelNode->sRelativeZ)
		INJ_I16(d, i->sStartFrame)
		Assert(d.getConsumed() == lengthof(data));
		f->write(data, sizeof(data));
	}

	SetSectorFlag(sector, SF_BULLET_HOLES_TEMP_FILE_EXISTS);
}


void LoadBulletHolesFromMapTempFile(const SGPSector& sector)
{
	RemoveAllBulletHoles();
	if (!gamepolicy(bullet_holes)) return;

	AutoSGPFile f(GCM->tempFiles()->openForReading(GetMapTempFileName(SF_BULLET_HOLES_TEMP_FILE_EXISTS, sector)));

	UINT32 count;
	f->read(&count, sizeof(count));
	for (UINT32 i = 0; i != count; ++i)
	{
		BYTE data[HOLE_SAVE_SIZE];
		f->read(data, sizeof(data));

		INT16 grid_no;
		INT16 x;
		INT16 y;
		INT16 z;
		INT16 frame;
		DataReader d{data};
		EXTR_I16(d, grid_no)
		EXTR_I16(d, x)
		EXTR_I16(d, y)
		EXTR_I16(d, z)
		EXTR_I16(d, frame)
		Assert(d.getConsumed() == lengthof(data));

		if (grid_no < 0 || WORLD_MAX <= grid_no) continue;
		if (frame < 0 || NUM_HOLE_FRAMES <= frame) continue;
		if (!FindStructure(grid_no, STRUCTURE_WALL)) continue;

		CreateHole(grid_no, x, y, z, frame);
	}
}
