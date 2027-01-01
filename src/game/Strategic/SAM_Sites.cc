#include "SAM_Sites.h"
#include "ContentManager.h"
#include "Explosion_Control.h"
#include "GameInstance.h"
#include "Logger.h"
#include "SamSiteModel.h"
#include "SaveLoadMap.h"
#include "StrategicMap.h"
#include "Strategic_Movement.h"
#include "TileDat.h"
#include "Structure.h"
#include "TileDef.h"
#include "WorldMan.h"
#include "policy/GamePolicy.h"
#include <algorithm>
#include <string_theory/format>


Observable<> OnAirspaceControlUpdated = {};

static void UpdateAndDamageSAMIfFound(INT16 sSectorX, INT16 sSectorY, INT16 sSectorZ, INT16 sGridNo, void*, UINT8 ubDamage, BOOLEAN fIsDestroyed);
static void DisableSAMIfLastLauncherHit(INT16 x, INT16 y, INT8 z, INT16 gridno, STRUCTURE*, UINT8 damage, BOOLEAN is_destroyed);

void InitSAMSitesEngine()
{
	// handle SAM site damages
	OnStructureDamaged.addListener("default:sam", UpdateAndDamageSAMIfFound);
	OnStructureDamaged.addListener("default:sam_launchers", DisableSAMIfLastLauncherHit);
}

static UINT16 GetIntactLauncherIndex(SamSiteModel const& site)
{
	return GetTileIndexFromTypeSubIndex(site.launcherGraphic.tileType, site.launcherGraphic.subIndex);
}

void InitializeSAMSites()
{
	// All SAM sites start game in perfect working condition.
	for (auto samSite : GCM->getSamSites())
	{
		UINT8 ubSectorID = samSite->sectorId;
		StrategicMap[SGPSector(ubSectorID).AsStrategicIndex()].bSAMCondition = 100;
	}

	UpdateAirspaceControl();
}

static void ReplaceDestroyedLaunchers(SamSiteModel const& site, SGPSector const& sector)
{
	if (!gamepolicy(sam_launchers_destructible) || site.launcherGridNos.empty()) return;

	UINT16 const intact    = GetIntactLauncherIndex(site);
	UINT16 const destroyed = intact + 1;
	for (GridNo const gridno : site.launcherGridNos)
	{
		if (sector != gWorldSector)
		{ // Applied when the map gets loaded, does nothing for launchers still intact
			RemoveStructFromUnLoadedMapTempFile(gridno, destroyed, sector);
			AddStructToUnLoadedMapTempFile(gridno, intact, sector);
			continue;
		}

		if (IndexExistsInStructLayer(gridno, intact)) continue;
		ApplyMapChangesToMapTempFile app;
		RemoveStruct(gridno, destroyed);
		try
		{
			AddStructToHead(gridno, intact);
		}
		catch (FailedToAddNode const&)
		{
			SLOGW("No room to replace the SAM launcher at {}", gridno);
		}
	}
}

void UpdateSAMDoneRepair(const SGPSector& sec)
{
	// ATE: If we are below, return right away
	if (sec.z != 0) return;

	UINT8 const sector = sec.AsByte();
	auto samSite = GCM->findSamSiteBySector(sector);
	if (samSite == NULL)
	{
		SLOGW("There is no SAM site at sector {}", sec);
		return;
	}

	UINT16 const good_graphic = GetTileIndexFromTypeSubIndex(EIGHTISTRUCT, samSite->graphicIndex);
	UINT16 const damaged_graphic = good_graphic - 2; // Damaged one (current) is 2 less
	GridNo const gridno = samSite->gridNos[0];
	if (sec == gWorldSector)
	{ // Sector loaded, update graphic
		if (!IndexExistsInStructLayer(gridno, good_graphic))
		{
			ApplyMapChangesToMapTempFile app;
			RemoveStruct(gridno, damaged_graphic);
			AddStructToHead(gridno, good_graphic);
		}
	}
	else
	{ // We add temp changes to map not loaded
		RemoveStructFromUnLoadedMapTempFile(gridno, damaged_graphic, sec);
		AddStructToUnLoadedMapTempFile(gridno, good_graphic, sec);
	}

	ReplaceDestroyedLaunchers(*samSite, sec);

	// SAM site may have been put back into working order
	UpdateAirspaceControl();
}

void HourlySAMSiteRepairUpdate()
{
	int const repair_hours = gamepolicy(sam_site_repair_days) * 24;
	if (repair_hours == 0) return;

	for (auto const* const site : GCM->getSamSites())
	{
		SGPSector const sector(site->sectorId);
		StrategicMapElement& e = StrategicMap[sector.AsStrategicIndex()];

		if (!e.fEnemyControlled || e.bSAMCondition >= MIN_CONDITION_FOR_SAM_SITE_TO_WORK)
		{
			e.usSAMHoursBroken = 0;
			continue;
		}

		// Nobody works on it while there are mercs around
		if (PlayerMercsInSector(sector) != 0) continue;

		if (++e.usSAMHoursBroken < repair_hours) continue;

		SLOGD("The enemy has repaired the SAM site in sector {}", sector);
		e.usSAMHoursBroken = 0;
		e.bSAMCondition    = 100;
		UpdateSAMDoneRepair(sector);
	}
}

