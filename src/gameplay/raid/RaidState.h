#pragma once

#include "core/Math.h"
#include "gameplay/ai/Sentinel.h"
#include "gameplay/inventory/GridInventory.h"
#include "gameplay/items/Items.h"
#include "render/Renderer.h"

#include <string>
#include <utility>
#include <vector>

namespace tl {

struct RaidConfig {
    float player_hp = 100.0f;
    float spawn_x = -18.0f;
    float spawn_z = 0.0f;
    float yaw = 1.5707963f;
    float medkit_heal = 45.0f;
    float medkit_seconds = 1.2f;
    float interact_range = 2.8f;
    float search_seconds = 1.1f;
    float extract_x = 30.0f;
    float extract_z = 28.0f;
    float extract_radius = 3.0f;
    float extract_seconds = 4.0f;
    std::vector<std::pair<std::string, Vec3>> containers;
    std::vector<SentinelSpawn> enemies;
    SentinelConfig ai;
};

struct LootContainer {
    std::string type;
    std::string table;
    Vec3 pos{};
    Aabb aabb{};
    Vec3 color{};
    float search_timer = 0.0f;
    bool searched = false;
    bool is_drop = false;
};

enum class RaidPhase { InRaid, Extracting, Extracted, Dead };

struct RaidState {
    RaidPhase phase = RaidPhase::InRaid;
    float hp = 100.0f;
    float max_hp = 100.0f;
    float extract_timer = 0.0f;
    float heal_timer = 0.0f;
    float damage_flash = 0.0f;
    int searched_count = 0;
    GridInventory backpack;
    std::vector<LootContainer> containers;
    const RaidConfig* cfg = nullptr;
};

bool LoadRaidConfig(const char* path, RaidConfig& cfg);
void BuildRaidContainers(const RaidConfig& cfg, std::vector<LootContainer>& out);
void AddDropContainer(std::vector<LootContainer>& containers, const Vec3& pos);
Aabb ContainerBox(const LootContainer& c);
void AppendContainerInstances(const std::vector<LootContainer>& containers,
                              std::vector<Instance>& out, float time_s);
void AppendExtractInstance(const RaidConfig& cfg, std::vector<Instance>& out, float time_s);

int FindNearbyContainer(const RaidState& raid, const Character& player,
                        const std::vector<Aabb>& colliders);
bool BeginSearch(RaidState& raid, int index, std::string& message);
bool BeginHeal(RaidState& raid, std::string& message);
void UpdateRaid(RaidState& raid, float dt, const Character& player,
                const ItemDatabase& db, unsigned& rng, std::string& message);

} // namespace tl
