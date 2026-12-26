#pragma once

#include "core/Math.h"
#include "physics/CharacterController.h"
#include "render/Renderer.h"

#include <vector>

namespace tl {

struct SentinelConfig {
    float sight_range = 26.0f;
    float fov_cos = 0.25f;
    float patrol_speed = 2.2f;
    float chase_speed = 4.0f;
    float fire_cooldown = 1.25f;
    float damage = 12.0f;
    float hit_chance = 0.42f;
    int perception_budget = 2;
};

struct SentinelSpawn {
    Vec3 pos{};
    Vec3 patrol_a{};
    Vec3 patrol_b{};
    float hp = 100.0f;
};

enum class SentinelState { Patrol, Alert, Chase, Attack, Dead };

struct Sentinel {
    Vec3 pos{};
    Vec3 patrol_a{};
    Vec3 patrol_b{};
    float hp = 100.0f;
    float max_hp = 100.0f;
    float yaw = 0.0f;
    float alert_timer = 0.0f;
    float fire_cd = 0.0f;
    bool to_b = true;
    bool has_los = false;
    SentinelState state = SentinelState::Patrol;
};

class SentinelSystem {
public:
    void Init(const SentinelConfig& cfg, const std::vector<SentinelSpawn>& spawns);
    void Update(float dt, int frame_no, const Character& player,
                const std::vector<Aabb>& colliders,
                float& player_hp, bool& player_hit,
                std::vector<Vec3>& death_positions);
    void ApplyDamage(int index, float damage, std::vector<Vec3>& death_positions);
    void AppendInstances(std::vector<Instance>& out) const;
    std::vector<Aabb> HitBoxes() const;
    int AliveCount() const;
    const std::vector<Sentinel>& Sentinels() const { return sentinels_; }

private:
    static Aabb BodyBox(const Sentinel& s);
    static bool HasLineOfSight(const Vec3& from, const Vec3& to,
                               const std::vector<Aabb>& colliders);
    void MoveWithCollision(Sentinel& s, const Vec3& delta,
                           const std::vector<Aabb>& colliders) const;
    unsigned NextRng();

    SentinelConfig cfg_{};
    std::vector<Sentinel> sentinels_;
    unsigned rng_ = 0x51A7E31Du;
};

} // namespace tl
