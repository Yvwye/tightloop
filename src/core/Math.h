#pragma once

#include <algorithm>
#include <cmath>

namespace tl {

struct Vec3 {
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
};

inline Vec3 Vec3Add(const Vec3& a, const Vec3& b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
inline Vec3 Vec3Sub(const Vec3& a, const Vec3& b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
inline Vec3 Vec3Scale(const Vec3& a, float s) { return {a.x * s, a.y * s, a.z * s}; }
inline float Vec3Dot(const Vec3& a, const Vec3& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }

inline Vec3 Vec3Cross(const Vec3& a, const Vec3& b) {
    return {a.y * b.z - a.z * b.y,
            a.z * b.x - a.x * b.z,
            a.x * b.y - a.y * b.x};
}

inline Vec3 Vec3Normalize(const Vec3& v) {
    const float len = std::sqrt(Vec3Dot(v, v));
    if (len <= 1e-8f) return {0.0f, 0.0f, 0.0f};
    return Vec3Scale(v, 1.0f / len);
}

// Column-major 4x4, matching OpenGL uniform layout.
struct Mat4 {
    float m[16] = {1.0f, 0.0f, 0.0f, 0.0f,
                   0.0f, 1.0f, 0.0f, 0.0f,
                   0.0f, 0.0f, 1.0f, 0.0f,
                   0.0f, 0.0f, 0.0f, 1.0f};
};

inline Mat4 Mat4Multiply(const Mat4& a, const Mat4& b) {
    Mat4 out{};
    for (int col = 0; col < 4; ++col) {
        for (int row = 0; row < 4; ++row) {
            float sum = 0.0f;
            for (int k = 0; k < 4; ++k) {
                sum += a.m[k * 4 + row] * b.m[col * 4 + k];
            }
            out.m[col * 4 + row] = sum;
        }
    }
    return out;
}

inline Mat4 Mat4Perspective(float fov_y_rad, float aspect, float near_z, float far_z) {
    Mat4 out{};
    const float f = 1.0f / std::tan(fov_y_rad * 0.5f);
    const float nf = 1.0f / (near_z - far_z);
    out.m[0] = f / aspect;
    out.m[5] = f;
    out.m[10] = (far_z + near_z) * nf;
    out.m[11] = -1.0f;
    out.m[14] = 2.0f * far_z * near_z * nf;
    return out;
}

inline Mat4 Mat4Ortho(float l, float r, float b, float t, float n, float f) {
    Mat4 out{};
    out.m[0] = 2.0f / (r - l);
    out.m[5] = 2.0f / (t - b);
    out.m[10] = -2.0f / (f - n);
    out.m[12] = -(r + l) / (r - l);
    out.m[13] = -(t + b) / (t - b);
    out.m[14] = -(f + n) / (f - n);
    out.m[15] = 1.0f;
    return out;
}

inline Mat4 Mat4LookAt(const Vec3& eye, const Vec3& target, const Vec3& up) {
    const Vec3 z = Vec3Normalize(Vec3Sub(eye, target));
    const Vec3 x = Vec3Normalize(Vec3Cross(up, z));
    const Vec3 y = Vec3Cross(z, x);
    Mat4 out{};
    out.m[0] = x.x; out.m[1] = y.x; out.m[2] = z.x; out.m[3] = 0.0f;
    out.m[4] = x.y; out.m[5] = y.y; out.m[6] = z.y; out.m[7] = 0.0f;
    out.m[8] = x.z; out.m[9] = y.z; out.m[10] = z.z; out.m[11] = 0.0f;
    out.m[12] = -Vec3Dot(x, eye);
    out.m[13] = -Vec3Dot(y, eye);
    out.m[14] = -Vec3Dot(z, eye);
    out.m[15] = 1.0f;
    return out;
}

inline Mat4 Mat4Translation(const Vec3& t) {
    Mat4 out{};
    out.m[12] = t.x; out.m[13] = t.y; out.m[14] = t.z;
    return out;
}

inline Mat4 Mat4Scale(const Vec3& s) {
    Mat4 out{};
    out.m[0] = s.x; out.m[5] = s.y; out.m[10] = s.z;
    return out;
}

inline Mat4 Mat4RotationY(float rad) {
    Mat4 out{};
    const float c = std::cos(rad), s = std::sin(rad);
    out.m[0] = c; out.m[2] = -s;
    out.m[8] = s; out.m[10] = c;
    return out;
}

inline Mat4 Mat4RotationX(float rad) {
    Mat4 out{};
    const float c = std::cos(rad), s = std::sin(rad);
    out.m[5] = c; out.m[6] = s;
    out.m[9] = -s; out.m[10] = c;
    return out;
}

inline Mat4 Mat4RotationZ(float rad) {
    Mat4 out{};
    const float c = std::cos(rad), s = std::sin(rad);
    out.m[0] = c; out.m[1] = s;
    out.m[4] = -s; out.m[5] = c;
    return out;
}

inline Vec3 Vec3Lerp(const Vec3& a, const Vec3& b, float t) {
    return {a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.z + (b.z - a.z) * t};
}

struct Aabb {
    Vec3 min{};
    Vec3 max{};
};

inline bool AabbOverlaps(const Aabb& a, const Aabb& b) {
    return a.min.x < b.max.x && a.max.x > b.min.x &&
           a.min.y < b.max.y && a.max.y > b.min.y &&
           a.min.z < b.max.z && a.max.z > b.min.z;
}

// Slab ray-AABB intersection. Returns nearest entry t in [0, max_t].
inline bool RayAabb(const Vec3& origin, const Vec3& dir,
                    const Aabb& box, float max_t, float& hit_t) {
    float tmin = 0.0f;
    float tmax = max_t;
    const float o[3] = {origin.x, origin.y, origin.z};
    const float d[3] = {dir.x, dir.y, dir.z};
    const float mn[3] = {box.min.x, box.min.y, box.min.z};
    const float mx[3] = {box.max.x, box.max.y, box.max.z};
    for (int i = 0; i < 3; ++i) {
        if (std::abs(d[i]) < 1e-8f) {
            if (o[i] < mn[i] || o[i] > mx[i]) return false;
        } else {
            float t1 = (mn[i] - o[i]) / d[i];
            float t2 = (mx[i] - o[i]) / d[i];
            if (t1 > t2) std::swap(t1, t2);
            tmin = std::max(tmin, t1);
            tmax = std::min(tmax, t2);
            if (tmin > tmax) return false;
        }
    }
    hit_t = tmin;
    return true;
}

} // namespace tl
