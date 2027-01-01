#include "Fire_Effects.h"

#include "Animation_Data.h"
#include "Campaign_Types.h"
#include "ContentManager.h"
#include "Explosion_Control.h"
#include "GameInstance.h"
#include "Game_Clock.h"
#include "Isometric_Utils.h"
#include "Lighting.h"
#include "LoadSaveData.h"
#include "Logger.h"
#include "OppList.h"
#include "Overhead.h"
#include "Random.h"
#include "RenderWorld.h"
#include "Render_Fun.h"
#include "SGPFile.h"
#include "Soldier_Control.h"
#include "Soldier_Macros.h"
#include "Structure.h"
#include "Structure_Internals.h"
#include "Tactical_Save.h"
#include "Tile_Animation.h"
#include "WorldDef.h"
#include "WorldMan.h"

#include <algorithm>
#include <bitset>
#include <vector>


enum FireSize : UINT8
{
	FIRE_SMALL,
	FIRE_MEDIUM,
	FIRE_LARGE,
	NUM_FIRE_SIZES
};

static char const* const gFlameGraphics[NUM_FIRE_SIZES] =
{
	"sti/tilecache/flames-small.sti",
	"sti/tilecache/flames-medium.sti",
	"sti/tilecache/flames-large.sti"
};

static char const* const gFireLights[NUM_FIRE_SIZES] = { "Light2", "Light3", "Light4" };

constexpr int NUM_FLAME_FRAMES = 16;

constexpr size_t MAX_FIRES = 80;

constexpr int MIN_FIRE_TURNS      = 3;
constexpr int MAX_FIRE_TURNS      = 5;
constexpr int SECONDS_PER_TURN    = 10; // in realtime, same as for gas

constexpr int FIRE_DAMAGE         = 10; // up to twice as much
constexpr int FIRE_BREATH_DAMAGE  = 1000;

// A fire close to another one that already gives light doesn't need its own
constexpr int FIRE_LIGHT_SPACING  = 3;

constexpr size_t FIRE_SAVE_SIZE   = 12;

struct FIRE
{
	GridNo        sGridNo;
	UINT8         ubTurnsLeft;
	FireSize      size;
	SOLDIERTYPE*  owner;
	UINT32        uiTimeOfLastUpdate;
	ANITILE*      flames;
	LIGHT_SPRITE* light;
};

static std::vector<FIRE>      gFires;
static std::bitset<WORLD_MAX> gBurningTiles; // for quick lookups by the AI


static bool IsFlammable(STRUCTURE const& s)
{
	// Wooden roofs are above every tile of a house, these don't burn
	if (s.fFlags & (STRUCTURE_ROOF | STRUCTURE_PERSON | STRUCTURE_CORPSE)) return false;
	if (s.sCubeOffset > 0) return false;

	switch (s.pDBStructureRef->pDBStructure->ubArmour)
	{
		case MATERIAL_WOOD_WALL:
		case MATERIAL_PLYWOOD_WALL:
		case MATERIAL_FURNITURE:
		case MATERIAL_CLOTH:
			return true;

		default:
			return false;
	}
}


static bool HasFlammableWall(GridNo const grid_no, Orientation const side)
{
	FOR_EACH_STRUCTURE(s, grid_no, STRUCTURE_WALLSTUFF)
	{
		if (s->ubWallOrientation & side && IsFlammable(*s)) return true;
	}
	return false;
}


bool IsTileFlammable(GridNo const grid_no)
{
	for (STRUCTURE const* s = gpWorldLevelData[grid_no].pStructureHead; s; s = s->pNext)
	{
		if (IsFlammable(*s)) return true;
	}

	// Left walls are on the south edge of their tile and right walls on the east edge
	return
		HasFlammableWall(NewGridNo(grid_no, DirectionInc(NORTH)), ORIENT_LEFT) ||
		HasFlammableWall(NewGridNo(grid_no, DirectionInc(WEST)),  ORIENT_RIGHT);
}


static ANITILE* CreateFlames(GridNo const grid_no, FireSize const size)
{
	ANITILE_PARAMS a{};
	a.zCachedFile = gFlameGraphics[size];
	a.sGridNo     = grid_no;
	a.ubLevelID   = ANI_STRUCT_LEVEL;
	a.uiFlags     = ANITILE_FORWARD | ANITILE_LOOPING;
	a.sDelay      = 70 + Random(30);
	a.sX          = CenterX(grid_no);
	a.sY          = CenterY(grid_no);
	// The walls of a tile are on the edges facing the camera. Lower the flames a
	// bit, which also puts them behind these walls.
	a.sZ          = FindStructure(grid_no, STRUCTURE_WALLSTUFF) ? -1 : 0;

	ANITILE* const flames = CreateAnimationTile(&a);
	if (!flames) return nullptr;

	// Don't let all fires flicker in step
	flames->sCurrentFrame             = Random(NUM_FLAME_FRAMES);
	flames->pLevelNode->sCurrentFrame = flames->sCurrentFrame;

	SetRenderFlags(RENDER_FLAG_FULL);
	return flames;
}


