#include "render/Renderer.h"
#include "core/Log.h"

#include <cmath>
#include <cstring>

namespace tl {
namespace {

const char* kShadowVs = R"(
#version 330 core
layout(location = 0) in vec3 aPos;
layout(location = 2) in vec3 aInstMin;
layout(location = 3) in vec3 aInstSize;
uniform mat4 uLightVP;
void main() {
    vec3 world = aInstMin + aPos * aInstSize;
    gl_Position = uLightVP * vec4(world, 1.0);
}
)";

const char* kShadowFs = R"(
#version 330 core
void main() {}
)";

const char* kMainVs = R"(
#version 330 core
layout(location = 0) in vec3 aPos;
layout(location = 1) in vec3 aNormal;
layout(location = 2) in vec3 aInstMin;
layout(location = 3) in vec3 aInstSize;
layout(location = 4) in vec3 aInstColor;
uniform mat4 uViewProj;
uniform mat4 uLightVP;
out vec3 vNormal;
out vec3 vColor;
out vec4 vLightPos;
void main() {
    vec3 world = aInstMin + aPos * aInstSize;
    vNormal = aNormal;
    vColor = aInstColor;
    vLightPos = uLightVP * vec4(world, 1.0);
    gl_Position = uViewProj * vec4(world, 1.0);
}
)";

const char* kMainFs = R"(
#version 330 core
in vec3 vNormal;
in vec3 vColor;
in vec4 vLightPos;
uniform vec3 uLightDir;
uniform sampler2D uShadowMap;
out vec4 outColor;
float ShadowFactor() {
    vec3 proj = vLightPos.xyz / vLightPos.w * 0.5 + 0.5;
    if (proj.x < 0.0 || proj.x > 1.0 || proj.y < 0.0 || proj.y > 1.0 || proj.z > 1.0) {
        return 1.0;
    }
    float bias = 0.0025;
    float texel = 1.0 / 1024.0;
    float lit = 0.0;
    for (int y = -1; y <= 1; ++y) {
        for (int x = -1; x <= 1; ++x) {
            float depth = texture(uShadowMap, proj.xy + vec2(float(x), float(y)) * texel).r;
            lit += (proj.z - bias <= depth) ? 1.0 : 0.0;
        }
    }
    return lit / 9.0;
}
void main() {
    float ndl = max(dot(normalize(vNormal), normalize(uLightDir)), 0.0);
    float shadow = ShadowFactor();
    vec3 color = vColor * (0.28 + 0.85 * ndl * shadow);
    outColor = vec4(color, 1.0);
}
)";

GLuint CompileShader(GLenum type, const char* src) {
    GLuint shader = glCreateShader(type);
    glShaderSource(shader, 1, &src, nullptr);
    glCompileShader(shader);
    GLint ok = 0;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[1024];
        glGetShaderInfoLog(shader, sizeof(log), nullptr, log);
        Log::Error("Shader compile failed: %s", log);
        glDeleteShader(shader);
        return 0;
    }
    return shader;
}

GLuint LinkProgram(GLuint vs, GLuint fs) {
    GLuint program = glCreateProgram();
    glAttachShader(program, vs);
    glAttachShader(program, fs);
    glLinkProgram(program);
    GLint ok = 0;
    glGetProgramiv(program, GL_LINK_STATUS, &ok);
    glDeleteShader(vs);
    glDeleteShader(fs);
    if (!ok) {
        char log[1024];
        glGetProgramInfoLog(program, sizeof(log), nullptr, log);
        Log::Error("Program link failed: %s", log);
        glDeleteProgram(program);
        return 0;
    }
    return program;
}

void AppendInstance(std::vector<float>& out, const Instance& inst) {
    out.push_back(inst.aabb.min.x);
    out.push_back(inst.aabb.min.y);
    out.push_back(inst.aabb.min.z);
    out.push_back(inst.aabb.max.x - inst.aabb.min.x);
    out.push_back(inst.aabb.max.y - inst.aabb.min.y);
    out.push_back(inst.aabb.max.z - inst.aabb.min.z);
    out.push_back(inst.color.x);
    out.push_back(inst.color.y);
    out.push_back(inst.color.z);
}

} // namespace

