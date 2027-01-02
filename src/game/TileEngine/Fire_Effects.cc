#include "Fire_Effects.h"

#include "Animation_Data.h"
#include "Campaign_Types.h"
#include "ContentManager.h"
#include "Explosion_Control.h"
#include "GameInstance.h"
#include "Game_Clock.h"
#include "Handle_Items.h"
#include "Isometric_Utils.h"
#include "Lighting.h"
#include "LoadSaveData.h"
#include "Logger.h"
#include "OppList.h"
#include "Overhead.h"
#include "Random.h"
#include "RenderWorld.h"
#include "Render_Fun.h"
#include "SaveLoadMap.h"
#include "SGPFile.h"
#include "SmokeEffects.h"
#include "Soldier_Control.h"
#include "Soldier_Macros.h"
#include "StrategicMap.h"
#include "Structure.h"
#include "Structure_Internals.h"
#include "Tactical_Save.h"
#include "TileDef.h"
#include "Tile_Animation.h"
#include "WorldDef.h"
#include "WorldMan.h"
#include "World_Items.h"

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

// Chance in % for each tile next to a fire to fill with smoke, rolled every turn
constexpr int FIRE_SMOKE_CHANCE   = 25;

// Brown rubble, for things that have no debris of their own
constexpr INT8 GENERIC_DEBRIS     = 7;

// Piles of broken planks that fit on a single tile
constexpr UINT16 FIRST_PLANKS     = SECONDDEBRISSTRUCT7;
constexpr UINT16 LAST_PLANKS      = SECONDDEBRISSTRUCT10;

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


// A tile filled with smoke by a fire nearby, lasts for one turn
struct FIRE_SMOKE
{
	GridNo sGridNo;
	UINT32 uiTimeCreated;
};

static std::vector<FIRE_SMOKE> gFireSmoke; // not saved, the fires make new smoke when loaded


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


static bool IsPlanks(STRUCTURE const& s)
{
	for (UINT16 i = FIRST_PLANKS; i <= LAST_PLANKS; ++i)
	{
		if (gTileDatabase[i].pDBStructureRef == s.pDBStructureRef) return true;
	}
	return false;
}


// Does a fire on this tile turn the structure into rubble? Walls and doors stay.
static bool BurnsDown(STRUCTURE const& s)
{
	// Large furniture may burn on several tiles. The first fire leaves planks on
	// all of them, which the other fires must not remove again.
	if (IsPlanks(s)) return false;

	return IsFlammable(s) && !(s.fFlags & (STRUCTURE_WALLSTUFF | STRUCTURE_SWITCH | STRUCTURE_EXPLOSIVE | STRUCTURE_VEHICLE));
}


static void AddDebris(GridNo const grid_no, INT8 const debris)
{
	if (TypeRangeExistsInObjectLayer(grid_no, FIRSTEXPLDEBRIS, SECONDEXPLDEBRIS)) return;

	UINT16 const tile_idx = debris >= 40 ?
		GetTileIndexFromTypeSubIndex(SECONDEXPLDEBRIS, debris - 40) :
		GetTileIndexFromTypeSubIndex(FIRSTEXPLDEBRIS,  debris);

	ApplyMapChangesToMapTempFile app;
	AddObjectToHead(grid_no, tile_idx + Random(3)); // there are three variants of each
}


// Planks are an obstacle, so there must be nobody and nothing else in the way
static void AddPlanks(GridNo const grid_no)
{
	if (WhoIsThere2(grid_no, 0)) return;
	if (FindStructure(grid_no, STRUCTURE_BLOCKSMOVES | STRUCTURE_PERSON | STRUCTURE_CORPSE)) return;

	UINT16                  const tile_idx = FIRST_PLANKS + Random(LAST_PLANKS - FIRST_PLANKS + 1);
	DB_STRUCTURE_REF const* const planks   = gTileDatabase[tile_idx].pDBStructureRef;
	if (!planks || planks->pDBStructure->ubNumberOfTiles != 1) return; // not the graphics we expect
	if (!OkayToAddStructureToWorld(grid_no, 0, planks, INVALID_STRUCTURE_ID)) return;

	ApplyMapChangesToMapTempFile app;
	AddStructToHead(grid_no, tile_idx);
}


