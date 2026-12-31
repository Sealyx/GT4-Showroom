    struct Extract
    {
        Mesh* out;
        size_t count = 0;
        bool (*visible)(void*) = nullptr;
        const std::unordered_map<void*, int>* paintSlots = nullptr;
        void* plateTexture = nullptr;
        void* plateMaterial = nullptr;
        const std::array<void*, cinematicComponentCount>* componentFrames = nullptr;
        int (*component)(void*, const std::array<void*, cinematicComponentCount>*) = nullptr;
        TextureSnapshots textures{};
        void (*observeTexture)(const char*, void*, IDirect3DTexture9*, bool) = nullptr;
        const std::unordered_map<void*, uint8_t>* lampAlpha = nullptr;
        void (*observeLamp)(const char*, const char*, uint8_t, uint8_t, bool) = nullptr;
    };

    inline void* __cdecl extractAtomic(void* atomic, void* data)
    {
        auto& c = *static_cast<Extract*>(data);
        ++c.out->visitedAtomics;
        if (!(field<uint8_t>(atomic, 2) & 4) || c.count >= 120000)
        {
            return atomic;
        }
        void *g = field<void*>(atomic, 0x18), *f = field<void*>(atomic, 4);
        if (!g || !f || (c.visible && !c.visible(f)))
        {
            ++c.out->hiddenAtomics;
            return atomic;
        }
        if (field<uint32_t>(g, 8) & 0x01000000)
        {
            ++c.out->nativeOnly;
            return atomic;
        }
        const char* node = reinterpret_cast<const char*(__cdecl*)(void*)>(0x72FB30)(f);
        if (!previewHighDetail(node, uintptr_t(field<void*>(atomic, 0x48))))
        {
            return atomic;
        }
        auto* mat = static_cast<Matrix*>(reinterpret_cast<void*(__cdecl*)(void*)>(0x7F0990)(f));
        if (!mat)
        {
            return atomic;
        }
        const int nv = field<int>(g, 0x14), nm = field<int>(g, 0x24);
        auto** materials = field<void**>(g, 0x20);
        void* morph = field<void*>(g, 0x5C);
        auto* pos = morph ? field<V3*>(morph, 0x14) : nullptr;
        auto* normals = morph ? field<V3*>(morph, 0x18) : nullptr;

        struct UV
        {
            float u, v;
        };

        auto* uv = field<UV*>(g, 0x34);
        if (!pos || !materials || nv < 3 || nv > 500000 || nm < 1 || nm > 1024)
        {
            return atomic;
        }
        auto capture = [&](void* material, auto enumerate)
        {
            if (!material || c.count >= 120000)
            {
                return;
            }
            bool owned = false;
            for (int i = 0; i < nm; ++i)
            {
                if (materials[i] == material)
                {
                    owned = true;
                    break;
                }
            }
            if (!owned)
            {
                return;
            }
            Batch b;
            void* tex = field<void*>(material, 0);
            std::array<char, 33> textureName{};
            if (tex)
            {
                gta::read(uintptr_t(tex) + 0x10, textureName);
            }
            textureName[32] = 0;
            const bool plate = blankPreviewPlate(textureName.data(), node, tex && tex == c.plateTexture,
                                                 material == c.plateMaterial);
            const uint32_t rgba = field<uint32_t>(material, 4);
            const uint32_t rgb = ((rgba & 255) << 16) | (rgba & 0xFF00) | ((rgba >> 16) & 255);
            b.rgb = previewMaterialColor(rgb);
            b.alpha = float(rgba >> 24) / 255.f;
            if (c.lampAlpha && b.alpha == 0.f && _strnicmp(textureName.data(), "vehiclelights", 13) == 0)
            {
                const auto lamp = c.lampAlpha->find(material);
                if (lamp != c.lampAlpha->end())
                {
                    const float restored = capturedLampAlpha(lamp->second, b.alpha, textureName.data(), node);
                    if (c.observeLamp)
                        c.observeLamp(node, textureName.data(), lamp->second, uint8_t(rgba >> 24), restored != b.alpha);
                    if (restored != b.alpha)
                    {
                        b.alpha = restored;
                        b.rgb = 0xFFFFFF;
                    }
                }
            }

            b.component = c.component ? c.component(f, c.componentFrames) : -1;
            constexpr uint32_t markers[] = {0x3CFF00, 0xFF00AF, 0x00FFFF, 0xFF00FF};
            for (int j = 0; j < 4; ++j)
            {
                if (rgb == markers[j])
                {
                    b.paint = j;
                }
            }
            if (c.paintSlots)
            {
                const auto slot = c.paintSlots->find(material);
                if (slot != c.paintSlots->end())
                {
                    b.paint = slot->second;
                }
            }
            if (c.lampAlpha && c.lampAlpha->count(material))
            {
                b.paint = -1;
                b.rgb = 0xFFFFFF;
            }
            if (b.paint >= 0)
            {
                b.rgb = 0xFFFFFF;
                c.out->paintMask |= uint8_t(1u << b.paint);
            }
            if (plate)
            {
                b.rgb = 0xE5E4DD;
                b.alpha = 1;
                b.paint = -1;
            }
            if (tex && !plate)
            {
                const auto address = textureAddresses(field<uint32_t>(tex, 0x50));
                b.addressU = address.first;
                b.addressV = address.second;
            }
            if (!plate)
            {
                b.textureName = textureName;
            }
            b.remap = !plate && _strnicmp(textureName.data(), "remap", 5) == 0;
            const auto bound = plate ? NativeTextureView{} : nativeTexture(tex, at<int>(0xB4E9E0));
            if (bound.declared)
            {
                ++c.out->declaredTextures;
                if (!bound.texture)
                {
                    ++c.out->missingTextures;
                }
                if (bound.unsupported)
                {
                    ++c.out->unsupportedTextures;
                }
            }
            if (bound.texture)
            {
                std::vector<uint8_t> lockedCopy;
                int lockedStride = 0;
                void* charset = nullptr;
                void* pixels = nullptr;
                void* raster = nullptr;
                if (!c.textures.copies.count(bound.texture) && gta::read(0xC3EF5C, charset) && tex == charset &&
                    gta::read(0xC3EF78, pixels) && pixels && gta::read(uintptr_t(charset), raster) && raster)
                {
                    int width = 0, height = 0, depth = 0;
                    D3DSURFACE_DESC desc{};
                    void* rasterPixels = nullptr;
                    if (gta::read(uintptr_t(raster) + 4, rasterPixels) && rasterPixels == pixels &&
                        gta::read(uintptr_t(raster) + 12, width) && gta::read(uintptr_t(raster) + 16, height) &&
                        gta::read(uintptr_t(raster) + 20, depth) && gta::read(uintptr_t(raster) + 24, lockedStride) &&
                        width > 0 && width <= 2048 && height > 0 && height <= 2048 && depth == 32 &&
                        lockedStride >= width * 4 && lockedStride <= 16384 &&
                        size_t(lockedStride) * size_t(height) <= TextureSnapshots::perTextureBudget &&
                        SUCCEEDED(bound.texture->GetLevelDesc(0, &desc)) && desc.Width == unsigned(width) &&
                        desc.Height == unsigned(height) && desc.Format == D3DFMT_A8R8G8B8)
                    {
                        lockedCopy.resize(size_t(lockedStride) * size_t(height));
                        if (!gta::reader(uintptr_t(pixels), lockedCopy.data(), lockedCopy.size()))
                        {
                            lockedCopy.clear();
                        }
                    }
                }
                b.texture = c.textures.get(device(), bound.texture, lockedCopy.empty() ? nullptr : lockedCopy.data(),
                                           size_t(lockedStride));
                if (c.observeTexture && b.texture)
                {
                    c.observeTexture(textureName.data(), tex, b.texture, false);
                }
                c.out->textureCaptureFailed |= b.texture == nullptr;
                if (!b.texture && c.out->failedTexture.empty())
                {
                    c.out->failedTexture = textureName.data();
                    D3DSURFACE_DESC desc{};
                    if (SUCCEEDED(bound.texture->GetLevelDesc(0, &desc)))
                    {
                        c.out->failedTextureFormat = unsigned(desc.Format);
                        c.out->failedTextureWidth = desc.Width;
                        c.out->failedTextureHeight = desc.Height;
                    }
                }
                c.out->textureBytes = c.textures.bytes;
                std::array<void*, 16> dirtTextures{};
                if (gta::read(0xC02BD0, dirtTextures) && dirtTextures[0] &&
                    std::find(dirtTextures.begin(), dirtTextures.end(), tex) != dirtTextures.end())
                {
                    const auto clean = nativeTexture(dirtTextures[0], at<int>(0xB4E9E0));
                    if (clean.texture && clean.uScale == bound.uScale && clean.vScale == bound.vScale &&
                        clean.uOffset == bound.uOffset && clean.vOffset == bound.vOffset)
                    {
                        b.cleanTexture = c.textures.get(device(), clean.texture);
                        if (c.observeTexture && b.cleanTexture)
                        {
                            c.observeTexture(textureName.data(), dirtTextures[0], b.cleanTexture, true);
                        }
                        c.out->textureCaptureFailed |= b.cleanTexture == nullptr;
                        c.out->textureBytes = c.textures.bytes;
                    }
                }
            }
            if (b.texture && !b.cleanTexture && b.paint >= 0 && stockBodyGrime(b.textureName.data()))
            {
                for (const auto& prior : c.out->batches)
                {
                    if (prior.texture == b.texture && prior.cleanTexture && stockBodyGrime(prior.textureName.data()))
                    {
                        b.cleanTexture = prior.cleanTexture;
                        b.cleanTexture->AddRef();
                        break;
                    }
                }
                if (!b.cleanTexture)
                {
                    b.cleanTexture = washedBodyMap(device(), b, c.textures.bytes);
                    c.out->textureBytes = c.textures.bytes;
                }
            }
            enumerate(
                [&](uint16_t ia, uint16_t ib, uint16_t ic)
                {
                    if (c.count >= 120000 || ia >= nv || ib >= nv || ic >= nv || ia == ib || ib == ic || ia == ic)
                    {
                        return;
                    }
                    const uint16_t ids[] = {ia, ib, ic};
                    const V3 pp[] = {point(*mat, pos[ia]), point(*mat, pos[ib]), point(*mat, pos[ic])};
                    for (auto p : pp)
                    {
                        if (!std::isfinite(p.x) || !std::isfinite(p.y) || !std::isfinite(p.z))
                        {
                            return;
                        }
                    }
                    const V3 normal = unit(cross(pp[1] - pp[0], pp[2] - pp[0]));
                    const V3 average = normals ? mat->right * (normals[ia].x + normals[ib].x + normals[ic].x) +
                                                     mat->up * (normals[ia].y + normals[ib].y + normals[ic].y) +
                                                     mat->forward * (normals[ia].z + normals[ib].z + normals[ic].z)
                                               : normal;
                    const bool reverse = dot(normal, average) < 0;
                    const int order[] = {0, reverse ? 2 : 1, reverse ? 1 : 2};
                    for (int n = 0; n < 3; ++n)
                    {
                        const int k = order[n];
                        const auto id = ids[k];
                        b.vertices.push_back({pp[k],
                                              normals ? unit(mat->right * normals[id].x + mat->up * normals[id].y +
                                                             mat->forward * normals[id].z)
                                                      : normal,
                                              uv ? bound.uOffset + uv[id].u * bound.uScale : 0,
                                              uv ? bound.vOffset + uv[id].v * bound.vScale : 0});
                    }
                    ++c.count;
                });
            if (b.vertices.empty())
            {
                if (b.texture)
                {
                    b.texture->Release();
                }
                if (b.cleanTexture)
                {
                    b.cleanTexture->Release();
                }
            }
            else
            {
                b.stockGlass = b.usesBrownWindowPatch();
                c.out->batches.push_back(std::move(b));
            }
        };

        struct Header
        {
            uint32_t flags;
            uint16_t meshes, serial;
            uint32_t total, offset;
        };

        struct NativeMesh
        {
            uint16_t* indices;
            uint32_t count;
            void* material;
        };

        static_assert(sizeof(Header) == 16 && sizeof(NativeMesh) == 12, "32-bit RenderWare mesh layout");
        auto* header = field<Header*>(g, 0x54);
        bool useHeader = header != nullptr;
        if (header)
        {
            if (header->meshes > 4096 || header->total > 2000000 || header->offset > 65536 || header->flags > 1)
            {
                useHeader = false;
            }
            uint64_t total = 0;
            if (useHeader)
            {
                auto* meshes =
                    reinterpret_cast<NativeMesh*>(reinterpret_cast<uint8_t*>(header) + sizeof(Header) + header->offset);
                for (unsigned i = 0; i < header->meshes; ++i)
                {
                    total += meshes[i].count;
                    if (total > header->total || !meshes[i].indices)
                    {
                        useHeader = false;
                        break;
                    }
                }
                useHeader = useHeader && total == header->total;
            }
        }
        if (useHeader)
        {
            auto* meshes =
                reinterpret_cast<NativeMesh*>(reinterpret_cast<uint8_t*>(header) + sizeof(Header) + header->offset);
            for (unsigned i = 0; i < header->meshes && c.count < 120000; ++i)
            {
                const auto& mesh = meshes[i];
                capture(mesh.material,
                        [&](auto emit)
                        {
                            previewTriangles(mesh.indices, mesh.count, header->flags, size_t(nv), 120000 - c.count,
                                             emit);
                        });
            }
        }
        else
        {
            struct Tri
            {
                uint16_t v[3], m;
            };

            const int nt = field<int>(g, 0x10);
            auto* tris = field<Tri*>(g, 0x2C);
            if (!tris || nt < 1 || nt > 120000)
            {
                return atomic;
            }
            for (int mi = 0; mi < nm && c.count < 120000; ++mi)
            {
                capture(materials[mi],
                        [&](auto emit)
                        {
                            for (int ti = 0; ti < nt && c.count < 120000; ++ti)
                            {
                                const auto& t = tris[ti];
                                if (t.m == mi)
                                {
                                    emit(t.v[0], t.v[1], t.v[2]);
                                }
                            }
                        });
            }
        }
        return atomic;
    }

    inline std::unique_ptr<Mesh> snapshot(int id)
    {
        void* mi = gta::modelInfo(id);
        if (!vehicleInfo(mi))
        {
            return {};
        }
        if (!gta::modelReady(id))
        {
            return {};
        }
        mi = gta::modelInfo(id);
        if (!vehicleInfo(mi))
        {
            return {};
        }
        reinterpret_cast<void(__thiscall*)(void*)>(0x4C4BA0)(mi);
        auto** vt = field<void**>(mi, 0);
        const uint8_t comps[2] = {at<uint8_t>(0xB4E478), at<uint8_t>(0xB4E479)};
        ComponentChoiceScope components(id);
        void* clump = reinterpret_cast<void*(__thiscall*)(void*)>(vt[11])(mi);
        std::unique_ptr<Mesh> out = std::make_unique<Mesh>();
        if (clump)
        {
            Extract ex{out.get(), 0};
            ex.plateMaterial = field<void*>(mi, 0x24);
            reinterpret_cast<void*(__cdecl*)(void*, void*(__cdecl*)(void*, void*), void*)>(0x749B70)(
                clump, extractAtomic, &ex);
            reinterpret_cast<bool(__cdecl*)(void*)>(0x74A310)(clump);
        }
        at<uint8_t>(0xB4E478) = comps[0];
        at<uint8_t>(0xB4E479) = comps[1];
        reinterpret_cast<void(__thiscall*)(void*)>(0x4C4BB0)(mi);
        out->compact();
        out->bounds();
        return out->empty() || out->textureCaptureFailed ? nullptr : std::move(out);
    }
