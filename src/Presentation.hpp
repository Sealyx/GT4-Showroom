#pragma once
#include "Showroom.hpp"

namespace gt4
{
#include "UserInterface/FooterLayout.inl"

    inline float sideOnHeading(V3 player, V3 vehicle)
    {
        return std::atan2(-(vehicle.x - player.x), vehicle.y - player.y) + pi * .5f;
    }

    inline float sideSpawnDistance(float lowX, float highX)
    {
        const float width = std::max(std::abs(lowX), std::abs(highX));
        return std::isfinite(width) && width > .1f && width < 30 ? std::max(2.f, width + 1.f) : 2.6f;
    }

#include "Rendering/PreviewMaterials.inl"

}
