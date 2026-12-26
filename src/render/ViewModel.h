#pragma once

#include "core/Math.h"
#include "platform/Gl.h"

#include <cstddef>

namespace tl {

class ViewModel {
public:
    bool Init();
    void Shutdown();
    bool LoadMesh(const char* path);
    bool Valid() const { return vao_ != 0; }

    // Renders after the main pass: clears depth, draws first-person weapon, then 2D HUD.
    void Render(const Mat4& model, float ads_alpha, bool hitmarker,
                int view_w, int view_h);

private:
    bool Compile();
    void DrawRect(float x, float y, float w, float h, float angle,
                  const Vec3& color, int view_w, int view_h) const;

    GLuint vao_ = 0;
    GLuint vbo_ = 0;
    GLuint ebo_ = 0;
    GLuint index_count_ = 0;

    GLuint weapon_program_ = 0;
    GLint u_model_ = -1;
    GLint u_proj_ = -1;

    GLuint hud_program_ = 0;
    GLint u_hud_scale_ = -1;
    GLint u_hud_offset_ = -1;
    GLint u_hud_color_ = -1;
    GLuint hud_vao_ = 0;
    GLuint hud_vbo_ = 0;
    GLuint hud_ebo_ = 0;
    GLint u_hud_aspect_ = -1;
    GLint u_hud_angle_ = -1;
};

} // namespace tl
