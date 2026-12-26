#pragma once

#include "core/FrameArena.h"
#include "gameplay/Greybox.h"
#include "gameplay/WeaponSystem.h"
#include "gameplay/ai/Sentinel.h"
#include "gameplay/items/Items.h"
#include "gameplay/meta/MetaState.h"
#include "gameplay/raid/RaidState.h"
#include "physics/CharacterController.h"
#include "platform/Window.h"
#include "profile/Profiler.h"
#include "render/Renderer.h"
#include "render/ViewModel.h"

#include <string>
#include <vector>

namespace tl {

class Engine {
public:
    bool Run(bool bench_mode);

private:
    void StartNewRaid();
    void SetMessage(const char* text, float seconds = 2.0f);
    void DrawHud(int view_w, int view_h);

    IWindow* window_ = nullptr;
    FrameArena frame_arena_{1u << 20};
    Profiler profiler_{};
    Renderer renderer_{};
    ViewModel view_model_{};
    GreyboxLevel level_{};
    Character character_{};
    MovementConfig move_cfg_{};
    WeaponConfig weapon_cfg_{};
    WeaponSystem weapon_{};

    ItemDatabase item_db_{};
    RaidConfig raid_cfg_{};
    MetaState meta_{};
    RaidState raid_{};
    SentinelSystem sentinels_{};

    std::vector<Instance> frame_instances_;
    std::vector<Aabb> sentry_hitboxes_;
    std::vector<Vec3> death_positions_;
    std::string profile_path_ = "save/profile.json";
    std::string hud_message_;
    float message_timer_ = 0.0f;
    unsigned rng_ = 0xA5A5A5A5u;
    int frame_no_ = 0;
    int interaction_index_ = -1;
    int shots_ = 0;
    int hits_ = 0;
    float elapsed_s_ = 0.0f;
    bool bench_mode_ = false;
    bool show_inventory_ = false;
};

} // namespace tl
