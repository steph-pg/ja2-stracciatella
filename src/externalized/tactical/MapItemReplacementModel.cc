#include "MapItemReplacementModel.h"
#include "ItemModel.h"

static const ItemModel* GetItemFromValue(const JsonValue& val, const ItemSystem* items)
{
	if (val.isString()) {
		auto str = val.toString();
		return items->getItemByName(str);
	}
	if (val.isInt()) {
		auto id = val.toInt();
		return items->getItem(id);
	}
	throw std::runtime_error("value should be internal name or item id");
}

// The source of a replacement is an item index as stored in map files. Maps
// made for other games (e.g. Wildfire) contain indices that this game does
// not define, which is exactly why they need replacing, so a numeric source
// is taken as-is instead of being looked up.
static uint16_t GetSourceIndex(const JsonValue& val, const ItemSystem* items)
{
	if (val.isInt()) {
		auto id = val.toInt();
		if (id < 0 || id > UINT16_MAX)
		{
			throw std::runtime_error("item id out of range");
		}
		return static_cast<uint16_t>(id);
	}
	return GetItemFromValue(val, items)->getItemIndex();
}

std::map<uint16_t, uint16_t> MapItemReplacementModel::deserialize(const JsonValue& json, const ItemSystem* items)
{
	std::map<uint16_t, uint16_t> mapping;
	for (auto& item : json.toVec())
	{
		auto m = item.toObject();
		uint16_t const fromIndex = GetSourceIndex(m["from"], items);
		const ItemModel* toItem = GetItemFromValue(m["to"], items);

		if (toItem == NULL)
		{
			throw std::runtime_error("Item not found");
		}
		mapping.insert(std::make_pair(fromIndex, toItem->getItemIndex()));
	}

	return mapping;
}
