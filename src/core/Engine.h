#pragma once

#include "core/FrameArena.h"
#include "gameplay/Greybox.h"
#include "gameplay/WeaponSystem.h"
#include "physics/CharacterController.h"
#include "platform/Window.h"
#include "profile/Profiler.h"
#include "render/Renderer.h"
#include "render/ViewModel.h"

namespace tl {

class Engine {
public:
    bool Run(bool bench_mode);

private:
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
    int shots_ = 0;
    int hits_ = 0;
};

} // namespace tl
