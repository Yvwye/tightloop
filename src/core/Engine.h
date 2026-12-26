#pragma once

#include "core/FrameArena.h"
#include "gameplay/Greybox.h"
#include "physics/CharacterController.h"
#include "platform/Window.h"
#include "profile/Profiler.h"
#include "render/Renderer.h"

namespace tl {

class Engine {
public:
    bool Run(bool bench_mode);

private:
    IWindow* window_ = nullptr;
    FrameArena frame_arena_{1u << 20};
    Profiler profiler_{};
    Renderer renderer_{};
    GreyboxLevel level_{};
    Character character_{};
};

} // namespace tl
