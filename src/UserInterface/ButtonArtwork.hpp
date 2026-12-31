#pragma once
#include "ButtonArtworkData.hpp"
#include "IconDictionary.hpp"

namespace gt4
{
    class ButtonArtwork
    {
        struct Cached
        {
            VehicleLogos::Image image;
            bool checked = false, missing = false;
        };
        std::filesystem::path path;
        IconDictionary dictionary;
        std::map<std::string, Cached> cache;
    public:
#ifdef BODY_REVIEW
        int status(const std::string& name) const
        {
            const auto& slot = cache.at(name);
            return !slot.checked ? 0 : slot.image.texture ? 2 : 3;
        }
#endif
        void useFallback(IconDictionary& icons)
        {
            dictionary.useFallback(icons);
        }
        bool missing(const char* name) const
        {
            return cache.at(name).missing;
        }
        ~ButtonArtwork()
        {
            reset();
        }
        void reset()
        {
            for (auto& item : cache)
                if (item.second.image.texture)
                    item.second.image.texture->Release();
            cache.clear();
            dictionary.reset();
        }
        void setPath(const std::filesystem::path& next)
        {
            if (next != path)
            {
                reset();
                path = next;
            }
        }
        const VehicleLogos::Image& get(IDirect3DDevice9* device, const char* name)
        {
            auto& slot = cache[name];
            if (slot.checked)
                return slot.image;
            slot.checked = true;
            const auto found = std::find(buttonArtworkNames.begin(), buttonArtworkNames.end(), std::string(name));
            if (found == buttonArtworkNames.end() && std::string(name) != "prologue-handling")
                return slot.image;
            unsigned w = 0, h = 0;
            std::vector<uint32_t> pixels;
            if (!dictionary.pixels(path, name, w, h, pixels) || pixels.size() > 4194304)
            {
                const size_t index = size_t(found - buttonArtworkNames.begin());
                w = index < buttonArtworkNames.size() ? buttonArtworkWidths[index] : 512;
                h = index < buttonArtworkNames.size() ? buttonArtworkHeights[index] : 64;
                if (!dictionary.missing(w, h, pixels))
                    return slot.image;
                slot.missing = true;
            }
            bool mips = SUCCEEDED(device->CreateTexture(w, h, 0, D3DUSAGE_AUTOGENMIPMAP, D3DFMT_A8R8G8B8,
                                                        D3DPOOL_MANAGED, &slot.image.texture, nullptr));
            if (!slot.image.texture && FAILED(device->CreateTexture(w, h, 1, 0, D3DFMT_A8R8G8B8, D3DPOOL_MANAGED,
                                                                    &slot.image.texture, nullptr)))
                return slot.image;
            D3DLOCKED_RECT lock{};
            if (FAILED(slot.image.texture->LockRect(0, &lock, nullptr, 0)))
            {
                slot.image.texture->Release();
                slot.image = {};
                return slot.image;
            }
            for (unsigned y = 0; y < h; ++y)
            {
                auto* row = static_cast<uint8_t*>(lock.pBits) + y * lock.Pitch;
                for (unsigned x = 0; x < w; ++x)
                {
                    const auto pixel = pixels[size_t(y) * w + x];
                    const unsigned a = pixel >> 24;
                    row[4 * x] = uint8_t(((pixel & 255) * a + 127) / 255);
                    row[4 * x + 1] = uint8_t((((pixel >> 8) & 255) * a + 127) / 255);
                    row[4 * x + 2] = uint8_t((((pixel >> 16) & 255) * a + 127) / 255);
                    row[4 * x + 3] = uint8_t(a);
                }
            }
            slot.image.texture->UnlockRect(0);
            slot.image.width = w;
            slot.image.height = h;
            if (mips)
            {
                slot.image.texture->SetAutoGenFilterType(D3DTEXF_LINEAR);
                slot.image.texture->GenerateMipSubLevels();
            }
            return slot.image;
        }
    };
}
