#include "physics/CharacterController.h"
#include "core/Json.h"
#include "core/Log.h"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <iterator>
#include <string>

namespace tl {
namespace {

constexpr int kKeyW = 0x57;
constexpr int kKeyA = 0x41;
constexpr int kKeyS = 0x53;
constexpr int kKeyD = 0x44;
constexpr int kKeySpace = 0x20;
constexpr int kKeyShift = 0x10;
constexpr float kMaxSubstep = 0.2f;

Aabb CharacterBox(const Character& ch) {
    return {{ch.pos.x - Character::kHalfWidth, ch.pos.y, ch.pos.z - Character::kHalfWidth},
            {ch.pos.x + Character::kHalfWidth, ch.pos.y + Character::kHeight,
             ch.pos.z + Character::kHalfWidth}};
}

void MoveAxis(Character& ch, int axis, float delta,
              const std::vector<Aabb>& colliders, bool& grounded) {
    if (delta == 0.0f) return;
    if (axis == 0) ch.pos.x += delta;
    else if (axis == 1) ch.pos.y += delta;
    else ch.pos.z += delta;

    Aabb box = CharacterBox(ch);
    for (const Aabb& c : colliders) {
        if (!AabbOverlaps(box, c)) continue;
        if (axis == 0) {
            ch.pos.x = (delta > 0.0f) ? (c.min.x - Character::kHalfWidth)
                                      : (c.max.x + Character::kHalfWidth);
            ch.vel.x = 0.0f;
        } else if (axis == 1) {
            if (delta > 0.0f) {
                ch.pos.y = c.min.y - Character::kHeight;
                ch.vel.y = 0.0f;
            } else {
                ch.pos.y = c.max.y;
                ch.vel.y = 0.0f;
                grounded = true;
            }
        } else {
            ch.pos.z = (delta > 0.0f) ? (c.min.z - Character::kHalfWidth)
                                      : (c.max.z + Character::kHalfWidth);
            ch.vel.z = 0.0f;
        }
        box = CharacterBox(ch);
    }
}

} // namespace

bool LoadMovementConfig(const char* path, MovementConfig& cfg) {
    std::ifstream fp(path);
    if (!fp) {
        Log::Warn("Cannot open movement config %s, using defaults", path);
        return false;
    }
    const std::string text((std::istreambuf_iterator<char>(fp)), std::istreambuf_iterator<char>());
    Json json;
    if (!json.Parse(text)) {
        Log::Error("Invalid movement config JSON: %s", path);
        return false;
    }
    cfg.walk_speed = static_cast<float>(json.Number("walk_speed", cfg.walk_speed));
    cfg.sprint_speed = static_cast<float>(json.Number("sprint_speed", cfg.sprint_speed));
    cfg.ads_speed = static_cast<float>(json.Number("ads_speed", cfg.ads_speed));
    cfg.ground_accel = static_cast<float>(json.Number("ground_accel", cfg.ground_accel));
    cfg.ground_friction = static_cast<float>(json.Number("ground_friction", cfg.ground_friction));
    cfg.air_accel = static_cast<float>(json.Number("air_accel", cfg.air_accel));
    cfg.gravity = static_cast<float>(json.Number("gravity", cfg.gravity));
    cfg.jump_speed = static_cast<float>(json.Number("jump_speed", cfg.jump_speed));
    cfg.mouse_sensitivity = static_cast<float>(json.Number("mouse_sensitivity", cfg.mouse_sensitivity));
    cfg.ads_mouse_multiplier = static_cast<float>(json.Number("ads_mouse_multiplier", cfg.ads_mouse_multiplier));
    cfg.max_pitch = static_cast<float>(json.Number("max_pitch", cfg.max_pitch));
    cfg.eye_height = static_cast<float>(json.Number("eye_height", cfg.eye_height));
    return true;
}

void UpdateCharacter(Character& ch, const InputState& input, float dt,
                     const std::vector<Aabb>& colliders, const MovementConfig& cfg,
                     float sensitivity_scale, bool ads) {
    ch.prev_pos = ch.pos;
    ch.eye_height = cfg.eye_height;

    const float sens = cfg.mouse_sensitivity * sensitivity_scale;
    ch.yaw += static_cast<float>(input.mouse_dx) * sens;
    ch.pitch -= static_cast<float>(input.mouse_dy) * sens;
    ch.pitch = std::clamp(ch.pitch, -cfg.max_pitch, cfg.max_pitch);

    const float fwd_x = std::sin(ch.yaw);
    const float fwd_z = -std::cos(ch.yaw);
    const float right_x = std::cos(ch.yaw);
    const float right_z = std::sin(ch.yaw);

    float wish_x = 0.0f;
    float wish_z = 0.0f;
    if (input.keys[kKeyW]) { wish_x += fwd_x; wish_z += fwd_z; }
    if (input.keys[kKeyS]) { wish_x -= fwd_x; wish_z -= fwd_z; }
    if (input.keys[kKeyD]) { wish_x += right_x; wish_z += right_z; }
    if (input.keys[kKeyA]) { wish_x -= right_x; wish_z -= right_z; }
    const float wish_len = std::sqrt(wish_x * wish_x + wish_z * wish_z);
    if (wish_len > 1e-5f) {
        wish_x /= wish_len;
        wish_z /= wish_len;
    }

    const float target_speed = ads ? cfg.ads_speed
                                   : (input.keys[kKeyShift] ? cfg.sprint_speed : cfg.walk_speed);
    const float accel = ch.grounded ? cfg.ground_accel : cfg.air_accel;

    if (ch.grounded) {
        const float speed = std::sqrt(ch.vel.x * ch.vel.x + ch.vel.z * ch.vel.z);
        if (speed > 1e-5f) {
            const float drop = std::min(speed, cfg.ground_friction * dt);
            const float scale = (speed - drop) / speed;
            ch.vel.x *= scale;
            ch.vel.z *= scale;
        }
    }

    ch.vel.x += wish_x * accel * dt;
    ch.vel.z += wish_z * accel * dt;
    const float horiz = std::sqrt(ch.vel.x * ch.vel.x + ch.vel.z * ch.vel.z);
    if (horiz > target_speed && ch.grounded) {
        const float scale = target_speed / horiz;
        ch.vel.x *= scale;
        ch.vel.z *= scale;
    }

    if (input.key_pressed[kKeySpace] && ch.grounded) {
        ch.vel.y = cfg.jump_speed;
        ch.grounded = false;
    }
    ch.vel.y -= cfg.gravity * dt;

    const float dx = ch.vel.x * dt;
    const float dy = ch.vel.y * dt;
    const float dz = ch.vel.z * dt;
    const float max_delta = std::max({std::abs(dx), std::abs(dy), std::abs(dz)});
    const int steps = std::max(1, static_cast<int>(std::ceil(max_delta / kMaxSubstep)));

    ch.grounded = false;
    for (int s = 0; s < steps; ++s) {
        MoveAxis(ch, 0, dx / static_cast<float>(steps), colliders, ch.grounded);
        MoveAxis(ch, 2, dz / static_cast<float>(steps), colliders, ch.grounded);
        MoveAxis(ch, 1, dy / static_cast<float>(steps), colliders, ch.grounded);
    }
}

} // namespace tl
