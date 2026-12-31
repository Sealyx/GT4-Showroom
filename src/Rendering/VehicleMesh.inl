    struct Vertex
    {
        V3 p, n;
        float u = 0, v = 0;
    };

    struct Batch
    {
        std::vector<Vertex> vertices;
        IDirect3DTexture9* texture = nullptr;
        IDirect3DTexture9* cleanTexture = nullptr;
        uint32_t rgb = 0xFFFFFF;
        int paint = -1;
        float alpha = 1;
        unsigned addressU = 1, addressV = 1;
        int component = -1;
        bool remap = false;
        std::array<char, 33> textureName{};
        bool stockGlass = false;

        bool usesBrownWindowPatch() const
        {
            // The stock window UVs repeat the same brown swatch across multiple atlas tiles
            if (paint >= 0 || remap || alpha < .48f || alpha > .51f || rgb != 0xFFFFFF ||
                _stricmp(textureName.data(), "vehiclegeneric256") != 0 || vertices.empty())
            {
                return false;
            }
            return std::all_of(vertices.begin(), vertices.end(), [](const Vertex& vertex)
            {
                const float u = vertex.u - std::floor(vertex.u);
                const float v = vertex.v - std::floor(vertex.v);
                return u >= .68f && u <= .75f && v >= .45f && v <= .51f;
            });
        }

        bool dirtLayer() const
        {
            const char* name = textureName.data();
            return _strnicmp(name, "vehiclegrunge", 13) == 0 || _strnicmp(name, "vehiclegrime", 12) == 0 ||
                   _strnicmp(name, "vehicledirt", 11) == 0;
        }

        bool neutralWindow() const
        {
            if (alpha <= 0.f || alpha >= .98f || paint >= 0 || remap)
                return false;
            return stockGlass || _strnicmp(textureName.data(), "hotdog92glass", 13) == 0;
        }

        IDirect3DTexture9* displayTexture(bool clean) const
        {
            if (neutralWindow() || (clean && dirtLayer() && alpha < .98f))
                return nullptr;
            if (!clean)
                return texture;
            if (cleanTexture)
                return cleanTexture;
            // Some replacements use a named grime layer outside the game's dirt table
            return dirtLayer() ? nullptr : texture;
        }

    };

    struct Mesh
    {
        size_t nativeOnly = 0, declaredTextures = 0, missingTextures = 0, unsupportedTextures = 0;
        size_t textureBytes = 0;
        unsigned textureLimit = 0;
        bool textureCaptureFailed = false;
        std::string failedTexture;
        unsigned failedTextureFormat = 0, failedTextureWidth = 0, failedTextureHeight = 0;
        size_t visitedAtomics = 0, hiddenAtomics = 0;
        float capturedDirt = -1;
        uint8_t paintMask = 0;
        float bodyTop = -1e9f;
        float mainBodyTop = -1e9f;
        bool raisedAccessory = false, thinUpperAccessory = false;
        float upperBodyLength = 0.f;
        float middleBodyLength = 0.f;
        float roofBodyLength = 0.f;
        V3 framingBodyLow{}, framingBodyHigh{};
        bool antennaUpperAccessory = false;
        struct FramingSlice
        {
            float radius = 0, low = 1e9f, high = -1e9f;
            float left = 1e9f, right = -1e9f, front = 1e9f, rear = -1e9f;
        };
        std::array<FramingSlice, 64> framingSlices{};

        float framingTop = -1e9f;
        std::vector<Batch> batches;
        V3 low = {1e9f, 1e9f, 1e9f}, high = {-1e9f, -1e9f, -1e9f};
        CinematicCapabilities cinematic;
        std::array<CinematicPart, 2> bikeSteering{};

        static uint64_t nextSerial()
        {
            static uint64_t n = 0;
            return ++n;
        }

        const uint64_t serial = nextSerial();
        Mesh() = default;
        Mesh(const Mesh&) = delete;
        Mesh& operator=(const Mesh&) = delete;

        ~Mesh()
        {
            for (auto& b : batches)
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
        }

        void compact()
        {
            std::map<std::tuple<uintptr_t, uintptr_t, uint32_t, int, float, unsigned, unsigned, int, bool>, size_t>
                groups;
            std::vector<Batch> merged;
            for (auto& b : batches)
            {
                const auto key =
                    std::make_tuple(reinterpret_cast<uintptr_t>(b.texture), reinterpret_cast<uintptr_t>(b.cleanTexture),
                                    b.rgb, b.paint, b.alpha, b.addressU, b.addressV, b.component, b.remap);
                auto it = groups.find(key);
                if (b.alpha >= .98f && it != groups.end())
                {
                    auto& to = merged[it->second].vertices;
                    to.insert(to.end(), b.vertices.begin(), b.vertices.end());
                    if (b.texture)
                    {
                        b.texture->Release();
                    }
                    b.texture = nullptr;
                    if (b.cleanTexture)
                    {
                        b.cleanTexture->Release();
                        b.cleanTexture = nullptr;
                    }
                }
                else
                {
                    if (b.alpha >= .98f)
                    {
                        groups.emplace(key, merged.size());
                    }
                    merged.push_back(std::move(b));
                }
            }
            batches = std::move(merged);
        }

        float cabinHeight = 0.f;

        void bounds()
        {
            std::array<V3, cinematicComponentCount> partLow, partHigh;
            std::array<bool, cinematicComponentCount> seen{};
            partLow.fill({1e9f, 1e9f, 1e9f});
            partHigh.fill({-1e9f, -1e9f, -1e9f});
            for (const auto& b : batches)
            {
                if (b.paint >= 0 && b.paint < 4)
                {
                    paintMask |= uint8_t(1u << b.paint);
                }
                for (const auto& v : b.vertices)
                {
                    low.x = std::min(low.x, v.p.x);
                    low.y = std::min(low.y, v.p.y);
                    low.z = std::min(low.z, v.p.z);
                    high.x = std::max(high.x, v.p.x);
                    high.y = std::max(high.y, v.p.y);
                    high.z = std::max(high.z, v.p.z);
                    if (b.paint >= 0 && b.paint < 4)
                    {
                        bodyTop = std::max(bodyTop, v.p.z);
                    }
                    if (b.component >= 0 && b.component < int(cinematicComponentCount))
                    {
                        const size_t c = size_t(b.component);
                        seen[c] = true;
                        auto& a = partLow[c];
                        auto& z = partHigh[c];
                        a.x = std::min(a.x, v.p.x);
                        a.y = std::min(a.y, v.p.y);
                        a.z = std::min(a.z, v.p.z);
                        z.x = std::max(z.x, v.p.x);
                        z.y = std::max(z.y, v.p.y);
                        z.z = std::max(z.z, v.p.z);
                    }
                }
            }
            for (size_t i = 0; i < cinematicComponentCount; ++i)
            {
                auto& p = cinematic.parts[i];
                p.present = p.present && seen[i];
                if (!p.present)
                {
                    continue;
                }
                const auto& a = partLow[i];
                const auto& z = partHigh[i];
                p.anchor = {(a.x + z.x) * .5f, (a.y + z.y) * .5f, (a.z + z.z) * .5f};
                p.outward = i < 2 ? CinematicPoint{0, 0, 1} : CinematicPoint{i % 2 ? 1.f : -1.f, 0, 0};
                if (i < 2)
                {
                    p.anchor.z = z.z;
                }
                else
                {
                    p.anchor.x = i % 2 ? z.x : a.x;
                }
            }
            // Horizontal sections distinguish a broad cab/body from narrow rooftop attachments
            // These measurements are private preview metadata and never alter the model
            constexpr size_t sections = 64;
            std::array<V3, sections> sectionLow, sectionHigh;
            sectionLow.fill({1e9f, 1e9f, 1e9f});
            sectionHigh.fill({-1e9f, -1e9f, -1e9f});
            const float fullHeight = high.z - low.z;
            cabinHeight = 0.f;
            const V3 center{(low.x + high.x) * .5f, (low.y + high.y) * .5f, low.z};
            // Even a very small model needs a full-geometry clearance envelope
            for (const auto& batch : batches)
            {
                for (const auto& vertex : batch.vertices)
                {
                    const auto& p = vertex.p;
                    const int bin =
                        std::clamp(int((p.z - low.z) / std::max(.001f, fullHeight) * sections), 0, int(sections - 1));
                    auto& slice = framingSlices[size_t(bin)];
                    slice.radius = std::max(slice.radius, std::hypot(p.x - center.x, p.y - center.y));
                    slice.left = std::min(slice.left, p.x - center.x);
                    slice.right = std::max(slice.right, p.x - center.x);
                    slice.front = std::min(slice.front, p.y - center.y);
                    slice.rear = std::max(slice.rear, p.y - center.y);
                    slice.low = std::min(slice.low, p.z - low.z);
                    slice.high = std::max(slice.high, p.z - low.z);
                }
            }
            if (fullHeight > .5f)
            {
                for (const auto& batch : batches)
                {
                    for (size_t i = 0; i + 2 < batch.vertices.size(); i += 3)
                    {
                        const V3 points[]{batch.vertices[i].p, batch.vertices[i + 1].p, batch.vertices[i + 2].p};
                        const float bottom = std::min({points[0].z, points[1].z, points[2].z});
                        const float top = std::max({points[0].z, points[1].z, points[2].z});
                        const int begin = std::max(0, int((bottom - low.z) / fullHeight * sections));
                        const int end = std::min(int(sections) - 1, int((top - low.z) / fullHeight * sections));
                        for (int bin = begin; bin <= end; ++bin)
                        {
                            const float level = low.z + (bin + .5f) * fullHeight / sections;
                            for (unsigned edge = 0; edge < 3; ++edge)
                            {
                                const V3 a = points[edge], b = points[(edge + 1) % 3];
                                if ((a.z <= level && b.z >= level) || (b.z <= level && a.z >= level))
                                {
                                    if (std::abs(b.z - a.z) < 1e-6f)
                                    {
                                        continue;
                                    }
                                    const V3 point = a + (b - a) * ((level - a.z) / (b.z - a.z));
                                    auto& lo = sectionLow[size_t(bin)];
                                    auto& hi = sectionHigh[size_t(bin)];
                                    lo.x = std::min(lo.x, point.x);
                                    lo.y = std::min(lo.y, point.y);
                                    hi.x = std::max(hi.x, point.x);
                                    hi.y = std::max(hi.y, point.y);
                                }
                            }
                        }
                    }
                }
                const float width = high.x - low.x, length = high.y - low.y;
                float cabinTop = low.z;
                for (size_t i = 0; i < sections; ++i)
                {
                    const V3 span = sectionHigh[i] - sectionLow[i];
                    // The van roof spans most of the body, unlike the sign or cone above it
                    if (span.x >= width * .65f && span.y >= length * .55f)
                    {
                        cabinHeight = float(i + 1) * fullHeight / sections;
                    }
                    if (span.x >= width * .65f && span.y >= std::min(length * .36f, 1.35f))
                    {
                        cabinTop = low.z + float(i + 1) * fullHeight / sections;
                    }
                    if (span.x >= width * .65f && span.y >= std::min(length * .18f, .9f))
                    {
                        mainBodyTop = low.z + float(i + 1) * fullHeight / sections;
                    }
                }
                // Roof cargo and decorations may match the width of a cabin while covering
                // much less of its length. Keep their vertices in the full clearance envelope
                if (cabinTop >= low.z + fullHeight * .47f && mainBodyTop - cabinTop > std::max(.23f, fullHeight * .23f))
                {
                    mainBodyTop = cabinTop;
                    raisedAccessory = true;
                }
            }
            if (fullHeight > .5f && mainBodyTop > low.z)
            {
                const size_t bin =
                    size_t(std::clamp(int((mainBodyTop - low.z) * .6f / fullHeight * sections), 0, int(sections - 1)));
                upperBodyLength = std::max(0.f, sectionHigh[bin].y - sectionLow[bin].y);
            }
            // Surface-area quantiles are insensitive to tessellation density and reject thin
            // protrusions on every axis. Full geometry remains available for visibility guarding
            framingBodyLow = low;
            framingBodyHigh = high;
            constexpr size_t bodyBins = 256;
            std::array<std::array<double, bodyBins>, 3> bodySurface{};
            double bodyArea = 0;
            const float lows[3] = {low.x, low.y, low.z}, highs[3] = {high.x, high.y, high.z};
            for (const auto& batch : batches)
            {
                for (size_t i = 0; i + 2 < batch.vertices.size(); i += 3)
                {
                    const V3 a = batch.vertices[i].p, b = batch.vertices[i + 1].p, c = batch.vertices[i + 2].p;
                    const V3 n = cross(b - a, c - a);
                    const double area = std::sqrt(double(dot(n, n))) / 6.;
                    bodyArea += area * 3.;
                    for (V3 point : {a, b, c})
                    {
                        const float coords[3] = {point.x, point.y, point.z};
                        for (unsigned axis = 0; axis < 3; ++axis)
                        {
                            const int bin = std::clamp(
                                int((coords[axis] - lows[axis]) / std::max(.001f, highs[axis] - lows[axis]) * bodyBins),
                                0, int(bodyBins - 1));
                            bodySurface[axis][size_t(bin)] += area;
                        }
                    }
                }
            }
            float bodyL[3], bodyH[3];
            for (unsigned axis = 0; axis < 3; ++axis)
            {
                bodyL[axis] = lows[axis];
                bodyH[axis] = highs[axis];
                double sum = 0;
                bool haveLow = false;
                for (size_t bin = 0; bin < bodyBins && bodyArea > 0; ++bin)
                {
                    sum += bodySurface[axis][bin];
                    if (!haveLow && sum >= bodyArea * .01)
                    {
                        bodyL[axis] = lows[axis] + float(bin) / bodyBins * (highs[axis] - lows[axis]);
                        haveLow = true;
                    }
                    if (sum >= bodyArea * .99)
                    {
                        bodyH[axis] = lows[axis] + float(bin + 1) / bodyBins * (highs[axis] - lows[axis]);
                        break;
                    }
                }
            }
            framingBodyLow = {bodyL[0], bodyL[1], bodyL[2]};
            framingBodyHigh = {bodyH[0], bodyH[1], bodyH[2]};
            if (cabinHeight < fullHeight * .45f)
                cabinHeight = framingBodyHigh.z - low.z;

            if (mainBodyTop > low.z + .7f)
            {
                framingBodyHigh.z = std::min(framingBodyHigh.z, mainBodyTop);
            }
            // Low-area upper geometry is already excluded from the surface quantile
            // Carry that distinction into camera fitting and full-geometry clearance
            if (high.z - framingBodyHigh.z > std::max(.20f, (framingBodyHigh.z - low.z) * .25f))
            {
                double upperArea = 0;
                for (const auto& batch : batches)
                {
                    for (size_t i = 0; i + 2 < batch.vertices.size(); i += 3)
                    {
                        const auto a = batch.vertices[i].p, b = batch.vertices[i + 1].p, c = batch.vertices[i + 2].p;
                        if ((a.z + b.z + c.z) / 3.f > framingBodyHigh.z + .08f)
                        {
                            const auto normal = cross(b - a, c - a);
                            upperArea += std::sqrt(double(dot(normal, normal))) * .5;
                        }
                    }
                }
                if (bodyArea > 0 && upperArea < bodyArea * .04)
                {
                    raisedAccessory = thinUpperAccessory = true;
                }
            }
            antennaUpperAccessory = false;
            const float upperExtension = high.z - framingBodyHigh.z;
            if (upperExtension > .65f)
            {
                V3 antennaLow{1e9f, 1e9f, 1e9f}, antennaHigh{-1e9f, -1e9f, -1e9f};
                for (const auto& batch : batches)
                    for (const auto& vertex : batch.vertices)
                    {
                        if (vertex.p.z < framingBodyHigh.z + upperExtension * .35f)
                            continue;
                        antennaLow.x = std::min(antennaLow.x, vertex.p.x);
                        antennaLow.y = std::min(antennaLow.y, vertex.p.y);
                        antennaHigh.x = std::max(antennaHigh.x, vertex.p.x);
                        antennaHigh.y = std::max(antennaHigh.y, vertex.p.y);
                    }
                const float upperWidth =
                    (antennaHigh.x - antennaLow.x) / std::max(.1f, framingBodyHigh.x - framingBodyLow.x);
                const float upperLength =
                    (antennaHigh.y - antennaLow.y) / std::max(.1f, framingBodyHigh.y - framingBodyLow.y);
                antennaUpperAccessory = upperWidth >= 0.f && upperLength >= 0.f &&
                                        std::min(upperWidth, upperLength) < .08f &&
                                        std::max(upperWidth, upperLength) < .65f;
            }
            if (fullHeight > .5f && framingBodyHigh.z > low.z)
            {
                const float roofHeight = (framingBodyHigh.z - low.z) * .85f;
                const size_t bin = size_t(std::clamp(int(roofHeight / fullHeight * sections), 0, int(sections - 1)));
                roofBodyLength = std::max(0.f, sectionHigh[bin].y - sectionLow[bin].y);
            }

            if (fullHeight > .5f)
            {
                std::array<float, 5> bodyLengths{};
                for (size_t i = 0; i < bodyLengths.size(); ++i)
                {
                    const size_t bin = size_t((.25f + float(i) * .10f) * sections);
                    bodyLengths[i] = std::max(0.f, sectionHigh[bin].y - sectionLow[bin].y);
                }
                std::sort(bodyLengths.begin(), bodyLengths.end());
                middleBodyLength = bodyLengths[bodyLengths.size() / 2];
            }
            // area weighting keeps densely subdivided antennas from dominating the body envelope
            framingTop = -1e9f;
            constexpr size_t bins = 128;
            std::array<double, bins> surface{};
            double totalArea = 0;
            const float height = high.z - low.z;
            if (height > .5f)
            {
                for (const auto& batch : batches)
                {
                    for (size_t i = 0; i + 2 < batch.vertices.size(); i += 3)
                    {
                        const auto& a = batch.vertices[i].p;
                        const auto& b = batch.vertices[i + 1].p;
                        const auto& c = batch.vertices[i + 2].p;
                        const V3 normal = cross(b - a, c - a);
                        const double area = .5 * std::sqrt(double(dot(normal, normal)));
                        const float top = std::max({a.z, b.z, c.z});
                        const size_t bin = size_t(std::clamp(int((top - low.z) / height * bins), 0, int(bins - 1)));
                        surface[bin] += area;
                        totalArea += area;
                    }
                }
                double accumulated = 0;
                for (size_t i = 0; i < bins && totalArea > 0; ++i)
                {
                    accumulated += surface[i];
                    if (accumulated >= totalArea * .995)
                    {
                        const float candidate = low.z + height * float(i + 1) / bins;
                        if (high.z - candidate > std::max(.4f, height * .15f))
                        {
                            framingTop = candidate;
                        }
                        break;
                    }
                }
            }
            std::array<float, cinematicComponentCount> best;
            best.fill(1.e30f);
            std::array<CinematicPoint, cinematicComponentCount> anchors{};
            for (const auto& b : batches)
            {
                if (b.component < 0 || b.component >= int(cinematicComponentCount))
                {
                    continue;
                }
                const size_t c = size_t(b.component);
                for (size_t i = 0; i + 2 < b.vertices.size(); i += 3)
                {
                    auto point = [&](size_t k)
                    {
                        const auto& p = b.vertices[i + k].p;
                        return CinematicPoint{p.x, p.y, p.z};
                    };
                    const auto closest = cinematicClosestPoint(cinematic.parts[c].anchor, point(0), point(1), point(2)),
                               delta = closest - cinematic.parts[c].anchor;
                    const float distance = cinematicDot(delta, delta);
                    if (distance < best[c])
                    {
                        best[c] = distance;
                        anchors[c] = closest;
                    }
                }
            }
            for (size_t i = 0; i < cinematicComponentCount; ++i)
            {
                if (cinematic.parts[i].present && best[i] < 1.e29f)
                {
                    cinematic.parts[i].anchor = anchors[i];
                }
            }
            cinematicHoodDirection(cinematic.parts[size_t(CinematicComponent::Bonnet)]);
        }

        float span() const
        {
            return std::max({high.x - low.x, high.y - low.y, high.z - low.z, 2.f});
        }

        bool empty() const
        {
            return batches.empty();
        }
    };

    // keep the approved rancher fit and exclude isolated, low-area upper accessories on other models
    inline V3 previewFramingHigh(const Entry& entry, const Mesh& mesh)
    {
        V3 high = mesh.high;
        const bool rancherVariant = entry.id == 599 || entry.modelKey == modelNameKey("copcarru") ||
                                    entry.modelKey == modelNameKey("copcardsa");
        if (rancherVariant && mesh.bodyTop > mesh.low.z + .5f)
        {
            high.z = std::min(high.z, mesh.bodyTop);
        }
        if (mesh.framingTop > mesh.low.z + .5f)
        {
            high.z = std::min(high.z, mesh.framingTop);
        }
        return high;
    }

    // this pose belongs to one private display mesh; never tilt or steer the shared game model
    inline std::unique_ptr<Mesh> bikeDisplayMesh(const Mesh& source)
    {
        auto result = std::make_unique<Mesh>();
        result->paintMask = source.paintMask;
        result->textureBytes = source.textureBytes;
        result->capturedDirt = source.capturedDirt;
        result->batches.reserve(source.batches.size());
        constexpr float lean = -10.f * pi / 180;
        const float sine = std::sin(lean), cosine = std::cos(lean);
        const auto bank = [&](V3 value)
        {
            return V3{value.x * cosine + value.z * sine, value.y, value.z * cosine - value.x * sine};
        };
        for (const auto& batch : source.batches)
        {
            result->batches.push_back(batch);
            auto& copy = result->batches.back();
            if (copy.texture)
            {
                copy.texture->AddRef();
            }
            if (copy.cleanTexture)
            {
                copy.cleanTexture->AddRef();
            }
            const int steering = batch.component - int(CinematicComponent::FrontLeftWheel);
            CinematicTransform turn;
            if (steering >= 0 && steering < 2 && source.bikeSteering[size_t(steering)].present)
            {
                const auto& fork = source.bikeSteering[size_t(steering)];
                // Facing +Y, the vehicle's right is +X. Orient the fork axis upward even
                // on models whose frame basis was authored with the opposite axis
                const auto axis = fork.axis.z < 0.f ? fork.axis * -1.f : fork.axis;
                constexpr float leftSteering = 26.f * pi / 180.f;
                turn = cinematicRotation(fork.pivot, axis, leftSteering);
            }
            for (auto& vertex : copy.vertices)
            {
                const auto position = turn.point({vertex.p.x, vertex.p.y, vertex.p.z});
                const auto normal = turn.vector({vertex.n.x, vertex.n.y, vertex.n.z});
                vertex.p = bank({position.x, position.y, position.z});
                vertex.n = bank({normal.x, normal.y, normal.z});
            }
        }
        result->bounds();
        return result;
    }
