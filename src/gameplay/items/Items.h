#pragma once

#include "core/Math.h"

#include <map>
#include <string>
#include <vector>

namespace tl {

struct ItemDef {
    std::string id;
    std::string name;
    std::string rarity;
    int value = 0;
    int w = 1;
    int h = 1;
    int stack = 1;
    float weight = 0.0f;
    Vec3 color{};
};

struct LootEntry {
    std::string id;
    int weight = 1;
};

struct LootTable {
    int rolls = 1;
    std::vector<LootEntry> entries;
};

struct ItemDatabase {
    std::vector<ItemDef> defs;
    std::map<std::string, LootTable> tables;

    const ItemDef* Find(const std::string& id) const;
    // Rolls a loot table and returns item ids (called on interaction, not per frame).
    std::vector<std::string> Roll(const std::string& table_name, unsigned& rng) const;
};

bool LoadItemDatabase(const char* path, ItemDatabase& db);

} // namespace tl