static void AddFire(GridNo const grid_no, UINT8 const turns, FireSize const size, SOLDIERTYPE* const owner, UINT32 const last_update)
{
	ANITILE* const flames = CreateFlames(grid_no, size);
	if (!flames) return;

	gFires.push_back(FIRE{ grid_no, turns, size, owner, last_update, flames, nullptr });
	gBurningTiles.set(grid_no);
}


// Fires burn down in their last two turns. Call UpdateFireLights() afterwards.
static void ShrinkFire(FIRE& f)
{
	FireSize const size =
		f.ubTurnsLeft <= 1 ? FIRE_SMALL :
		f.ubTurnsLeft == 2 ? std::min(f.size, FIRE_MEDIUM) :
		f.size;
	if (size == f.size) return;

	ANITILE* const flames = CreateFlames(f.sGridNo, size);
	if (!flames) return;

	DeleteAniTile(f.flames);
	f.flames = flames;
	f.size   = size;

	if (f.light)
	{
		LightSpriteDestroy(f.light);
		f.light = nullptr;
	}
}


void StartFire(GridNo const grid_no, SOLDIERTYPE* const owner)
{
	UINT8 const turns = MIN_FIRE_TURNS + Random(MAX_FIRE_TURNS - MIN_FIRE_TURNS + 1);

	if (IsTileOnFire(grid_no, 0))
	{
		for (FIRE& f : gFires)
		{
			if (f.sGridNo == grid_no) f.ubTurnsLeft = std::max(f.ubTurnsLeft, turns);
		}
		return;
	}

	if (gFires.size() >= MAX_FIRES) return;

	FireSize const size = static_cast<FireSize>(Random(NUM_FIRE_SIZES));
	SLOGD("Fire of size {} starts at {} for {} turns", static_cast<int>(size), grid_no, turns);
	AddFire(grid_no, turns, size, owner, GetWorldTotalSeconds());
}


static void CreateFireLight(FIRE& f)
{
	f.light = LightSpriteCreate(gFireLights[f.size]);
	if (!f.light) return;
	LightSpritePower(f.light, TRUE);
	LightSpritePosition(f.light, CenterX(f.sGridNo) / CELL_X_SIZE, CenterY(f.sGridNo) / CELL_Y_SIZE);
}


bool UpdateFireLights()
{
	bool changed = false;
	// The largest fires go first, their light reaches the farthest
	for (int size = NUM_FIRE_SIZES - 1; size >= 0; --size)
	{
		for (FIRE& f : gFires)
		{
			if (f.size != size) continue;

			// Walls stop light, so a fire in another room doesn't count
			bool const lit = std::any_of(gFires.begin(), gFires.end(), [&f](FIRE const& other)
			{
				return other.light &&
					gubWorldRoomInfo[other.sGridNo] == gubWorldRoomInfo[f.sGridNo] &&
					SpacesAway(other.sGridNo, f.sGridNo) < FIRE_LIGHT_SPACING;
			});
			if (lit) continue;

			CreateFireLight(f);
			changed |= f.light != nullptr;
		}
	}
	return changed;
}


bool RefreshFireLight(LIGHT_SPRITE const* const light)
{
	for (FIRE& f : gFires)
	{
		if (f.light != light) continue;
		LightSpriteDestroy(f.light);
		CreateFireLight(f);
		return true;
	}
	return false;
}


static void RemoveFire(FIRE const& f)
{
	DeleteAniTile(f.flames);
	if (f.light) LightSpriteDestroy(f.light);
	gBurningTiles.reset(f.sGridNo);
}


bool IsTileOnFire(GridNo const grid_no, INT8 const level)
{
	return level == 0 && 0 <= grid_no && grid_no < WORLD_MAX && gBurningTiles.test(grid_no);
}


bool CanFireHurtSoldier(SOLDIERTYPE const& s)
{
	return
		IsTileOnFire(s.sGridNo, s.bLevel) &&
		s.bActive && s.bInSector && s.bLife > 0 &&
		!(s.uiStatusFlags & SOLDIER_VEHICLE) && !AM_A_ROBOT(&s) &&
		!(s.fHitByGasFlags & HIT_BY_FIRE);
}


void BurnSoldier(SOLDIERTYPE& s, SOLDIERTYPE* const owner)
{
	s.fHitByGasFlags |= HIT_BY_FIRE;

	INT16 const damage = FIRE_DAMAGE + PreRandom(FIRE_DAMAGE + 1);
	SLOGD("Soldier {} is burnt for {}", s.ubID, damage);

	// Like gas, fire hurts directly, without armour or bleeding
	SoldierTakeDamage(&s, damage, FIRE_BREATH_DAMAGE, TAKE_DAMAGE_GAS, NULL);
	if (s.bLife >= CONSCIOUSNESS) DoMercBattleSound(&s, BATTLE_SOUND_HIT1);

	if (owner && owner->bTeam == OUR_TEAM && s.bTeam != OUR_TEAM)
	{
		ProcessImplicationsOfPCAttack(owner, &s, REASON_EXPLOSION);
	}
}


