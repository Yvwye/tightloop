#pragma once

#include "render/Renderer.h"

#include <vector>

namespace tl {

struct GreyboxLevel {
    std::vector<Instance> instances;
    std::vector<Aabb> colliders;
};

GreyboxLevel BuildGreyboxLevel();

} // namespace tl
