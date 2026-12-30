#pragma once
#include <array>
#include <cstdint>
namespace gt4
{
    inline constexpr std::array<const char*, 17> backgroundArtworkNames{
        {"", "", "dark-gray", "static", "brushed-steel", "dark-graphite", "wooden-taupe", "industrial-garage",
         "aged-concrete", "weathered-slate", "horizontal-brushed", "cracked-plaster", "vertical-brushed",
         "midnight-slate", "smoky-steel", "blue-mist", "pearl-lavender"}};
    inline constexpr std::array<uint32_t, 17> backgroundArtworkChecksums{
        {0x00000000u, 0x00000000u, 0x5f9b646cu, 0x232753bbu, 0xcbfed9b6u, 0x7bc485c7u, 0x00040faeu, 0xe15dc226u,
         0x43005c6au, 0xc86e5f9bu, 0x97317246u, 0x63fc86d1u, 0xabe1a2adu, 0x7a869c83u, 0xea1d64f7u, 0x94a68cf0u,
         0x0db9c48du}};
}
