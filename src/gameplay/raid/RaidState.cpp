#include "gameplay/raid/RaidState.h"
#include "core/Json.h"
#include "core/Log.h"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <iterator>

namespace tl {
namespace {

constexpr float kContainerSize = 1.10f;
constexpr float kContainerHeight = 0.95f;

Vec3 ContainerColor(const std::string& type) {
    if (type == "safe") return {0.30f, 0.40f, 0.36f};
    if (type == "cabinet") return {0.36f, 0.50f, 0.62f};
    if (type == "drop") return {0.78f, 0.64f, 0.28f};
    return {0.62f, 0.46f, 0.28f};
}

float HorizontalDist(const Vec3& a, const Vec3& b) {
    const float dx = a.x - b.x;
    const float dz = a.z - b.z;
    return std::sqrt(dx * dx + dz * dz);
}

bool Blocked(const Vec3& from, const Vec3& to, const std::vector<Aabb>& colliders) {
    const Vec3 delta = Vec3Sub(to, from);
    const float dist = std::sqrt(Vec3Dot(delta, delta));
    if (dist < 1e-4f) return false;
    const Vec3 dir = Vec3Scale(delta, 1.0f / dist);
    for (const Aabb& c : colliders) {
        float t = 0.0f;
        if (RayAabb(from, dir, c, dist, t) && t > 0.05f && t < dist - 0.05f) {
            return true;
        }
    }
    return false;
}

} // namespace

bool LoadRaidConfig(const char* path, RaidConfig& cfg) {
    std::ifstream fp(path);
    if (!fp) {
        Log::Error("Cannot open raid config %s", path);
        return false;
    }
    const std::string text((std::istreambuf_iterator<char>(fp)), std::istreambuf_iterator<char>());
    Json json;
    if (!json.Parse(text) || json.type != Json::Type::Object) {
        Log::Error("Invalid raid config JSON: %s", path);
        return false;
    }
    if (static_cast<int>(json.Number("version", 0)) != 1) {
        Log::Error("Unsupported raid config version");
        return false;
    }
    const Json* player = json.Find("player");
    if (player && player->type == Json::Type::Object) {
        cfg.player_hp = static_cast<float>(player->Number("hp", cfg.player_hp));
        cfg.spawn_x = static_cast<float>(player->Number("spawn_x", cfg.spawn_x));
        cfg.spawn_z = static_cast<float>(player->Number("spawn_z", cfg.spawn_z));
        cfg.yaw = static_cast<float>(player->Number("yaw", cfg.yaw));
    }
    const Json* medkit = json.Find("medkit");
    if (medkit && medkit->type == Json::Type::Object) {
        cfg.medkit_heal = static_cast<float>(medkit->Number("heal", cfg.medkit_heal));
        cfg.medkit_seconds = static_cast<float>(medkit->Number("seconds", cfg.medkit_seconds));
    }
    const Json* interact = json.Find("interact");
    if (interact && interact->type == Json::Type::Object) {
        cfg.interact_range = static_cast<float>(interact->Number("range", cfg.interact_range));
        cfg.search_seconds = static_cast<float>(interact->Number("search_seconds", cfg.search_seconds));
    }
    const Json* extract = json.Find("extract");
    if (extract && extract->type == Json::Type::Object) {
        cfg.extract_x = static_cast<float>(extract->Number("x", cfg.extract_x));
        cfg.extract_z = static_cast<float>(extract->Number("z", cfg.extract_z));
        cfg.extract_radius = static_cast<float>(extract->Number("radius", cfg.extract_radius));
        cfg.extract_seconds = static_cast<float>(extract->Number("seconds", cfg.extract_seconds));
    }
    const Json* ai = json.Find("ai");
    if (ai && ai->type == Json::Type::Object) {
        cfg.ai.sight_range = static_cast<float>(ai->Number("sight_range", cfg.ai.sight_range));
        cfg.ai.fov_cos = static_cast<float>(ai->Number("fov_cos", cfg.ai.fov_cos));
        cfg.ai.patrol_speed = static_cast<float>(ai->Number("patrol_speed", cfg.ai.patrol_speed));
        cfg.ai.chase_speed = static_cast<float>(ai->Number("chase_speed", cfg.ai.chase_speed));
        cfg.ai.fire_cooldown = static_cast<float>(ai->Number("fire_cooldown", cfg.ai.fire_cooldown));
        cfg.ai.damage = static_cast<float>(ai->Number("damage", cfg.ai.damage));
        cfg.ai.hit_chance = static_cast<float>(ai->Number("hit_chance", cfg.ai.hit_chance));
        cfg.ai.perception_budget = static_cast<int>(ai->Number("perception_budget", cfg.ai.perception_budget));
    }
    const Json* containers = json.Find("containers");
    if (containers && containers->type == Json::Type::Array) {
        cfg.containers.clear();
        for (const Json& c : containers->array) {
            if (c.type != Json::Type::Object) continue;
            const std::string type = c.String("type", "crate");
            const Vec3 pos{static_cast<float>(c.Number("x", 0.0)), 0.0f,
                           static_cast<float>(c.Number("z", 0.0))};
            cfg.containers.push_back({type, pos});
        }
    }
    const Json* enemies = json.Find("enemies");
    if (enemies && enemies->type == Json::Type::Array) {
        cfg.enemies.clear();
        for (const Json& e : enemies->array) {
            if (e.type != Json::Type::Object) continue;
            SentinelSpawn s;
            s.pos = {static_cast<float>(e.Number("x", 0.0)), 0.0f,
                     static_cast<float>(e.Number("z", 0.0))};
            s.patrol_a = {static_cast<float>(e.Number("patrol_x1", s.pos.x)), 0.0f,
                          static_cast<float>(e.Number("patrol_z1", s.pos.z))};
            s.patrol_b = {static_cast<float>(e.Number("patrol_x2", s.pos.x)), 0.0f,
                          static_cast<float>(e.Number("patrol_z2", s.pos.z))};
            s.hp = static_cast<float>(e.Number("hp", 100.0));
            cfg.enemies.push_back(s);
        }
    }
    Log::Info("Loaded raid config: %zu containers, %zu sentinels, extract (%.1f, %.1f)",
              cfg.containers.size(), cfg.enemies.size(), cfg.extract_x, cfg.extract_z);
    return true;
}

Aabb ContainerBox(const LootContainer& c) {
    const float half = kContainerSize * 0.5f;
    return {{c.pos.x - half, c.pos.y, c.pos.z - half},
            {c.pos.x + half, c.pos.y + kContainerHeight, c.pos.z + half}};
}

void BuildRaidContainers(const RaidConfig& cfg, std::vector<LootContainer>& out) {
    out.clear();
    out.reserve(cfg.containers.size() + 8);
    for (const auto& cs : cfg.containers) {
        LootContainer c;
        c.type = cs.first;
        c.table = (cs.first == "safe" || cs.first == "cabinet" || cs.first == "drop")
                      ? cs.first : "crate";
        c.pos = cs.second;
        c.color = ContainerColor(c.type);
        c.aabb = ContainerBox(c);
        out.push_back(c);
    }
}

void AddDropContainer(std::vector<LootContainer>& containers, const Vec3& pos) {
    LootContainer c;
    c.type = "drop";
    c.table = "drop";
    c.pos = {pos.x, 0.0f, pos.z};
    c.color = ContainerColor("drop");
    c.is_drop = true;
    c.aabb = ContainerBox(c);
    containers.push_back(c);
}

void AppendContainerInstances(const std::vector<LootContainer>& containers,
                              std::vector<Instance>& out, float time_s) {
    const float pulse = 0.85f + 0.15f * std::sin(time_s * 4.0f);
    for (const LootContainer& c : containers) {
        const float k = c.searched ? 0.45f : (c.search_timer > 0.0f ? pulse : 1.0f);
        out.push_back(Instance{c.aabb, Vec3Scale(c.color, k)});
    }
}

void AppendExtractInstance(const RaidConfig& cfg, std::vector<Instance>& out, float time_s) {
    const float pulse = 0.65f + 0.35f * std::sin(time_s * 3.0f);
    const Vec3 color{0.18f * pulse, 0.78f * pulse, 0.36f * pulse};
    out.push_back(Instance{
        Aabb{{cfg.extract_x - cfg.extract_radius, 0.01f, cfg.extract_z - cfg.extract_radius},
             {cfg.extract_x + cfg.extract_radius, 0.06f, cfg.extract_z + cfg.extract_radius}},
        color});
    out.push_back(Instance{
        Aabb{{cfg.extract_x - 0.45f, 0.06f, cfg.extract_z - 0.45f},
             {cfg.extract_x + 0.45f, 3.20f, cfg.extract_z + 0.45f}},
        Vec3Scale(color, 0.55f)});
}

int FindNearbyContainer(const RaidState& raid, const Character& player,
                        const std::vector<Aabb>& colliders) {
    const Vec3 eye = player.Eye();
    const Vec3 fwd = player.LookDirection();
    int best = -1;
    float best_dist = raid.cfg ? raid.cfg->interact_range : 2.8f;
    for (std::size_t i = 0; i < raid.containers.size(); ++i) {
        const LootContainer& c = raid.containers[i];
        if (c.searched || c.search_timer > 0.0f) continue;
        const Vec3 center{c.pos.x, c.pos.y + kContainerHeight * 0.5f, c.pos.z};
        const float dist = HorizontalDist(eye, center);
        if (dist > best_dist) continue;
        const Vec3 to = Vec3Normalize(Vec3Sub(center, eye));
        if (dist > 1.5f && Vec3Dot(fwd, to) < 0.25f) continue;
        if (Blocked(eye, center, colliders)) continue;
        best = static_cast<int>(i);
        best_dist = dist;
    }
    return best;
}

bool BeginSearch(RaidState& raid, int index, std::string& message) {
    if (index < 0 || static_cast<std::size_t>(index) >= raid.containers.size()) return false;
    LootContainer& c = raid.containers[index];
    if (c.searched || c.search_timer > 0.0f) {
        message = "CONTAINER EMPTY";
        return false;
    }
    c.search_timer = raid.cfg ? raid.cfg->search_seconds : 1.1f;
    message = "SEARCHING " + c.type;
    return true;
}

bool BeginHeal(RaidState& raid, std::string& message) {
    if (raid.heal_timer > 0.0f) return false;
    if (raid.hp >= raid.max_hp - 0.5f) {
        message = "HP FULL";
        return false;
    }
    if (raid.backpack.FindFirst("medkit") < 0) {
        message = "NO MEDKIT";
        return false;
    }
    const int idx = raid.backpack.FindFirst("medkit");
    raid.backpack.RemoveAt(idx);
    raid.heal_timer = raid.cfg ? raid.cfg->medkit_seconds : 1.2f;
    message = "USING MEDKIT";
    return true;
}

void UpdateRaid(RaidState& raid, float dt, const Character& player,
                const ItemDatabase& db, unsigned& rng, std::string& message) {
    raid.damage_flash = std::max(0.0f, raid.damage_flash - dt * 2.5f);
    if (raid.phase == RaidPhase::Extracted || raid.phase == RaidPhase::Dead) return;

    if (raid.hp <= 0.0f) {
        raid.phase = RaidPhase::Dead;
        message = "KIA - ALL CARRIED ITEMS LOST";
        return;
    }

    if (raid.heal_timer > 0.0f) {
        raid.heal_timer -= dt;
        if (raid.heal_timer <= 0.0f) {
            raid.heal_timer = 0.0f;
            raid.hp = std::min(raid.max_hp, raid.hp + (raid.cfg ? raid.cfg->medkit_heal : 45.0f));
            message = "HP RESTORED";
        }
    }

    for (LootContainer& c : raid.containers) {
        if (c.search_timer <= 0.0f) continue;
        c.search_timer -= dt;
        if (c.search_timer > 0.0f) continue;
        c.search_timer = 0.0f;
        c.searched = true;
        ++raid.searched_count;
        const std::vector<std::string> ids = db.Roll(c.table, rng);
        int placed = 0;
        std::string loot_names;
        for (const std::string& id : ids) {
            const ItemDef* def = db.Find(id);
            if (!def) continue;
            if (raid.backpack.AutoPlace(*def)) {
                ++placed;
                if (!loot_names.empty()) loot_names += " + ";
                loot_names += def->name;
            }
        }
        if (placed == 0) message = "BACKPACK FULL - NOTHING TAKEN";
        else if (static_cast<int>(ids.size()) > placed) message = "PARTIAL LOOT: " + loot_names;
        else message = "LOOTED: " + loot_names;
    }

    const float dist = raid.cfg
        ? HorizontalDist(player.pos, {raid.cfg->extract_x, 0.0f, raid.cfg->extract_z})
        : 1e9f;
    const bool in_zone = raid.cfg && dist <= raid.cfg->extract_radius;
    if (in_zone) {
        raid.phase = RaidPhase::Extracting;
        raid.extract_timer += dt;
        if (raid.extract_timer >= raid.cfg->extract_seconds) {
            raid.phase = RaidPhase::Extracted;
            message = "EXTRACTED";
        }
    } else {
        raid.phase = RaidPhase::InRaid;
        raid.extract_timer = 0.0f;
    }
}

} // namespace tl
