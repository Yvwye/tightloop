#include "gameplay/Greybox.h"

namespace tl {
namespace {

void AddBox(GreyboxLevel& level, const Vec3& min, const Vec3& max,
            const Vec3& color, bool solid) {
    const Aabb box{min, max};
    level.instances.push_back({box, color});
    if (solid) level.colliders.push_back(box);
}

} // namespace

GreyboxLevel BuildGreyboxLevel() {
    GreyboxLevel level;
    level.instances.reserve(1100);
    level.colliders.reserve(180);

    const Vec3 floor_col{0.30f, 0.32f, 0.35f};
    const Vec3 wall_col{0.42f, 0.44f, 0.48f};
    const Vec3 cover_col{0.62f, 0.48f, 0.32f};

    // Floor and perimeter walls.
    AddBox(level, {-40.0f, -1.0f, -40.0f}, {40.0f, 0.0f, 40.0f}, floor_col, true);
    AddBox(level, {-41.0f, 0.0f, -40.0f}, {-40.0f, 8.0f, 40.0f}, wall_col, true);
    AddBox(level, { 40.0f, 0.0f, -40.0f}, { 41.0f, 8.0f, 40.0f}, wall_col, true);
    AddBox(level, {-40.0f, 0.0f, -41.0f}, { 40.0f, 8.0f, -40.0f}, wall_col, true);
    AddBox(level, {-40.0f, 0.0f,  40.0f}, { 40.0f, 8.0f,  41.0f}, wall_col, true);

    // A few cover blocks near the spawn area for collision testing.
    AddBox(level, {-12.0f, 0.0f, -3.0f}, {-10.0f, 1.6f, -1.0f}, cover_col, true);
    AddBox(level, {-12.0f, 0.0f,  2.0f}, {-10.0f, 1.6f,  4.0f}, cover_col, true);
    AddBox(level, { -6.0f, 0.0f, -0.8f}, { -4.0f, 2.2f,  0.8f}, cover_col, true);
    AddBox(level, {  0.0f, 0.0f, -5.0f}, {  2.0f, 1.4f, -3.0f}, cover_col, true);
    AddBox(level, {  0.0f, 0.0f,  3.0f}, {  2.0f, 1.4f,  5.0f}, cover_col, true);

    // Shooting targets (also tracked separately for hit detection).
    const Vec3 target_col{0.78f, 0.22f, 0.20f};
    const Vec3 target_min[3] = {{-4.1f, 0.6f, -6.4f}, {-4.1f, 1.0f, -0.4f}, {4.9f, 0.8f, -0.4f}};
    const Vec3 target_max[3] = {{-3.9f, 1.8f, -5.6f}, {-3.9f, 2.2f,  0.4f}, {5.1f, 2.0f,  0.4f}};
    for (int i = 0; i < 3; ++i) {
        AddBox(level, target_min[i], target_max[i], target_col, false);
        level.targets.push_back({target_min[i], target_max[i]});
    }

    // 10 x 10 x 10 = 1000 static boxes for instancing / frustum culling benchmark.
    const Vec3 palette[3] = {
        {0.48f, 0.56f, 0.62f},
        {0.58f, 0.50f, 0.44f},
        {0.46f, 0.58f, 0.48f},
    };
    for (int ix = 0; ix < 10; ++ix) {
        for (int iy = 0; iy < 10; ++iy) {
            for (int iz = 0; iz < 10; ++iz) {
                const float cx = 8.0f + static_cast<float>(ix) * 2.2f;
                const float cy = 0.45f + static_cast<float>(iy) * 2.2f;
                const float cz = -11.0f + static_cast<float>(iz) * 2.2f;
                const Vec3 min{cx - 0.4f, cy - 0.4f, cz - 0.4f};
                const Vec3 max{cx + 0.4f, cy + 0.4f, cz + 0.4f};
                const bool solid = (iy == 0);
                AddBox(level, min, max, palette[(ix + iy + iz) % 3], solid);
            }
        }
    }
    return level;
}

} // namespace tl