bool Renderer::CompileShaders() {
    const GLuint s_vs = CompileShader(GL_VERTEX_SHADER, kShadowVs);
    const GLuint s_fs = CompileShader(GL_FRAGMENT_SHADER, kShadowFs);
    if (!s_vs || !s_fs) return false;
    shadow_program_ = LinkProgram(s_vs, s_fs);
    if (!shadow_program_) return false;
    u_shadow_light_vp_ = glGetUniformLocation(shadow_program_, "uLightVP");

    const GLuint m_vs = CompileShader(GL_VERTEX_SHADER, kMainVs);
    const GLuint m_fs = CompileShader(GL_FRAGMENT_SHADER, kMainFs);
    if (!m_vs || !m_fs) return false;
    main_program_ = LinkProgram(m_vs, m_fs);
    if (!main_program_) return false;
    u_view_proj_ = glGetUniformLocation(main_program_, "uViewProj");
    u_light_vp_ = glGetUniformLocation(main_program_, "uLightVP");
    u_light_dir_ = glGetUniformLocation(main_program_, "uLightDir");
    u_shadow_map_ = glGetUniformLocation(main_program_, "uShadowMap");
    return true;
}

void Renderer::BuildUnitCube() {
    struct Vertex { float x, y, z, nx, ny, nz; };
    // 6 faces, 4 vertices each, CCW winding when viewed from outside.
    static const Vertex verts[24] = {
        {-0.5f,-0.5f, 0.5f,  0, 0, 1}, { 0.5f,-0.5f, 0.5f,  0, 0, 1},
        { 0.5f, 0.5f, 0.5f,  0, 0, 1}, {-0.5f, 0.5f, 0.5f,  0, 0, 1},
        { 0.5f,-0.5f,-0.5f,  0, 0,-1}, {-0.5f,-0.5f,-0.5f,  0, 0,-1},
        {-0.5f, 0.5f,-0.5f,  0, 0,-1}, { 0.5f, 0.5f,-0.5f,  0, 0,-1},
        {-0.5f, 0.5f, 0.5f,  0, 1, 0}, { 0.5f, 0.5f, 0.5f,  0, 1, 0},
        { 0.5f, 0.5f,-0.5f,  0, 1, 0}, {-0.5f, 0.5f,-0.5f,  0, 1, 0},
        {-0.5f,-0.5f,-0.5f,  0,-1, 0}, { 0.5f,-0.5f,-0.5f,  0,-1, 0},
        { 0.5f,-0.5f, 0.5f,  0,-1, 0}, {-0.5f,-0.5f, 0.5f,  0,-1, 0},
        { 0.5f,-0.5f, 0.5f,  1, 0, 0}, { 0.5f,-0.5f,-0.5f,  1, 0, 0},
        { 0.5f, 0.5f,-0.5f,  1, 0, 0}, { 0.5f, 0.5f, 0.5f,  1, 0, 0},
        {-0.5f,-0.5f,-0.5f, -1, 0, 0}, {-0.5f,-0.5f, 0.5f, -1, 0, 0},
        {-0.5f, 0.5f, 0.5f, -1, 0, 0}, {-0.5f, 0.5f,-0.5f, -1, 0, 0},
    };
    static const GLuint indices[36] = {
        0,1,2, 0,2,3,  4,5,6, 4,6,7,
        8,9,10, 8,10,11, 12,13,14, 12,14,15,
        16,17,18, 16,18,19, 20,21,22, 20,22,23,
    };

    glGenVertexArrays(1, &cube_vao_);
    glBindVertexArray(cube_vao_);

    glGenBuffers(1, &cube_vbo_);
    glBindBuffer(GL_ARRAY_BUFFER, cube_vbo_);
    glBufferData(GL_ARRAY_BUFFER, sizeof(verts), verts, GL_STATIC_DRAW);

    glGenBuffers(1, &cube_ebo_);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, cube_ebo_);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, sizeof(indices), indices, GL_STATIC_DRAW);

    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), reinterpret_cast<const void*>(0));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), reinterpret_cast<const void*>(12));

    glGenBuffers(1, &instance_vbo_);
    glBindBuffer(GL_ARRAY_BUFFER, instance_vbo_);
    glBufferData(GL_ARRAY_BUFFER,
                 static_cast<GLsizeiptr>(kMaxInstances * kInstanceFloats) * sizeof(float),
                 nullptr, GL_DYNAMIC_DRAW);

    const GLsizei stride = kInstanceFloats * static_cast<GLsizei>(sizeof(float));
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2, 3, GL_FLOAT, GL_FALSE, stride, reinterpret_cast<const void*>(0));
    glVertexAttribDivisor(2, 1);
    glEnableVertexAttribArray(3);
    glVertexAttribPointer(3, 3, GL_FLOAT, GL_FALSE, stride, reinterpret_cast<const void*>(12));
    glVertexAttribDivisor(3, 1);
    glEnableVertexAttribArray(4);
    glVertexAttribPointer(4, 3, GL_FLOAT, GL_FALSE, stride, reinterpret_cast<const void*>(24));
    glVertexAttribDivisor(4, 1);

    glBindVertexArray(0);
}

