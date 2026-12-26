#pragma once

#include "core/Math.h"
#include "physics/CharacterController.h"
#include "platform/Window.h"

#include <string>
#include <vector>

namespace tl {

struct WeaponConfig {
    std::string name = "AAC Honey Badger";
    float rpm = 700.0f;
    int magazine = 30;
    float reload_seconds = 1.8f;
    float damage = 35.0f;
    float range = 120.0f;
    float hip_fov_deg = 70.0f;
    float ads_fov_deg = 50.0f;
    float ads_time = 0.18f;
    float recoil_pitch = 0.011f;
    float recoil_yaw = 0.0035f;
    float recoil_recovery = 9.0f;
    float view_kick = 0.030f;
    Vec3 view_hip{0.20f, -0.18f, -0.45f};
    Vec3 view_ads{0.0f, -0.095f, -0.34f};
    float view_scale = 1.0f;
    float view_yaw_offset = 0.22f;
    float hitmarker_seconds = 0.12f;
    float bob_amount = 0.012f;
};

bool LoadWeaponConfig(const char* path, WeaponConfig& cfg);

class WeaponSystem {
public:
    void Init(const WeaponConfig& cfg);
    void Update(float dt, const InputState& input, Character& ch,
                const std::vector<Aabb>& colliders, const std::vector<Aabb>& targets,
                int& shots, int& hits);

    Mat4 ViewModelMatrix() const;
    float AdsAlpha() const { return ads_alpha_; }
    float FovDegrees() const;
    bool ShowHitmarker() const { return hitmarker_timer_ > 0.0f; }
    int Ammo() const { return ammo_; }
    int Magazine() const { return cfg_.magazine; }
    bool Reloading() const { return reload_timer_ > 0.0f; }
    const std::string& Name() const { return cfg_.name; }

private:
    static bool RayAabb(const Vec3& origin, const Vec3& dir,
                        const Aabb& box, float max_t, float& hit_t);
    float Random01();

    WeaponConfig cfg_{};
    int ammo_ = 0;
    float fire_cooldown_ = 0.0f;
    float reload_timer_ = 0.0f;
    float ads_alpha_ = 0.0f;
    float hitmarker_timer_ = 0.0f;
    float recoil_pitch_ = 0.0f;
    float recoil_yaw_ = 0.0f;
    float view_kick_ = 0.0f;
    float bob_phase_ = 0.0f;
    float bob_intensity_ = 0.0f;
    unsigned rng_ = 0x9E3779B9u;
};

} // namespace tl
