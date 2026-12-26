#pragma once

#include "core/FrameArena.h"
#include "platform/Window.h"
#include "profile/Profiler.h"

namespace tl {

class Engine {
public:
    bool Run(bool bench_mode);

private:
    IWindow* window_ = nullptr;
    FrameArena frame_arena_{1u << 20};
    Profiler profiler_{};
};

} // namespace tl