void Renderer::BuildShadowTarget() {
    glGenTextures(1, &shadow_tex_);
    glBindTexture(GL_TEXTURE_2D, shadow_tex_);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT24, kShadowSize, kShadowSize, 0,
                 GL_DEPTH_COMPONENT, GL_UNSIGNED_INT, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

    glGenFramebuffers(1, &shadow_fbo_);
    glBindFramebuffer(GL_FRAMEBUFFER, shadow_fbo_);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, shadow_tex_, 0);
    glDrawBuffer(GL_NONE);
    glReadBuffer(GL_NONE);
    const GLenum status = glCheckFramebufferStatus(GL_FRAMEBUFFER);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    if (status != GL_FRAMEBUFFER_COMPLETE) {
        Log::Error("Shadow framebuffer incomplete: 0x%X", static_cast<unsigned>(status));
    }
}

bool Renderer::Init() {
    if (!CompileShaders()) return false;
    BuildUnitCube();
    BuildShadowTarget();
    instance_data_.reserve(static_cast<std::size_t>(kMaxInstances) * kInstanceFloats);
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_CULL_FACE);
    glCullFace(GL_BACK);
    Log::Info("Renderer initialized: instanced forward + 1024px shadow map");
    return true;
}

void Renderer::Shutdown() {
    if (shadow_fbo_) glDeleteFramebuffers(1, &shadow_fbo_);
    if (shadow_tex_) glDeleteTextures(1, &shadow_tex_);
    if (main_program_) glDeleteProgram(main_program_);
    if (shadow_program_) glDeleteProgram(shadow_program_);
    if (instance_vbo_) glDeleteBuffers(1, &instance_vbo_);
    if (cube_ebo_) glDeleteBuffers(1, &cube_ebo_);
    if (cube_vbo_) glDeleteBuffers(1, &cube_vbo_);
    if (cube_vao_) glDeleteVertexArrays(1, &cube_vao_);
}

void Renderer::ExtractFrustum(const Mat4& vp, FrustumPlane planes[6]) {
    const float rows[4][4] = {
        {vp.m[0], vp.m[4], vp.m[8],  vp.m[12]},
        {vp.m[1], vp.m[5], vp.m[9],  vp.m[13]},
        {vp.m[2], vp.m[6], vp.m[10], vp.m[14]},
        {vp.m[3], vp.m[7], vp.m[11], vp.m[15]},
    };
    for (int i = 0; i < 6; ++i) {
        const int row = i / 2;
        const float sign = (i % 2 == 0) ? 1.0f : -1.0f;
        FrustumPlane& p = planes[i];
        p.n = {rows[3][0] + sign * rows[row][0],
               rows[3][1] + sign * rows[row][1],
               rows[3][2] + sign * rows[row][2]};
        p.d = rows[3][3] + sign * rows[row][3];
        const float len = std::sqrt(p.n.x * p.n.x + p.n.y * p.n.y + p.n.z * p.n.z);
        if (len > 1e-8f) {
            p.n.x /= len; p.n.y /= len; p.n.z /= len;
            p.d /= len;
        }
    }
}

