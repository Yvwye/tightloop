#pragma once

#include "gameplay/inventory/GridInventory.h"
#include "gameplay/raid/RaidState.h"

#include <string>

namespace tl {

struct MetaState {
    int version = 1;
    int rubles = 0;
    int raids_total = 0;
    int raids_extracted = 0;
    int raids_dead = 0;
    int last_value = 0;
    std::string last_result = "NONE";
    GridInventory stash;
};

bool LoadMetaState(const char* path, const ItemDatabase& db, MetaState& meta);
bool SaveMetaState(const char* path, const MetaState& meta);
void BeginRaid(MetaState& meta, RaidState& raid, const ItemDatabase& db,
               const RaidConfig& cfg, const char* profile_path);
void FinishRaid(MetaState& meta, RaidState& raid, const ItemDatabase& db,
                const char* profile_path);

} // namespace tl
