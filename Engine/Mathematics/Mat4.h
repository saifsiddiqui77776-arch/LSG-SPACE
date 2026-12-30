#pragma once
#include <array>
#include <cmath>

namespace lsg {
// Column-major 4x4 matrix (OpenGL layout).
struct Mat4 {
    std::array<float, 16> m{};
    static Mat4 identity() { Mat4 r; r.m[0] = r.m[5] = r.m[10] = r.m[15] = 1; return r; }
    static Mat4 perspective(float fovY, float aspect, float zn, float zf) {
        Mat4 r; const float f = 1.0f / std::tan(fovY / 2);
        r.m[0] = f / aspect; r.m[5] = f;
        r.m[10] = (zf + zn) / (zn - zf); r.m[11] = -1;
        r.m[14] = 2 * zf * zn / (zn - zf);
        return r;
    }
    static Mat4 rotationX(float a) {
        Mat4 r = identity();
        r.m[5] = std::cos(a); r.m[6] = std::sin(a); r.m[9] = -std::sin(a); r.m[10] = std::cos(a);
        return r;
    }
    static Mat4 rotationY(float a) {
        Mat4 r = identity();
        r.m[0] = std::cos(a); r.m[2] = -std::sin(a); r.m[8] = std::sin(a); r.m[10] = std::cos(a);
        return r;
    }
    Mat4 operator*(const Mat4& b) const {
        Mat4 r;
        for (int c = 0; c < 4; ++c)
            for (int row = 0; row < 4; ++row)
                for (int k = 0; k < 4; ++k) r.m[c * 4 + row] += m[k * 4 + row] * b.m[c * 4 + k];
        return r;
    }
};
}
