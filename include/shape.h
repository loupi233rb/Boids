#pragma once

#include <glm/glm.hpp>
#include <cmath>

// Orthographic projection of two hinged wings. Phase and frequency vary by
// instance so neighboring birds do not flap in unison.
inline glm::vec2 wingProjection(size_t index, double seconds, float bank) {
    constexpr double tau = 6.283185307179586;
    const double frequency = 1.55 + 0.07 * (index % 7);
    const float flap = 0.16f + 0.27f * float(std::sin(seconds * tau * frequency + index * 2.39996));
    return {std::cos(flap + bank), std::cos(flap - bank)};
}

// 第三分量标记活动翼面（0 为躯干，1 为翼面）。俯视剪影，局部 +X 朝前。双翼与躯干共用翼根边，尾羽在中线收成浅 V。
inline constexpr float bird_shape[] = {
     1.00f,  0.00f, 0.0f,  // 0 喙
     0.72f,  0.13f, 0.0f,
     0.38f,  0.19f, 0.0f,  // 2 左翼根
    -0.22f,  0.19f, 0.0f,
    -0.58f,  0.10f, 0.0f,
    -1.00f,  0.32f, 0.0f,
    -0.80f,  0.00f, 0.0f,  // 6 尾叉
    -1.00f, -0.32f, 0.0f,
    -0.58f, -0.10f, 0.0f,
    -0.22f, -0.19f, 0.0f,
     0.38f, -0.19f, 0.0f,  // 10 右翼根
     0.72f, -0.13f, 0.0f,

     0.09f,  0.62f, 1.0f,  // 12 左翼
    -0.50f,  0.99f, 1.0f,
    -0.19f,  0.53f, 1.0f,
     0.09f, -0.62f, 1.0f,  // 15 右翼
    -0.50f, -0.99f, 1.0f,
    -0.19f, -0.53f, 1.0f
};

inline constexpr unsigned int bird_shape_indices[] = {
    0, 1, 11,   1, 2, 10,   1, 10, 11,
    2, 3, 9,    2, 9, 10,
    3, 4, 8,    3, 8, 9,
    4, 5, 6,    4, 6, 8,    6, 7, 8,

    2, 12, 14,  12, 13, 14,  2, 14, 3,
    10, 17, 15, 15, 17, 16,  10, 9, 17
};