bool Renderer::AabbInFrustum(const FrustumPlane planes[6], const Aabb& box) {
    for (int i = 0; i < 6; ++i) {
        const FrustumPlane& p = planes[i];
        const Vec3 farthest{
            p.n.x >= 0.0f ? box.max.x : box.min.x,
            p.n.y >= 0.0f ? box.max.y : box.min.y,
            p.n.z >= 0.0f ? box.max.z : box.min.z,
        };
        if (Vec3Dot(p.n, farthest) + p.d < 0.0f) return false;
    }
    return true;
}

void Renderer::Render(const std::vector<Instance>& instances,
                      const Vec3& eye,
                      const Vec3& forward,
                      int view_w, int view_h,
                      float fov_y_rad,
                      RenderStats& stats) {
    stats = {};
    if (instances.empty()) return;

    const Vec3 to_light = Vec3Normalize({0.4f, 1.0f, 0.3f});
    const Vec3 center{eye.x, 0.0f, eye.z};
    const Vec3 light_eye = Vec3Add(center, Vec3Scale(to_light, 40.0f));
    const Mat4 light_view = Mat4LookAt(light_eye, center, {0.0f, 1.0f, 0.0f});
    const Mat4 light_proj = Mat4Ortho(-28.0f, 28.0f, -28.0f, 28.0f, 1.0f, 110.0f);
    const Mat4 light_vp = Mat4Multiply(light_proj, light_view);

    const float aspect = view_h > 0 ? static_cast<float>(view_w) / static_cast<float>(view_h) : 1.0f;
    const Mat4 proj = Mat4Perspective(fov_y_rad, aspect, 0.08f, 200.0f);
    const Vec3 look_at = Vec3Add(eye, forward);
    const Mat4 view = Mat4LookAt(eye, look_at, {0.0f, 1.0f, 0.0f});
    const Mat4 view_proj = Mat4Multiply(proj, view);

    instance_data_.clear();
    for (const Instance& inst : instances) AppendInstance(instance_data_, inst);
    glBindBuffer(GL_ARRAY_BUFFER, instance_vbo_);
    glBufferSubData(GL_ARRAY_BUFFER, 0,
                    static_cast<GLsizeiptr>(instance_data_.size() * sizeof(float)),
                    instance_data_.data());

    // Pass 1: shadow depth from all static instances (single draw call).
    glBindFramebuffer(GL_FRAMEBUFFER, shadow_fbo_);
    glViewport(0, 0, kShadowSize, kShadowSize);
    glClear(GL_DEPTH_BUFFER_BIT);
    glUseProgram(shadow_program_);
    glUniformMatrix4fv(u_shadow_light_vp_, 1, GL_FALSE, light_vp.m);
    glBindVertexArray(cube_vao_);
    glDrawElementsInstanced(GL_TRIANGLES, 36, GL_UNSIGNED_INT, nullptr,
                            static_cast<GLsizei>(instances.size()));

    // Frustum cull for the main pass.
    FrustumPlane planes[6];
    ExtractFrustum(view_proj, planes);
    instance_data_.clear();
    for (const Instance& inst : instances) {
        if (AabbInFrustum(planes, inst.aabb)) {
            AppendInstance(instance_data_, inst);
        } else {
            ++stats.culled;
        }
    }
    const int visible = static_cast<int>(instance_data_.size()) / kInstanceFloats;
    if (visible > 0) {
        glBufferSubData(GL_ARRAY_BUFFER, 0,
                        static_cast<GLsizeiptr>(instance_data_.size() * sizeof(float)),
                        instance_data_.data());
    }

    // Pass 2: lit forward pass with 3x3 PCF shadow sampling.
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glViewport(0, 0, view_w > 0 ? view_w : 1, view_h > 0 ? view_h : 1);
    glClearColor(0.06f, 0.07f, 0.09f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glUseProgram(main_program_);
    glUniformMatrix4fv(u_view_proj_, 1, GL_FALSE, view_proj.m);
    glUniformMatrix4fv(u_light_vp_, 1, GL_FALSE, light_vp.m);
    glUniform3fv(u_light_dir_, 1, &to_light.x);
    glUniform1i(u_shadow_map_, 0);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, shadow_tex_);
    if (visible > 0) {
        glDrawElementsInstanced(GL_TRIANGLES, 36, GL_UNSIGNED_INT, nullptr, visible);
    }

    stats.submitted = visible;
    stats.draw_calls = 2;
}

} // namespace tl
