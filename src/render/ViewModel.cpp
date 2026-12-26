#include "render/ViewModel.h"
#include "core/Log.h"

#include <cstdint>
#include <cstdio>
#include <fstream>
#include <vector>

namespace tl {
namespace {

const char* kWeaponVs = R"(
#version 330 core
layout(location = 0) in vec3 aPos;
layout(location = 1) in vec3 aNormal;
layout(location = 2) in vec3 aColor;
uniform mat4 uModel;
uniform mat4 uProj;
out vec3 vColor;
out vec3 vNormal;
void main() {
    vColor = aColor;
    vNormal = mat3(uModel) * aNormal;
    gl_Position = uProj * uModel * vec4(aPos, 1.0);
}
)";

const char* kWeaponFs = R"(
#version 330 core
in vec3 vColor;
in vec3 vNormal;
out vec4 outColor;
void main() {
    float ndl = max(dot(normalize(vNormal), normalize(vec3(0.35, 0.85, 0.40))), 0.0);
    outColor = vec4(vColor * (0.42 + 0.70 * ndl), 1.0);
}
)";

const char* kHudVs = R"(
#version 330 core
layout(location = 0) in vec2 aPos;
uniform vec2 uScale;
uniform vec2 uOffset;
uniform float uAspect;
uniform float uAngle;
void main() {
    vec2 p = vec2(aPos.x * uScale.x * uAspect, aPos.y * uScale.y);
    float c = cos(uAngle);
    float s = sin(uAngle);
    vec2 r = vec2(p.x * c - p.y * s, p.x * s + p.y * c);
    gl_Position = vec4(r.x / uAspect + uOffset.x, r.y + uOffset.y, 0.0, 1.0);
}
)";

const char* kHudFs = R"(
#version 330 core
uniform vec3 uColor;
out vec4 outColor;
void main() {
    outColor = vec4(uColor, 1.0);
}
)";

GLuint CompileShaderSrc(GLenum type, const char* src) {
    GLuint s = glCreateShader(type);
    glShaderSource(s, 1, &src, nullptr);
    glCompileShader(s);
    GLint ok = 0;
    glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[1024];
        glGetShaderInfoLog(s, sizeof(log), nullptr, log);
        Log::Error("Viewmodel shader compile failed: %s", log);
        glDeleteShader(s);
        return 0;
    }
    return s;
}

GLuint LinkProgramSrc(GLuint vs, GLuint fs) {
    GLuint p = glCreateProgram();
    glAttachShader(p, vs);
    glAttachShader(p, fs);
    glLinkProgram(p);
    GLint ok = 0;
    glGetProgramiv(p, GL_LINK_STATUS, &ok);
    glDeleteShader(vs);
    glDeleteShader(fs);
    if (!ok) {
        char log[1024];
        glGetProgramInfoLog(p, sizeof(log), nullptr, log);
        Log::Error("Viewmodel program link failed: %s", log);
        glDeleteProgram(p);
        return 0;
    }
    return p;
}

} // namespace

bool ViewModel::Compile() {
    GLuint wvs = CompileShaderSrc(GL_VERTEX_SHADER, kWeaponVs);
    GLuint wfs = CompileShaderSrc(GL_FRAGMENT_SHADER, kWeaponFs);
    if (!wvs || !wfs) return false;
    weapon_program_ = LinkProgramSrc(wvs, wfs);
    if (!weapon_program_) return false;
    u_model_ = glGetUniformLocation(weapon_program_, "uModel");
    u_proj_ = glGetUniformLocation(weapon_program_, "uProj");

    GLuint hvs = CompileShaderSrc(GL_VERTEX_SHADER, kHudVs);
    GLuint hfs = CompileShaderSrc(GL_FRAGMENT_SHADER, kHudFs);
    if (!hvs || !hfs) return false;
    hud_program_ = LinkProgramSrc(hvs, hfs);
    if (!hud_program_) return false;
    u_hud_scale_ = glGetUniformLocation(hud_program_, "uScale");
    u_hud_offset_ = glGetUniformLocation(hud_program_, "uOffset");
    u_hud_color_ = glGetUniformLocation(hud_program_, "uColor");
    u_hud_aspect_ = glGetUniformLocation(hud_program_, "uAspect");
    u_hud_angle_ = glGetUniformLocation(hud_program_, "uAngle");

    static const float quad[8] = {-0.5f, -0.5f, 0.5f, -0.5f, 0.5f, 0.5f, -0.5f, 0.5f};
    static const GLuint quad_idx[6] = {0, 1, 2, 0, 2, 3};
    glGenVertexArrays(1, &hud_vao_);
    glBindVertexArray(hud_vao_);
    glGenBuffers(1, &hud_vbo_);
    glBindBuffer(GL_ARRAY_BUFFER, hud_vbo_);
    glBufferData(GL_ARRAY_BUFFER, sizeof(quad), quad, GL_STATIC_DRAW);
    glGenBuffers(1, &hud_ebo_);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, hud_ebo_);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, sizeof(quad_idx), quad_idx, GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 8, nullptr);
    glBindVertexArray(0);
    return true;
}

