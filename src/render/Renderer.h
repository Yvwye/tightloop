#pragma once

#include "core/Math.h"
#include "platform/Gl.h"

#include <vector>

namespace tl {

struct Instance {
    Aabb aabb{};
    Vec3 color{};
};

struct FrustumPlane {
    Vec3 n{};
    float d = 0.0f;
};

struct RenderStats {
    int submitted = 0;
    int culled = 0;
    int draw_calls = 0;
};

class Renderer {
public:
    bool Init();
    void Shutdown();
    void Render(const std::vector<Instance>& instances,
                const Vec3& eye,
                const Vec3& forward,
                int view_w, int view_h,
                float fov_y_rad,
                RenderStats& stats);

private:
    bool CompileShaders();
    void BuildUnitCube();
    void BuildShadowTarget();
    static void ExtractFrustum(const Mat4& view_proj, FrustumPlane planes[6]);
    static bool AabbInFrustum(const FrustumPlane planes[6], const Aabb& box);

    GLuint cube_vao_ = 0;
    GLuint cube_vbo_ = 0;
    GLuint cube_ebo_ = 0;
    GLuint instance_vbo_ = 0;

    GLuint main_program_ = 0;
    GLuint shadow_program_ = 0;
    GLint u_view_proj_ = -1;
    GLint u_light_vp_ = -1;
    GLint u_light_dir_ = -1;
    GLint u_shadow_map_ = -1;
    GLint u_shadow_light_vp_ = -1;

    GLuint shadow_fbo_ = 0;
    GLuint shadow_tex_ = 0;

    std::vector<float> instance_data_;
    static constexpr int kMaxInstances = 4096;
    static constexpr int kShadowSize = 1024;
    static constexpr int kInstanceFloats = 9; // min(3) + size(3) + color(3)
};

} // namespace tl