void UpdateAirspaceControl()
{
	auto && samList{ GCM->getSamSites() };
	SGPSector sMap;
	for (sMap.x = 1; sMap.x < (MAP_WORLD_X - 1); sMap.x++)
	{
		for (sMap.y = 1; sMap.y < (MAP_WORLD_Y - 1); sMap.y++)
		{
			BOOLEAN fEnemyControlsAir = FALSE;
			INT8 bControllingSAM = GCM->getControllingSamSite(sMap.AsByte());
			if (bControllingSAM >= 0 && (UINT8)bControllingSAM < samList.size())
			{
				UINT8 ubSector = samList[bControllingSAM]->sectorId;
				StrategicMapElement* pSAMStrategicMap = &(StrategicMap[SGPSector(ubSector).AsStrategicIndex()]);

				// if the enemies own the controlling SAM site, and it's in working condition
				if ((pSAMStrategicMap->fEnemyControlled) && (pSAMStrategicMap->bSAMCondition >= MIN_CONDITION_FOR_SAM_SITE_TO_WORK))
				{
					fEnemyControlsAir = TRUE;
				}
			}

			StrategicMap[sMap.AsStrategicIndex()].fEnemyAirControlled = fEnemyControlsAir;
		}
	}

	OnAirspaceControlUpdated();
}

INT32 GetNumberOfSAMSitesUnderPlayerControl()
{
	INT32 n = 0;
	for (auto samSite : GCM->getSamSites())
	{
		UINT8 ubSectorID = samSite->sectorId;
		if (!StrategicMap[SGPSector(ubSectorID).AsStrategicIndex()].fEnemyControlled) ++n;
	}
	return n;
}

bool IsThereAFunctionalSAMSiteInSector(const SGPSector& sector)
{
	return IsThisSectorASAMSector(sector) &&
		StrategicMap[sector.AsStrategicIndex()].bSAMCondition >= MIN_CONDITION_FOR_SAM_SITE_TO_WORK;
}

bool IsThisSectorASAMSector(const SGPSector& sector)
{
	if (sector.z != 0) return false;

	UINT8 ubSector = sector.AsByte();
	return (GCM->findSamIDBySector(ubSector) > -1);
}


// a -1 will be returned upon failure
INT8 GetSAMIdFromSector(const SGPSector& sector)
{
	// check if valid sector
	if (sector.z != 0)
	{
		return(-1);
	}

	// get the sector value
	INT16 sSectorValue = sector.AsByte();
	return GCM->findSamIDBySector(sSectorValue);
}

bool DoesSAMExistHere(const SGPSector& sector, GridNo const gridno)
{
	// ATE: If we are below, return right away
	if (sector.z != 0) return false;

	for (auto s : GCM->getSamSites())
	{
		if (s->doesSamExistHere(sector, gridno))
		{
			return true;
		}
	}
	return false;
}

// Look for a SAM site, update
static void UpdateAndDamageSAMIfFound(INT16 sSectorX, INT16 sSectorY, INT16 sSectorZ, INT16 sGridNo, void*, UINT8 ubDamage, BOOLEAN fIsDestroyed)
{
	SGPSector sMap(sSectorX, sSectorY, sSectorZ);
	// OK, First check if SAM exists, and if not, return
	if (!DoesSAMExistHere(sMap, sGridNo))
	{
		return;
	}

	// Damage.....
	INT16 sSectorNo = sMap.AsStrategicIndex();
	SLOGD("SAM site at sector #{} is damaged by {} points", sSectorNo, ubDamage);
	if (StrategicMap[sSectorNo].bSAMCondition >= ubDamage)
	{
		StrategicMap[sSectorNo].bSAMCondition -= ubDamage;
	}
	else
	{
		StrategicMap[sSectorNo].bSAMCondition = 0;
	}

	// SAM site may have been put out of commission...
	UpdateAirspaceControl();

	// ATE: GRAPHICS UPDATE WILL GET DONE VIA NORMAL EXPLOSION CODE.....
}

// Destroying the last intact launcher disables the SAM site
static void DisableSAMIfLastLauncherHit(INT16 const x, INT16 const y, INT8 const z, INT16, STRUCTURE* const structure, UINT8, BOOLEAN)
{
	if (!gamepolicy(sam_launchers_destructible) || z != 0) return;

	SGPSector const sector(x, y, z);
	auto const* const site = GCM->findSamSiteBySector(sector.AsByte());
	if (!site) return;

	// Any damage turns an intact launcher into a destroyed one, but only after this call
	STRUCTURE* const base = FindBaseStructure(structure);
	if (!base) return;
	UINT16 const intact = GetIntactLauncherIndex(*site);
	auto const& launchers = site->launcherGridNos;
	if (std::find(launchers.begin(), launchers.end(), base->sGridNo) == launchers.end()) return;
	if (FindLevelNodeBasedOnStructure(base)->usIndex != intact) return;

	for (GridNo const gridno : launchers)
	{
		if (gridno != base->sGridNo && IndexExistsInStructLayer(gridno, intact)) return;
	}

	SLOGD("All launchers of the SAM site in sector {} are destroyed", sector);
	StrategicMap[sector.AsStrategicIndex()].bSAMCondition = 0;
	UpdateAirspaceControl();
}