bool ViewModel::Init() {
    if (!Compile()) return false;
    Log::Info("Viewmodel + HUD shaders initialized");
    return true;
}

bool ViewModel::LoadMesh(const char* path) {
    Log::Info("LoadMesh begin: %s", path);
    std::ifstream fp(path, std::ios::binary);
    if (!fp) {
        Log::Error("Cannot open mesh: %s", path);
        return false;
    }
    char magic[4] = {};
    std::uint32_t vcount = 0, icount = 0;
    fp.read(magic, 4);
    fp.read(reinterpret_cast<char*>(&vcount), 4);
    fp.read(reinterpret_cast<char*>(&icount), 4);
    if (!fp || magic[0] != 'T' || magic[1] != 'L' || magic[2] != 'M' || magic[3] != '1') {
        Log::Error("Invalid .tlm header: %s", path);
        return false;
    }

    std::vector<float> verts(static_cast<std::size_t>(vcount) * 9);
    std::vector<std::uint32_t> indices(icount);
    fp.read(reinterpret_cast<char*>(verts.data()),
            static_cast<std::streamsize>(verts.size() * sizeof(float)));
    fp.read(reinterpret_cast<char*>(indices.data()),
            static_cast<std::streamsize>(indices.size() * sizeof(std::uint32_t)));
    if (!fp) {
        Log::Error("Truncated .tlm file: %s", path);
        return false;
    }

    Log::Info("LoadMesh read ok: %u verts %u indices", vcount, icount);
    if (vao_) glDeleteVertexArrays(1, &vao_);
    if (vbo_) glDeleteBuffers(1, &vbo_);
    if (ebo_) glDeleteBuffers(1, &ebo_);

    glGenVertexArrays(1, &vao_);
    glBindVertexArray(vao_);
    glGenBuffers(1, &vbo_);
    glBindBuffer(GL_ARRAY_BUFFER, vbo_);
    glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(verts.size() * sizeof(float)),
                 verts.data(), GL_STATIC_DRAW);
    glGenBuffers(1, &ebo_);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, ebo_);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER,
                 static_cast<GLsizeiptr>(indices.size() * sizeof(std::uint32_t)),
                 indices.data(), GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 36, reinterpret_cast<const void*>(0));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 36, reinterpret_cast<const void*>(12));
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2, 3, GL_FLOAT, GL_FALSE, 36, reinterpret_cast<const void*>(24));
    glBindVertexArray(0);
    index_count_ = icount;
    Log::Info("Loaded mesh %s: %u verts, %u tris", path, vcount, icount / 3);
    return true;
}

