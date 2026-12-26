#include "gameplay/WeaponSystem.h"
#include "core/Json.h"
#include "core/Log.h"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <iterator>
#include <string>

namespace tl {
namespace {

constexpr int kKeyR = 0x52;

} // namespace

bool LoadWeaponConfig(const char* path, WeaponConfig& cfg) {
    std::ifstream fp(path);
    if (!fp) {
        Log::Warn("Cannot open weapon config %s, using defaults", path);
        return false;
    }
    const std::string text((std::istreambuf_iterator<char>(fp)), std::istreambuf_iterator<char>());
    Json json;
    if (!json.Parse(text)) {
        Log::Error("Invalid weapon config JSON: %s", path);
        return false;
    }
    cfg.name = json.String("name", cfg.name);
    cfg.rpm = static_cast<float>(json.Number("rpm", cfg.rpm));
    cfg.magazine = static_cast<int>(json.Number("magazine", cfg.magazine));
    cfg.reload_seconds = static_cast<float>(json.Number("reload_seconds", cfg.reload_seconds));
    cfg.damage = static_cast<float>(json.Number("damage", cfg.damage));
    cfg.range = static_cast<float>(json.Number("range", cfg.range));
    cfg.hip_fov_deg = static_cast<float>(json.Number("hip_fov_deg", cfg.hip_fov_deg));
    cfg.ads_fov_deg = static_cast<float>(json.Number("ads_fov_deg", cfg.ads_fov_deg));
    cfg.ads_time = static_cast<float>(json.Number("ads_time", cfg.ads_time));
    cfg.recoil_pitch = static_cast<float>(json.Number("recoil_pitch", cfg.recoil_pitch));
    cfg.recoil_yaw = static_cast<float>(json.Number("recoil_yaw", cfg.recoil_yaw));
    cfg.recoil_recovery = static_cast<float>(json.Number("recoil_recovery", cfg.recoil_recovery));
    cfg.view_kick = static_cast<float>(json.Number("view_kick", cfg.view_kick));
    cfg.view_hip = {static_cast<float>(json.Number("view_hip_x", cfg.view_hip.x)),
                    static_cast<float>(json.Number("view_hip_y", cfg.view_hip.y)),
                    static_cast<float>(json.Number("view_hip_z", cfg.view_hip.z))};
    cfg.view_ads = {static_cast<float>(json.Number("view_ads_x", cfg.view_ads.x)),
                    static_cast<float>(json.Number("view_ads_y", cfg.view_ads.y)),
                    static_cast<float>(json.Number("view_ads_z", cfg.view_ads.z))};
    cfg.view_scale = static_cast<float>(json.Number("view_scale", cfg.view_scale));
    cfg.view_yaw_offset = static_cast<float>(json.Number("view_yaw_offset", cfg.view_yaw_offset));
    cfg.hitmarker_seconds = static_cast<float>(json.Number("hitmarker_seconds", cfg.hitmarker_seconds));
    cfg.bob_amount = static_cast<float>(json.Number("bob_amount", cfg.bob_amount));
    return true;
}

void WeaponSystem::Init(const WeaponConfig& cfg) {
    cfg_ = cfg;
    ammo_ = cfg_.magazine;
}

float WeaponSystem::Random01() {
    rng_ ^= rng_ << 13;
    rng_ ^= rng_ >> 17;
    rng_ ^= rng_ << 5;
    return static_cast<float>(rng_ & 0x00FFFFFFu) / 16777216.0f;
}

bool WeaponSystem::RayAabb(const Vec3& origin, const Vec3& dir,
                           const Aabb& box, float max_t, float& hit_t) {
    float tmin = 0.0f;
    float tmax = max_t;
    const float o[3] = {origin.x, origin.y, origin.z};
    const float d[3] = {dir.x, dir.y, dir.z};
    const float mn[3] = {box.min.x, box.min.y, box.min.z};
    const float mx[3] = {box.max.x, box.max.y, box.max.z};
    for (int i = 0; i < 3; ++i) {
        if (std::abs(d[i]) < 1e-8f) {
            if (o[i] < mn[i] || o[i] > mx[i]) return false;
        } else {
            float t1 = (mn[i] - o[i]) / d[i];
            float t2 = (mx[i] - o[i]) / d[i];
            if (t1 > t2) std::swap(t1, t2);
            tmin = std::max(tmin, t1);
            tmax = std::min(tmax, t2);
            if (tmin > tmax) return false;
        }
    }
    hit_t = tmin;
    return true;
}

void WeaponSystem::Update(float dt, const InputState& input, Character& ch,
                          const std::vector<Aabb>& colliders, const std::vector<Aabb>& targets,
                          int& shots, int& hits) {
    const float ads_target = input.mouse_right ? 1.0f : 0.0f;
    const float ads_step = cfg_.ads_time > 1e-4f ? dt / cfg_.ads_time : 1.0f;
    ads_alpha_ = std::clamp(ads_alpha_ + (ads_target > ads_alpha_ ? ads_step : -ads_step),
                            0.0f, 1.0f);

    fire_cooldown_ = std::max(0.0f, fire_cooldown_ - dt);
    hitmarker_timer_ = std::max(0.0f, hitmarker_timer_ - dt);
    view_kick_ *= std::exp(-18.0f * dt);

    if (reload_timer_ > 0.0f) {
        reload_timer_ -= dt;
        if (reload_timer_ <= 0.0f) {
            reload_timer_ = 0.0f;
            ammo_ = cfg_.magazine;
        }
    } else if (input.key_pressed[kKeyR] || (ammo_ == 0 && input.mouse_left)) {
        reload_timer_ = cfg_.reload_seconds;
    }

    // Recoil recovery only cancels the recoil we injected, leaving player aim intact.
    const float recover = std::min(1.0f, cfg_.recoil_recovery * dt);
    ch.pitch -= recoil_pitch_ * recover;
    ch.yaw -= recoil_yaw_ * recover;
    recoil_pitch_ *= (1.0f - recover);
    recoil_yaw_ *= (1.0f - recover);

    if (input.mouse_left && fire_cooldown_ <= 0.0f && reload_timer_ <= 0.0f && ammo_ > 0) {
        fire_cooldown_ = 60.0f / std::max(1.0f, cfg_.rpm);
        --ammo_;
        ++shots;

        const float pitch_kick = cfg_.recoil_pitch * (0.85f + 0.30f * Random01());
        const float yaw_kick = cfg_.recoil_yaw * (Random01() * 2.0f - 1.0f);
        ch.pitch = std::clamp(ch.pitch + pitch_kick, -1.52f, 1.52f);
        ch.yaw += yaw_kick;
        recoil_pitch_ += pitch_kick;
        recoil_yaw_ += yaw_kick;
        view_kick_ = cfg_.view_kick;

        const Vec3 origin = ch.Eye();
        const Vec3 dir = ch.LookDirection();
        float best_t = cfg_.range;
        int hit_target = -1;
        for (std::size_t i = 0; i < targets.size(); ++i) {
            float t = 0.0f;
            if (RayAabb(origin, dir, targets[i], best_t, t)) {
                best_t = t;
                hit_target = static_cast<int>(i);
            }
        }
        for (const Aabb& c : colliders) {
            float t = 0.0f;
            if (RayAabb(origin, dir, c, best_t, t)) {
                best_t = t;
                hit_target = -1; // world geometry occludes the target
            }
        }
        if (hit_target >= 0) {
            ++hits;
            hitmarker_timer_ = cfg_.hitmarker_seconds;
        }
    }

    const float horiz_speed = std::sqrt(ch.vel.x * ch.vel.x + ch.vel.z * ch.vel.z);
    bob_intensity_ += (std::min(horiz_speed / 5.5f, 1.0f) - bob_intensity_) * 8.0f * dt;
    bob_phase_ += dt * (horiz_speed > 0.5f ? 9.0f : 2.0f);
}

float WeaponSystem::FovDegrees() const {
    return cfg_.hip_fov_deg + (cfg_.ads_fov_deg - cfg_.hip_fov_deg) * ads_alpha_;
}

Mat4 WeaponSystem::ViewModelMatrix() const {
    Vec3 offset = Vec3Lerp(cfg_.view_hip, cfg_.view_ads, ads_alpha_);
    const float bob = cfg_.bob_amount * bob_intensity_ * (1.0f - 0.85f * ads_alpha_);
    offset.x += std::sin(bob_phase_) * bob;
    offset.y += std::abs(std::cos(bob_phase_)) * bob * 0.6f;
    offset.z += view_kick_;
    offset.y += view_kick_ * 0.25f;

    float pitch = view_kick_ * 1.4f;
    if (reload_timer_ > 0.0f && cfg_.reload_seconds > 1e-4f) {
        const float p = 1.0f - reload_timer_ / cfg_.reload_seconds;
        const float dip = std::sin(p * 3.14159265f);
        offset.y -= 0.14f * dip;
        pitch -= 0.35f * dip;
    }

    const float s = cfg_.view_scale;
    // Point the muzzle along camera -Z with a slight hip yaw (straightens on ADS).
    const float yaw = 3.14159265f + cfg_.view_yaw_offset * (1.0f - ads_alpha_);
    const Mat4 orient = Mat4Multiply(Mat4RotationX(pitch), Mat4RotationY(yaw));
    return Mat4Multiply(Mat4Translation(offset),
                        Mat4Multiply(orient, Mat4Scale({s, s, s})));
}

} // namespace tl
