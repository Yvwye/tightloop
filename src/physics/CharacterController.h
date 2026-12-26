#pragma once

#include "core/Math.h"
#include "platform/Window.h"

#include <vector>

namespace tl {

struct Character {
    Vec3 pos{};      // feet center
    Vec3 prev_pos{}; // for render interpolation
    Vec3 vel{};
    float yaw = 0.0f;
    float pitch = 0.0f;
    bool grounded = false;

    static constexpr float kHalfWidth = 0.35f;
    static constexpr float kHeight = 1.8f;
    static constexpr float kEyeHeight = 1.62f;

    Vec3 Eye() const { return {pos.x, pos.y + kEyeHeight, pos.z}; }
    Vec3 RenderEye(float alpha) const {
        const float x = prev_pos.x + (pos.x - prev_pos.x) * alpha;
        const float y = prev_pos.y + (pos.y - prev_pos.y) * alpha;
        const float z = prev_pos.z + (pos.z - prev_pos.z) * alpha;
        return {x, y + kEyeHeight, z};
    }
    Vec3 LookDirection() const {
        const float cp = std::cos(pitch);
        return {std::sin(yaw) * cp, std::sin(pitch), -std::cos(yaw) * cp};
    }
};

void UpdateCharacter(Character& ch, const InputState& input, float dt,
                     const std::vector<Aabb>& colliders);

} // namespace tl