void ViewModel::DrawRect(float x, float y, float w, float h, float angle,
                         const Vec3& color, int view_w, int view_h) const {
    const float vw = static_cast<float>(view_w > 0 ? view_w : 1);
    const float vh = static_cast<float>(view_h > 0 ? view_h : 1);
    const float sx = (2.0f * w) / vw;
    const float sy = (2.0f * h) / vh;
    const float ox = (2.0f * x + w) / vw - 1.0f;
    const float oy = 1.0f - (2.0f * y + h) / vh;
    glUniform2f(u_hud_scale_, sx, sy);
    glUniform2f(u_hud_offset_, ox, oy);
    glUniform1f(u_hud_aspect_, vw / vh);
    glUniform1f(u_hud_angle_, angle);
    glUniform3fv(u_hud_color_, 1, &color.x);
    glBindVertexArray(hud_vao_);
    glDrawElements(GL_TRIANGLES, 6, GL_UNSIGNED_INT, nullptr);
}

void ViewModel::Render(const Mat4& model, float ads_alpha, bool hitmarker,
                       int view_w, int view_h) {
    // Clear depth only so the viewmodel never clips into world geometry.
    glClear(GL_DEPTH_BUFFER_BIT);
    if (vao_ && index_count_) {
        const float aspect = view_h > 0 ? static_cast<float>(view_w) / static_cast<float>(view_h) : 1.0f;
        const Mat4 proj = Mat4Perspective(1.0472f, aspect, 0.01f, 8.0f); // 60 deg fixed
        glUseProgram(weapon_program_);
        glUniformMatrix4fv(u_model_, 1, GL_FALSE, model.m);
        glUniformMatrix4fv(u_proj_, 1, GL_FALSE, proj.m);
        glBindVertexArray(vao_);
        glDrawElements(GL_TRIANGLES, static_cast<GLsizei>(index_count_), GL_UNSIGNED_INT, nullptr);
    }

    glDisable(GL_DEPTH_TEST);
    glUseProgram(hud_program_);
    const float cx = static_cast<float>(view_w > 0 ? view_w : 1) * 0.5f;
    const float cy = static_cast<float>(view_h > 0 ? view_h : 1) * 0.5f;
    const float gap = 4.0f + 2.0f * ads_alpha;
    const float len = 6.0f;
    const float thick = 2.0f;
    const Vec3 cross_color{0.85f, 0.90f, 0.95f};
    if (ads_alpha < 0.85f) {
        DrawRect(cx - gap - len, cy - thick * 0.5f, len, thick, 0.0f, cross_color, view_w, view_h);
        DrawRect(cx + gap, cy - thick * 0.5f, len, thick, 0.0f, cross_color, view_w, view_h);
        DrawRect(cx - thick * 0.5f, cy - gap - len, thick, len, 0.0f, cross_color, view_w, view_h);
        DrawRect(cx - thick * 0.5f, cy + gap, thick, len, 0.0f, cross_color, view_w, view_h);
    }
    if (hitmarker) {
        const Vec3 hit_color{1.0f, 0.35f, 0.25f};
        const float hd = 7.0f;
        const float hl = 10.0f;
        const float a = 0.785398f;
        DrawRect(cx - hd - hl * 0.5f, cy - hd - thick * 0.5f, hl, thick, a, hit_color, view_w, view_h);
        DrawRect(cx + hd - hl * 0.5f, cy + hd - thick * 0.5f, hl, thick, a, hit_color, view_w, view_h);
        DrawRect(cx + hd - hl * 0.5f, cy - hd - thick * 0.5f, hl, thick, -a, hit_color, view_w, view_h);
        DrawRect(cx - hd - hl * 0.5f, cy + hd - thick * 0.5f, hl, thick, -a, hit_color, view_w, view_h);
    }
    glEnable(GL_DEPTH_TEST);
}

void ViewModel::Shutdown() {
    if (hud_vbo_) glDeleteBuffers(1, &hud_vbo_);
    if (hud_ebo_) glDeleteBuffers(1, &hud_ebo_);
    if (hud_vao_) glDeleteVertexArrays(1, &hud_vao_);
    if (weapon_program_) glDeleteProgram(weapon_program_);
    if (hud_program_) glDeleteProgram(hud_program_);
    if (vao_) glDeleteVertexArrays(1, &vao_);
    if (vbo_) glDeleteBuffers(1, &vbo_);
    if (ebo_) glDeleteBuffers(1, &ebo_);
}

} // namespace tl
