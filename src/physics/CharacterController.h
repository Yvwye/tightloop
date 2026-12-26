#pragma once

#include "core/Math.h"
#include "platform/Window.h"

#include <vector>

namespace tl {

struct MovementConfig {
    float walk_speed = 5.5f;
    float sprint_speed = 8.0f;
    float ads_speed = 2.8f;
    float ground_accel = 60.0f;
    float ground_friction = 12.0f;
    float air_accel = 14.0f;
    float gravity = 22.0f;
    float jump_speed = 7.5f;
    float mouse_sensitivity = 0.0022f;
    float ads_mouse_multiplier = 0.55f;
    float max_pitch = 1.48f;
    float eye_height = 1.62f;
};

bool LoadMovementConfig(const char* path, MovementConfig& cfg);

struct Character {
    Vec3 pos{};      // feet center
    Vec3 prev_pos{}; // for render interpolation
    Vec3 vel{};
    float yaw = 0.0f;
    float pitch = 0.0f;
    bool grounded = false;
    float eye_height = 1.62f;

    static constexpr float kHalfWidth = 0.35f;
    static constexpr float kHeight = 1.8f;

    Vec3 Eye() const { return {pos.x, pos.y + eye_height, pos.z}; }
    Vec3 RenderEye(float alpha) const {
        const float x = prev_pos.x + (pos.x - prev_pos.x) * alpha;
        const float y = prev_pos.y + (pos.y - prev_pos.y) * alpha;
        const float z = prev_pos.z + (pos.z - prev_pos.z) * alpha;
        return {x, y + eye_height, z};
    }
    Vec3 LookDirection() const {
        const float cp = std::cos(pitch);
        return {std::sin(yaw) * cp, std::sin(pitch), -std::cos(yaw) * cp};
    }
};

void UpdateCharacter(Character& ch, const InputState& input, float dt,
                     const std::vector<Aabb>& colliders, const MovementConfig& cfg,
                     float sensitivity_scale = 1.0f, bool ads = false);

} // namespace tl
