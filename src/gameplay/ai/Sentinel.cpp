#include "gameplay/ai/Sentinel.h"

#include <algorithm>
#include <cmath>

namespace tl {
namespace {

constexpr float kHalfWidth = 0.38f;
constexpr float kBodyHeight = 1.80f;
constexpr float kEyeHeight = 1.55f;

} // namespace

unsigned SentinelSystem::NextRng() {
    rng_ ^= rng_ << 13;
    rng_ ^= rng_ >> 17;
    rng_ ^= rng_ << 5;
    return rng_;
}

Aabb SentinelSystem::BodyBox(const Sentinel& s) {
    return {{s.pos.x - kHalfWidth, s.pos.y, s.pos.z - kHalfWidth},
            {s.pos.x + kHalfWidth, s.pos.y + kBodyHeight, s.pos.z + kHalfWidth}};
}

bool SentinelSystem::HasLineOfSight(const Vec3& from, const Vec3& to,
                                    const std::vector<Aabb>& colliders) {
    const Vec3 delta = Vec3Sub(to, from);
    const float dist = std::sqrt(Vec3Dot(delta, delta));
    if (dist < 1e-4f) return true;
    const Vec3 dir = Vec3Scale(delta, 1.0f / dist);
    for (const Aabb& c : colliders) {
        float t = 0.0f;
        if (RayAabb(from, dir, c, dist, t) && t > 0.05f && t < dist - 0.05f) {
            return false;
        }
    }
    return true;
}

void SentinelSystem::MoveWithCollision(Sentinel& s, const Vec3& delta,
                                       const std::vector<Aabb>& colliders) const {
    const float orig_x = s.pos.x;
    s.pos.x += delta.x;
    const Aabb bx = BodyBox(s);
    for (const Aabb& c : colliders) {
        if (AabbOverlaps(bx, c)) { s.pos.x = orig_x; break; }
    }
    const float orig_z = s.pos.z;
    s.pos.z += delta.z;
    const Aabb bz = BodyBox(s);
    for (const Aabb& c : colliders) {
        if (AabbOverlaps(bz, c)) { s.pos.z = orig_z; break; }
    }
    s.pos.x = std::clamp(s.pos.x, -38.5f, 38.5f);
    s.pos.z = std::clamp(s.pos.z, -38.5f, 38.5f);
}

void SentinelSystem::Init(const SentinelConfig& cfg,
                          const std::vector<SentinelSpawn>& spawns) {
    cfg_ = cfg;
    sentinels_.clear();
    sentinels_.reserve(spawns.size());
    for (const SentinelSpawn& sp : spawns) {
        Sentinel s;
        s.pos = sp.pos;
        s.patrol_a = sp.patrol_a;
        s.patrol_b = sp.patrol_b;
        s.hp = sp.hp;
        s.max_hp = sp.hp;
        sentinels_.push_back(s);
    }
}

void SentinelSystem::Update(float dt, int frame_no, const Character& player,
                            const std::vector<Aabb>& colliders,
                            float& player_hp, bool& player_hit,
                            std::vector<Vec3>& death_positions) {
    player_hit = false;
    const int n = static_cast<int>(sentinels_.size());
    if (n == 0) return;
    const Vec3 player_eye = player.Eye();
    const int budget = std::max(1, cfg_.perception_budget);

    for (int i = 0; i < n; ++i) {
        Sentinel& s = sentinels_[i];
        if (s.state == SentinelState::Dead) continue;
        s.fire_cd = std::max(0.0f, s.fire_cd - dt);

        // Staggered perception: only `budget` sentinels raycast per fixed step.
        if ((frame_no * budget + i) % n < budget) {
            const Vec3 eye{s.pos.x, s.pos.y + kEyeHeight, s.pos.z};
            const Vec3 to_player = Vec3Sub(player_eye, eye);
            const float dist = std::sqrt(Vec3Dot(to_player, to_player));
            const Vec3 fwd{std::sin(s.yaw), 0.0f, -std::cos(s.yaw)};
            const Vec3 flat = Vec3Normalize({to_player.x, 0.0f, to_player.z});
            const bool in_fov = (dist < cfg_.sight_range) &&
                                (Vec3Dot(fwd, flat) >= cfg_.fov_cos || dist < 4.0f);
            s.has_los = in_fov && HasLineOfSight(eye, player_eye, colliders);
            if (s.has_los) {
                s.alert_timer = 1.5f;
                if (s.state == SentinelState::Patrol) s.state = SentinelState::Alert;
            }
        }

        if (s.alert_timer > 0.0f) s.alert_timer -= dt;
        if (s.has_los || s.alert_timer > 0.0f) {
            s.state = s.has_los ? SentinelState::Attack : SentinelState::Chase;
        } else if (s.state != SentinelState::Patrol) {
            s.state = SentinelState::Patrol;
        }

        Vec3 target = s.to_b ? s.patrol_b : s.patrol_a;
        float speed = cfg_.patrol_speed;
        if (s.state == SentinelState::Attack || s.state == SentinelState::Chase) {
            target = player.pos;
            speed = cfg_.chase_speed;
        } else if (s.state == SentinelState::Alert) {
            speed = 0.0f;
        }

        const Vec3 to_target = Vec3Sub(target, s.pos);
        const float dist = std::sqrt(to_target.x * to_target.x + to_target.z * to_target.z);
        if (s.state == SentinelState::Patrol) {
            if (dist < 0.6f) s.to_b = !s.to_b;
            if (dist > 0.05f) {
                s.yaw = std::atan2(to_target.x, -to_target.z);
            }
        }
        if (speed > 0.0f && dist > 1.2f) {
            const Vec3 dir = Vec3Scale(to_target, speed * dt / dist);
            MoveWithCollision(s, dir, colliders);
            s.yaw = std::atan2(to_target.x, -to_target.z);
        }

        if (s.state == SentinelState::Attack && s.has_los && s.fire_cd <= 0.0f) {
            s.fire_cd = cfg_.fire_cooldown;
            if ((NextRng() % 1000) / 1000.0f < cfg_.hit_chance) {
                player_hp = std::max(0.0f, player_hp - cfg_.damage);
                player_hit = true;
            }
        }
    }
    (void)death_positions;
}

void SentinelSystem::ApplyDamage(int index, float damage,
                                 std::vector<Vec3>& death_positions) {
    if (index < 0 || static_cast<std::size_t>(index) >= sentinels_.size()) return;
    Sentinel& s = sentinels_[static_cast<std::size_t>(index)];
    if (s.state == SentinelState::Dead) return;
    s.hp -= damage;
    s.alert_timer = 4.0f;
    s.state = SentinelState::Chase;
    if (s.hp <= 0.0f) {
        s.hp = 0.0f;
        s.state = SentinelState::Dead;
        death_positions.push_back(s.pos);
    }
}

void SentinelSystem::AppendInstances(std::vector<Instance>& out) const {
    for (const Sentinel& s : sentinels_) {
        const bool dead = (s.state == SentinelState::Dead);
        const float h = dead ? 0.45f : kBodyHeight;
        Vec3 color{0.30f, 0.48f, 0.62f};
        if (dead) color = {0.24f, 0.24f, 0.26f};
        else if (s.state == SentinelState::Attack) color = {0.85f, 0.24f, 0.20f};
        else if (s.state == SentinelState::Chase) color = {0.82f, 0.42f, 0.18f};
        else if (s.state == SentinelState::Alert) color = {0.86f, 0.72f, 0.24f};
        out.push_back(Instance{
            Aabb{{s.pos.x - kHalfWidth, s.pos.y, s.pos.z - kHalfWidth},
                 {s.pos.x + kHalfWidth, s.pos.y + h, s.pos.z + kHalfWidth}},
            color});
    }
}

std::vector<Aabb> SentinelSystem::HitBoxes() const {
    std::vector<Aabb> boxes;
    boxes.reserve(sentinels_.size());
    for (const Sentinel& s : sentinels_) {
        if (s.state == SentinelState::Dead) continue;
        boxes.push_back(BodyBox(s));
    }
    return boxes;
}

int SentinelSystem::AliveCount() const {
    int n = 0;
    for (const Sentinel& s : sentinels_) {
        if (s.state != SentinelState::Dead) ++n;
    }
    return n;
}

} // namespace tl