// Replace everything on the tile that burns down with rubble. Returns whether
// there was anything.
static bool BurnDownStructures(GridNo const grid_no)
{
	bool changed = false;
	for (STRUCTURE* s = gpWorldLevelData[grid_no].pStructureHead; s;)
	{
		STRUCTURE* const current = s;
		s = s->pNext;
		if (!BurnsDown(*current)) continue;

		BOOLEAN_S skip = false;
		BeforeStructureDamaged(gWorldSector.x, gWorldSector.y, gWorldSector.z, grid_no, current, 0, &skip);
		if (skip) continue;

		STRUCTURE* const base = FindBaseStructure(current);
		if (!base) continue;

		OnStructureDamaged(gWorldSector.x, gWorldSector.y, gWorldSector.z, grid_no, current, base->ubHitPoints, TRUE);

		// The next structure may be another part of this one
		while (s && s->usStructureID == current->usStructureID) s = s->pNext;

		GridNo const base_grid_no = base->sGridNo;
		INT8   const own_debris   = base->pDBStructureRef->pDBStructure->bDestructionPartner;
		bool   const blocks_moves = base->fFlags & STRUCTURE_BLOCKSMOVES;
		std::vector<GridNo> planks;
		for (auto const* const tile : base->pDBStructureRef->Tiles())
		{
			if (tile->fFlags & TILE_ON_ROOF) continue;

			GridNo const tile_grid_no = base_grid_no + tile->sPosRelToBase;
			AddDebris(tile_grid_no, own_debris > 0 ? own_debris : GENERIC_DEBRIS);
			// Don't block tiles that were free to walk on
			if (blocks_moves && !(tile->fFlags & TILE_PASSABLE)) planks.push_back(tile_grid_no);

			// Whatever was on or in it is now lying in the rubble, waiting to be seen
			PutItemPoolOnGround(tile_grid_no, 0);
			for (ITEM_POOL const* i = GetItemPool(tile_grid_no, 0); i; i = i->pNext)
			{
				WORLDITEM& wi = GetWorldItem(i->iItemIndex);
				if (wi.bVisible == HIDDEN_IN_OBJECT) wi.bVisible = INVISIBLE;
			}
		}

		SLOGD("Structure at {} burns down", base_grid_no);
		{
			ApplyMapChangesToMapTempFile app;
			RemoveStructFromLevelNode(base_grid_no, FindLevelNodeBasedOnStructure(base));
		}
		for (GridNo const i : planks) AddPlanks(i);

		RecompileLocalMovementCosts(base_grid_no);
		gTacticalStatus.uiFlags |= NOHIDE_REDUNDENCY;
		InvalidateWorldRedundency();
		SetRenderFlags(RENDER_FLAG_FULL);
		changed = true;
	}
	return changed;
}


bool BurnDownFurniture()
{
	bool changed = false;
	for (FIRE const& f : gFires) changed |= BurnDownStructures(f.sGridNo);
	return changed;
}


static void AddFireSmoke(GridNo const grid_no, UINT32 const now)
{
	// Leave the smoke and gas of grenades alone
	if (GetSmokeEffectOnTile(grid_no, 0) != SmokeEffectID::NOTHING) return;

	SMOKEEFFECT smoke{};
	smoke.sGridNo    = grid_no;
	smoke.ubDuration = 2; // less would show it dissipating
	AddSmokeEffectToTile(&smoke, GCM->getSmokeEffect(SmokeEffectID::SMOKE), grid_no, 0);
	gFireSmoke.push_back(FIRE_SMOKE{ grid_no, now });
}


static void RemoveFireSmoke(FIRE_SMOKE const& smoke)
{
	// Gas may have replaced it
	if (GetSmokeEffectOnTile(smoke.sGridNo, 0) == SmokeEffectID::SMOKE) RemoveSmokeEffectFromTile(smoke.sGridNo, 0);
}


// Fill random tiles around a fire with smoke
static void SmokeAround(GridNo const grid_no, UINT32 const now)
{
	for (int dir = 0; dir != NUM_WORLD_DIRECTIONS; ++dir)
	{
		GridNo const next = NewGridNo(grid_no, DirectionInc(dir));
		if (next == grid_no || !GridNoOnVisibleWorldTile(next) || IsTileOnFire(next, 0)) continue;
		// Smoke doesn't pass through walls
		if (gubWorldRoomInfo[next] != gubWorldRoomInfo[grid_no]) continue;
		if (Random(100) < FIRE_SMOKE_CHANCE) AddFireSmoke(next, now);
	}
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
	UINT32 const now = GetWorldTotalSeconds();
	AddFire(grid_no, turns, size, owner, now);
	SmokeAround(grid_no, now);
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
	if (gFires.empty() && gFireSmoke.empty()) return;

	// Burning someone may have side effects, so don't touch the fires meanwhile
	struct VICTIM { SOLDIERTYPE* soldier; SOLDIERTYPE* owner; };
	std::vector<VICTIM> victims;

	// Clear the old smoke first, the fires are going to make new one
	bool changed = std::erase_if(gFireSmoke, [uiTime](FIRE_SMOKE const& smoke)
	{
		if (!(gTacticalStatus.uiFlags & INCOMBAT) && uiTime - smoke.uiTimeCreated < SECONDS_PER_TURN) return false;
		RemoveFireSmoke(smoke);
		return true;
	}) != 0;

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
			SmokeAround(f->sGridNo, uiTime);
			changed = true;
			++f;
		}
		else
		{
			GridNo const grid_no = f->sGridNo;
			RemoveFire(*f);
			f = gFires.erase(f);
			AddFireSmoke(grid_no, uiTime); // the remains smoulder for a turn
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

	for (FIRE_SMOKE const& smoke : gFireSmoke) RemoveFireSmoke(smoke);
	gFireSmoke.clear();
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

		// In older saves furniture is still standing in the fire
		BurnDownStructures(grid_no);

		// Has it burnt out while nobody was here?
		if (now - last_update >= static_cast<UINT32>(turns * SECONDS_PER_TURN)) continue;

		AddFire(grid_no, turns, static_cast<FireSize>(std::min<int>(size, FIRE_LARGE)), owner, last_update);
	}

	for (FIRE const& i : gFires) SmokeAround(i.sGridNo, now);
	UpdateFireLights();
}
