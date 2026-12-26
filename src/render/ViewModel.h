#pragma once

#include "core/Math.h"
#include "platform/Gl.h"

#include <cstddef>
#include <vector>

namespace tl {

class ViewModel {
public:
    bool Init();
    void Shutdown();
    bool LoadMesh(const char* path);
    bool Valid() const { return vao_ != 0; }

    // Call before DrawText: resets the batched HUD text for this frame.
    void BeginHud(int view_w, int view_h);
    void DrawText(float x, float y, float pixel_height, const char* text,
                  const Vec3& color);
    void DrawBar(float x, float y, float w, float h, float ratio,
                 const Vec3& fill, const Vec3& bg, int view_w, int view_h);
    void DrawRect(float x, float y, float w, float h, float angle,
                  const Vec3& color, int view_w, int view_h) const;

    // Renders after the main pass: clears depth, draws first-person weapon,
    // then 2D crosshair, hitmarker and the batched text.
    void Render(const Mat4& model, float ads_alpha, bool hitmarker,
                int view_w, int view_h);

private:
    bool Compile();
    void BuildFontTexture();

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

    GLuint text_program_ = 0;
    GLint u_text_view_ = -1;
    GLint u_text_tex_ = -1;
    GLuint font_tex_ = 0;
    GLuint text_vao_ = 0;
    GLuint text_vbo_ = 0;
    std::vector<float> text_verts_;
};

} // namespace tl
