#pragma once

#include "JA2Types.h"
#include "Json.h"

#include "TilesetTileIndexModel.h"

#include <array>
#include <vector>

class SamSiteModel
{
public:
	SamSiteModel(uint8_t sectorId_, std::array<GridNo, 2> gridNos_);
	bool doesSamExistHere(const SGPSector& sector, GridNo const gridno) const;

	static SamSiteModel* deserialize(const JsonValue& obj);
	static void validateData(const std::vector<const SamSiteModel*>& models);

	uint8_t sectorId;

	// 2 gridNo of the SAM computer terminal. Always sorted in descending order, so the first element is the "anchor point".
	std::array<GridNo, 2> gridNos;

	//Use 3 if / orientation, 4 if \ orientation
	int8_t graphicIndex;

	// Base gridNos of the missile launchers, empty if there are none defined
	std::vector<GridNo> launcherGridNos;

	// The intact launcher, the next sub index is the destroyed one
	TilesetTileIndexModel launcherGraphic{ FIRSTTEXTURE, 1 };
};
