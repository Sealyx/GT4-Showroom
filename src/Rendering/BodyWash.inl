    inline bool stockBodyGrime(const char* name)
    {
        for (const char* stock : {"remapflash92body256", "remapelegybody128", "remapjesterbody256",
                                  "remapstratum292body256", "remapsultanbody256", "remapuranus92body256"})
        {
            if (_stricmp(name, stock) == 0)
                return true;
        }
        return false;
    }

    // The two grime bands flank a separate detail in the middle of the original body atlas
    inline IDirect3DTexture9* washedBodyMap(IDirect3DDevice9* device, const Batch& batch, size_t& bytes)
    {
        if (!batch.texture || batch.paint < 0 || !stockBodyGrime(batch.textureName.data()))
            return nullptr;
        D3DSURFACE_DESC desc{};
        if (FAILED(batch.texture->GetLevelDesc(0, &desc)) || desc.Width != desc.Height || desc.Width > 512 ||
            desc.Width < 32)
            return nullptr;
        const bool dxt = desc.Format == D3DFMT_DXT1 || desc.Format == D3DFMT_DXT3 || desc.Format == D3DFMT_DXT5;
        if (!dxt && desc.Format != D3DFMT_A8R8G8B8 && desc.Format != D3DFMT_X8R8G8B8)
            return nullptr;

        if (bytes >= TextureSnapshots::budget)
            return nullptr;
        size_t cost = 0;
        auto* copy = copyPreviewTexture(device, batch.texture, cost, 0, TextureSnapshots::budget - bytes);
        if (!copy)
            return nullptr;
        for (unsigned level = 0; level < copy->GetLevelCount(); ++level)
        {
            D3DLOCKED_RECT lock{};
            if (FAILED(copy->GetLevelDesc(level, &desc)) || FAILED(copy->LockRect(level, &lock, nullptr, 0)))
            {
                copy->Release();
                return nullptr;
            }
            const unsigned step = dxt ? 4 : 1;
            const unsigned stride = dxt ? (desc.Format == D3DFMT_DXT1 ? 8 : 16) : 4;
            for (unsigned y = 0; y < desc.Height; y += step)
            {
                const float v = (y + .5f * step) / desc.Height;
                for (unsigned x = 0; x < desc.Width; x += step)
                {
                    const float u = (x + .5f * step) / desc.Width;
                    if (v < .85f && !(u < .54f && v >= .125f && v < .30f))
                        continue;
                    auto* pixel = static_cast<uint8_t*>(lock.pBits) + (y / step) * lock.Pitch + (x / step) * stride;
                    if (dxt)
                    {
                        // Preserve the alpha block and select white for every colour index
                        auto* colors = pixel + stride - 8;
                        std::memset(colors, 255, 4);
                        std::memset(colors + 4, 0, 4);
                    }
                    else
                    {
                        std::memset(pixel, 255, 3);
                    }
                }
            }
            copy->UnlockRect(level);
        }
        bytes += cost;
        return copy;
    }