void DecayFires(UINT32 const uiTime, bool const updateSightings)
{
	if (gFires.empty()) return;

	// Burning someone may have side effects, so don't touch the fires meanwhile
	struct VICTIM { SOLDIERTYPE* soldier; SOLDIERTYPE* owner; };
	std::vector<VICTIM> victims;

	bool changed = false;
	for (auto f = gFires.begin(); f != gFires.end();)
	{
		UINT32 turns = 1;
		if (!(gTacticalStatus.uiFlags & INCOMBAT))
		{
			turns = (uiTime - f->uiTimeOfLastUpdate) / SECONDS_PER_TURN;
			if (turns == 0)
			{
				++f;
				continue;
			}
		}
		f->uiTimeOfLastUpdate = uiTime;

		SOLDIERTYPE* const s = WhoIsThere2(f->sGridNo, 0);
		if (s && CanFireHurtSoldier(*s)) victims.push_back({ s, f->owner });

		if (turns < f->ubTurnsLeft)
		{
			f->ubTurnsLeft -= turns;
			ShrinkFire(*f);
			changed = true;
			++f;
		}
		else
		{
			RemoveFire(*f);
			f       = gFires.erase(f);
			changed = true;
		}
	}

	if (changed)
	{
		// Fires may have relied on the light of others that shrank or went out
		UpdateFireLights();
		SetRenderFlags(RENDER_FLAG_FULL);
		if (updateSightings) AllTeamsLookForAll(TRUE);
	}

	for (VICTIM const& v : victims) BurnSoldier(*v.soldier, v.owner);
}


void RemoveAllFires()
{
	for (FIRE const& f : gFires) RemoveFire(f);
	gFires.clear();
}


void SaveFiresToMapTempFile(const SGPSector& sector)
{
	ST::string const filename = GetMapTempFileName(SF_FIRE_EFFECTS_TEMP_FILE_EXISTS, sector);
	GCM->tempFiles()->deleteFile(filename);

	if (gFires.empty())
	{
		ReSetSectorFlag(sector, SF_FIRE_EFFECTS_TEMP_FILE_EXISTS);
		return;
	}

	AutoSGPFile f(GCM->tempFiles()->openForWriting(filename, true));

	UINT32 const count = static_cast<UINT32>(gFires.size());
	f->write(&count, sizeof(count));
	for (FIRE const& i : gFires)
	{
		BYTE data[FIRE_SAVE_SIZE];
		DataWriter d{data};
		INJ_I16(   d, i.sGridNo)
		INJ_U8(    d, i.ubTurnsLeft)
		INJ_SOLDIER(d, i.owner)
		INJ_U32(   d, i.uiTimeOfLastUpdate)
		INJ_U8(    d, i.size)
		INJ_SKIP(  d, 3)
		Assert(d.getConsumed() == lengthof(data));
		f->write(data, sizeof(data));
	}

	SetSectorFlag(sector, SF_FIRE_EFFECTS_TEMP_FILE_EXISTS);
}


void LoadFiresFromMapTempFile(const SGPSector& sector)
{
	RemoveAllFires();

	AutoSGPFile f(GCM->tempFiles()->openForReading(GetMapTempFileName(SF_FIRE_EFFECTS_TEMP_FILE_EXISTS, sector)));

	UINT32 const now = GetWorldTotalSeconds();
	UINT32 count;
	f->read(&count, sizeof(count));
	for (UINT32 i = 0; i != count; ++i)
	{
		BYTE data[FIRE_SAVE_SIZE];
		f->read(data, sizeof(data));

		INT16        grid_no;
		UINT8        turns;
		SOLDIERTYPE* owner;
		UINT32       last_update;
		UINT8        size;
		DataReader d{data};
		EXTR_I16(   d, grid_no)
		EXTR_U8(    d, turns)
		EXTR_SOLDIER(d, owner)
		EXTR_U32(   d, last_update)
		EXTR_U8(    d, size)
		EXTR_SKIP(  d, 3)
		Assert(d.getConsumed() == lengthof(data));

		if (grid_no < 0 || WORLD_MAX <= grid_no || IsTileOnFire(grid_no, 0)) continue;

		// Has it burnt out while nobody was here?
		if (now - last_update >= static_cast<UINT32>(turns * SECONDS_PER_TURN)) continue;

		AddFire(grid_no, turns, static_cast<FireSize>(std::min<int>(size, FIRE_LARGE)), owner, last_update);
	}

	UpdateFireLights();
}
