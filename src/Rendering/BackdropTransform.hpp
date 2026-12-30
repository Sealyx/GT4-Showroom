#pragma once
#include <array>
#include <cmath>
#include <cstddef>
namespace gt4
{
    struct BackdropTransform
    {
        float angle = 0, pivotX = .5f, pivotY = .5f;
        std::array<float, 2> map(float u, float v, float width, float height) const
        {
            if (std::abs(angle) < .000001f)
                return {u, v};
            const float x = (u - pivotX) * width, y = (v - pivotY) * height, c = std::cos(angle), s = std::sin(angle);
            return {pivotX + (c * x + s * y) / width, pivotY + (-s * x + c * y) / height};
        }
        template <class Vertex, size_t N>
        void apply(Vertex (&vertices)[N], float w, float h, float u0 = 0, float v0 = 0, float du = 1,
                   float dv = 1) const
        {
            if (std::abs(angle) < .000001f)
                return;
            for (auto& vertex : vertices)
            {
                const auto uv = map((vertex.u - u0) / du, (vertex.v - v0) / dv, w, h);
                vertex.u = u0 + uv[0] * du;
                vertex.v = v0 + uv[1] * dv;
            }
        }
    };
}
