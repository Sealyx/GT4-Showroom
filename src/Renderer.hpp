#pragma once
#include "Presentation.hpp"
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <d3d9.h>
#include <vector>
#include <unordered_map>
#include <fstream>
#include <map>
#include <tuple>
#include <future>
#include <atomic>
#include <memory>
#include <filesystem>
#include <cstring>
#include "Showroom.hpp"
#include "UserInterface/Display.hpp"
#include "UserInterface/MonitorArt.hpp"
#include "UserInterface/SearchIconArt.hpp"
#include "UserInterface/PrivateFont.hpp"
#include "UserInterface/UnicodeText.hpp"
#include "UserInterface/ThumbnailFit.hpp"
#include "UserInterface/CountryFlags.hpp"
#include "PrizeFraming.hpp"
#include "UserInterface/PointerArt.hpp"
#include "SnapshotPolicy.hpp"
#include "PreviewPolicy.hpp"
#include "UserInterface/VehicleLogos.hpp"
#include "UserInterface/IconDictionary.hpp"
#include "BackgroundArtwork.hpp"
#include "UserInterface/ButtonArtwork.hpp"
#include "UserInterface/PaintNames.hpp"
#include "Cinematic.hpp"
#include "RenderTargets.hpp"
#include "PreviewAntialiasing.hpp"
#include "PreviewOcclusion.hpp"
#include "StudioViewStudio.hpp"
#include "StudioViewPhotoCapture.hpp"
#include "StudioLighting.hpp"
#include "StudioGradient.hpp"
#include "StudioSurfaces.hpp"
#include "PrologueSky.hpp"
#include "NativeStudio/EnvironmentMap.hpp"

namespace gt4
// custom vehicle renderer for gt4 showroom's animated cubemap
// can't make this compatible with skygfx sorry, tried my best
{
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
        bool antennaUpperAccessory=false;
        struct FramingSlice {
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
            for (auto& b : batches) {
                if (b.texture) {
                    b.texture->Release();
                }
                if (b.cleanTexture) {
                    b.cleanTexture->Release();
                }
            }
        }

        void compact()
        {
            std::map<std::tuple<uintptr_t, uintptr_t, uint32_t, int, float, unsigned, unsigned, int, bool>, size_t> groups;
            std::vector<Batch> merged;
            for (auto& b : batches) {
                const auto key = std::make_tuple(reinterpret_cast<uintptr_t>(b.texture),
                                                 reinterpret_cast<uintptr_t>(b.cleanTexture),
                                                 b.rgb,
                                                 b.paint,
                                                 b.alpha,
                                                 b.addressU,
                                                 b.addressV,
                                                 b.component,
                                                 b.remap);
                auto it = groups.find(key);
                if (b.alpha >= .98f && it != groups.end()) {
                    auto& to = merged[it->second].vertices;
                    to.insert(to.end(), b.vertices.begin(), b.vertices.end());
                    if (b.texture) {
                        b.texture->Release();
                    }
                    b.texture = nullptr;
                    if (b.cleanTexture) {
                        b.cleanTexture->Release();
                        b.cleanTexture = nullptr;
                    }
                } else {
                    if (b.alpha >= .98f) {
                        groups.emplace(key, merged.size());
                    }
                    merged.push_back(std::move(b));
                }
            }
            batches = std::move(merged);
        }

        void bounds()
        {
            std::array<V3, cinematicComponentCount> partLow, partHigh;
            std::array<bool, cinematicComponentCount> seen{};
            partLow.fill({1e9f, 1e9f, 1e9f});
            partHigh.fill({-1e9f, -1e9f, -1e9f});
            for (const auto& b : batches) {
                if (b.paint >= 0 && b.paint < 4) {
                    paintMask |= uint8_t(1u << b.paint);
                }
                for (const auto& v : b.vertices) {
                    low.x = std::min(low.x, v.p.x);
                    low.y = std::min(low.y, v.p.y);
                    low.z = std::min(low.z, v.p.z);
                    high.x = std::max(high.x, v.p.x);
                    high.y = std::max(high.y, v.p.y);
                    high.z = std::max(high.z, v.p.z);
                    if (b.paint >= 0 && b.paint < 4) {
                        bodyTop = std::max(bodyTop, v.p.z);
                    }
                    if (b.component >= 0 && b.component < int(cinematicComponentCount)) {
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
            for (size_t i = 0; i < cinematicComponentCount; ++i) {
                auto& p = cinematic.parts[i];
                p.present = p.present && seen[i];
                if (!p.present) {
                    continue;
                }
                const auto& a = partLow[i];
                const auto& z = partHigh[i];
                p.anchor = {(a.x + z.x) * .5f, (a.y + z.y) * .5f, (a.z + z.z) * .5f};
                p.outward = i < 2 ? CinematicPoint{0, 0, 1} : CinematicPoint{i % 2 ? 1.f : -1.f, 0, 0};
                if (i < 2) {
                    p.anchor.z = z.z;
                } else {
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
            const V3 center{(low.x + high.x) * .5f, (low.y + high.y) * .5f, low.z};
            // Even a very small model needs a full-geometry clearance envelope
            for (const auto& batch : batches) {
                for (const auto& vertex : batch.vertices) {
                    const auto& p = vertex.p;
                    const int bin=std::clamp(int((p.z-low.z)/std::max(.001f,fullHeight)*sections),
                        0,int(sections-1));
                    auto& slice=framingSlices[size_t(bin)];
                    slice.radius=std::max(slice.radius,std::hypot(p.x-center.x,p.y-center.y));
                    slice.left = std::min(slice.left, p.x - center.x);
                    slice.right = std::max(slice.right, p.x - center.x);
                    slice.front = std::min(slice.front, p.y - center.y);
                    slice.rear = std::max(slice.rear, p.y - center.y);
                    slice.low=std::min(slice.low,p.z-low.z);
                    slice.high=std::max(slice.high,p.z-low.z);
                }
            }
            if (fullHeight > .5f) {
                for (const auto& batch : batches) {
                    for (size_t i = 0; i + 2 < batch.vertices.size(); i += 3) {
                        const V3 points[]{batch.vertices[i].p, batch.vertices[i+1].p, batch.vertices[i+2].p};
                        const float bottom = std::min({points[0].z, points[1].z, points[2].z});
                        const float top = std::max({points[0].z, points[1].z, points[2].z});
                        const int begin = std::max(0, int((bottom-low.z)/fullHeight*sections));
                        const int end = std::min(int(sections)-1, int((top-low.z)/fullHeight*sections));
                        for (int bin = begin; bin <= end; ++bin) {
                            const float level = low.z + (bin + .5f) * fullHeight / sections;
                            for (unsigned edge = 0; edge < 3; ++edge) {
                                const V3 a = points[edge], b = points[(edge+1)%3];
                                if ((a.z <= level && b.z >= level) || (b.z <= level && a.z >= level)) {
                                    if (std::abs(b.z-a.z) < 1e-6f) { continue; }
                                    const V3 point = a + (b-a) * ((level-a.z)/(b.z-a.z));
                                    auto& lo = sectionLow[size_t(bin)];
                                    auto& hi = sectionHigh[size_t(bin)];
                                    lo.x = std::min(lo.x,point.x);
                                    lo.y = std::min(lo.y,point.y);
                                    hi.x = std::max(hi.x,point.x);
                                    hi.y = std::max(hi.y,point.y);
                                }
                            }
                        }
                    }
                }
                const float width = high.x - low.x, length = high.y - low.y;
                float cabinTop = low.z;
                for (size_t i = 0; i < sections; ++i) {
                    const V3 span = sectionHigh[i] - sectionLow[i];
                    if (span.x >= width * .65f && span.y >= std::min(length * .36f, 1.35f)) {
                        cabinTop = low.z + float(i+1) * fullHeight / sections;
                    }
                    if (span.x >= width * .65f && span.y >= std::min(length * .18f, .9f)) {
                        mainBodyTop = low.z + float(i+1) * fullHeight / sections;
                    }
                }
                // Roof cargo and decorations may match the width of a cabin while covering
                // much less of its length. Keep their vertices in the full clearance envelope
                if (cabinTop >= low.z + fullHeight * .47f &&
                    mainBodyTop - cabinTop > std::max(.23f, fullHeight * .23f)) {
                    mainBodyTop = cabinTop;
                    raisedAccessory = true;
                }
            }
            if (fullHeight > .5f && mainBodyTop > low.z) {
                const size_t bin = size_t(std::clamp(int((mainBodyTop-low.z)*.6f/fullHeight*sections),0,int(sections-1)));
                upperBodyLength = std::max(0.f,sectionHigh[bin].y-sectionLow[bin].y);
            }
            // Surface-area quantiles are insensitive to tessellation density and reject thin
            // protrusions on every axis. Full geometry remains available for visibility guarding
            framingBodyLow = low; framingBodyHigh = high;
            constexpr size_t bodyBins = 256;
            std::array<std::array<double,bodyBins>,3> bodySurface{};
            double bodyArea = 0;
            const float lows[3] = {low.x,low.y,low.z}, highs[3] = {high.x,high.y,high.z};
            for (const auto& batch:batches) {
                for (size_t i=0;i+2<batch.vertices.size();i+=3) {
                    const V3 a=batch.vertices[i].p,b=batch.vertices[i+1].p,c=batch.vertices[i+2].p;
                    const V3 n=cross(b-a,c-a);
                    const double area=std::sqrt(double(dot(n,n)))/6.;
                    bodyArea+=area*3.;
                    for (V3 point:{a,b,c}) {
                        const float coords[3]={point.x,point.y,point.z};
                        for (unsigned axis=0;axis<3;++axis) {
                            const int bin=std::clamp(int((coords[axis]-lows[axis])/std::max(.001f,highs[axis]-lows[axis])*bodyBins),0,int(bodyBins-1));
                            bodySurface[axis][size_t(bin)]+=area;
                        }
                    }
                }
            }
            float bodyL[3],bodyH[3];
            for (unsigned axis=0;axis<3;++axis) {
                bodyL[axis]=lows[axis];bodyH[axis]=highs[axis];double sum=0;
                bool haveLow=false;
                for (size_t bin=0;bin<bodyBins && bodyArea>0;++bin) {
                    sum+=bodySurface[axis][bin];
                    if (!haveLow && sum>=bodyArea*.01) {
                        bodyL[axis]=lows[axis]+float(bin)/bodyBins*(highs[axis]-lows[axis]);haveLow=true;
                    }
                    if (sum>=bodyArea*.99) {
                        bodyH[axis]=lows[axis]+float(bin+1)/bodyBins*(highs[axis]-lows[axis]);break;
                    }
                }
            }
            framingBodyLow={bodyL[0],bodyL[1],bodyL[2]};
            framingBodyHigh={bodyH[0],bodyH[1],bodyH[2]};
            if (mainBodyTop>low.z+.7f) { framingBodyHigh.z=std::min(framingBodyHigh.z,mainBodyTop); }
            // Low-area upper geometry is already excluded from the surface quantile
            // Carry that distinction into camera fitting and full-geometry clearance
            if (high.z-framingBodyHigh.z > std::max(.20f,(framingBodyHigh.z-low.z)*.25f)) {
                double upperArea = 0;
                for (const auto& batch : batches) {
                    for (size_t i=0; i+2<batch.vertices.size(); i+=3) {
                        const auto a=batch.vertices[i].p, b=batch.vertices[i+1].p, c=batch.vertices[i+2].p;
                        if ((a.z+b.z+c.z)/3.f > framingBodyHigh.z+.08f) {
                            const auto normal=cross(b-a,c-a);
                            upperArea+=std::sqrt(double(dot(normal,normal)))*.5;
                        }
                    }
                }
                if (bodyArea>0 && upperArea<bodyArea*.04) {
                    raisedAccessory = thinUpperAccessory = true;
                }
            }
            antennaUpperAccessory=false;
            const float upperExtension=high.z-framingBodyHigh.z;
            if(upperExtension>.65f) {
                V3 antennaLow{1e9f,1e9f,1e9f},antennaHigh{-1e9f,-1e9f,-1e9f};
                for(const auto& batch:batches)for(const auto& vertex:batch.vertices) {
                    if(vertex.p.z<framingBodyHigh.z+upperExtension*.35f)continue;
                    antennaLow.x=std::min(antennaLow.x,vertex.p.x);antennaLow.y=std::min(antennaLow.y,vertex.p.y);
                    antennaHigh.x=std::max(antennaHigh.x,vertex.p.x);antennaHigh.y=std::max(antennaHigh.y,vertex.p.y);
                }
                const float upperWidth=(antennaHigh.x-antennaLow.x)/std::max(.1f,framingBodyHigh.x-framingBodyLow.x);
                const float upperLength=(antennaHigh.y-antennaLow.y)/std::max(.1f,framingBodyHigh.y-framingBodyLow.y);
                antennaUpperAccessory=upperWidth>=0.f && upperLength>=0.f &&
                    std::min(upperWidth,upperLength)<.08f && std::max(upperWidth,upperLength)<.65f;
            }
            if (fullHeight>.5f && framingBodyHigh.z>low.z) {
                const float roofHeight=(framingBodyHigh.z-low.z)*.85f;
                const size_t bin=size_t(std::clamp(int(roofHeight/fullHeight*sections),0,int(sections-1)));
                roofBodyLength=std::max(0.f,sectionHigh[bin].y-sectionLow[bin].y);
            }

            if (fullHeight > .5f) {
                std::array<float,5> bodyLengths{};
                for (size_t i=0;i<bodyLengths.size();++i) {
                    const size_t bin=size_t((.25f+float(i)*.10f)*sections);
                    bodyLengths[i]=std::max(0.f,sectionHigh[bin].y-sectionLow[bin].y);
                }
                std::sort(bodyLengths.begin(),bodyLengths.end());
                middleBodyLength=bodyLengths[bodyLengths.size()/2];
            }
            // area weighting keeps densely subdivided antennas from dominating the body envelope
            framingTop = -1e9f;
            constexpr size_t bins = 128;
            std::array<double, bins> surface{};
            double totalArea = 0;
            const float height = high.z - low.z;
            if (height > .5f) {
                for (const auto& batch : batches) {
                    for (size_t i = 0; i + 2 < batch.vertices.size(); i += 3) {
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
                for (size_t i = 0; i < bins && totalArea > 0; ++i) {
                    accumulated += surface[i];
                    if (accumulated >= totalArea * .995) {
                        const float candidate = low.z + height * float(i + 1) / bins;
                        if (high.z - candidate > std::max(.4f, height * .15f)) {
                            framingTop = candidate;
                        }
                        break;
                    }
                }
            }
            std::array<float, cinematicComponentCount> best;
            best.fill(1.e30f);
            std::array<CinematicPoint, cinematicComponentCount> anchors{};
            for (const auto& b : batches) {
                if (b.component < 0 || b.component >= int(cinematicComponentCount)) {
                    continue;
                }
                const size_t c = size_t(b.component);
                for (size_t i = 0; i + 2 < b.vertices.size(); i += 3) {
                    auto point = [&](size_t k) {
                        const auto& p = b.vertices[i + k].p;
                        return CinematicPoint{p.x, p.y, p.z};
                    };
                    const auto closest = cinematicClosestPoint(cinematic.parts[c].anchor, point(0), point(1), point(2)),
                               delta = closest - cinematic.parts[c].anchor;
                    const float distance = cinematicDot(delta, delta);
                    if (distance < best[c]) {
                        best[c] = distance;
                        anchors[c] = closest;
                    }
                }
            }
            for (size_t i = 0; i < cinematicComponentCount; ++i) {
                if (cinematic.parts[i].present && best[i] < 1.e29f) {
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
        const bool rancherVariant = entry.id == 599 ||
            entry.modelKey == modelNameKey("copcarru") || entry.modelKey == modelNameKey("copcardsa");
        if (rancherVariant && mesh.bodyTop > mesh.low.z + .5f) {
            high.z = std::min(high.z, mesh.bodyTop);
        }
        if (mesh.framingTop > mesh.low.z + .5f) {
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
        const auto bank = [&](V3 value) {
            return V3{value.x * cosine + value.z * sine, value.y,
                      value.z * cosine - value.x * sine};
        };
        for (const auto& batch : source.batches) {
            result->batches.push_back(batch);
            auto& copy = result->batches.back();
            if (copy.texture) {
                copy.texture->AddRef();
            }
            if (copy.cleanTexture) {
                copy.cleanTexture->AddRef();
            }
            const int steering = batch.component - int(CinematicComponent::FrontLeftWheel);
            CinematicTransform turn;
            if (steering >= 0 && steering < 2 && source.bikeSteering[size_t(steering)].present) {
                const auto& fork = source.bikeSteering[size_t(steering)];
                // Facing +Y, the vehicle's right is +X. Orient the fork axis upward even
                // on models whose frame basis was authored with the opposite axis
                const auto axis = fork.axis.z < 0.f ? fork.axis * -1.f : fork.axis;
                constexpr float leftSteering = 26.f * pi / 180.f;
                turn = cinematicRotation(fork.pivot, axis, leftSteering);
            }
            for (auto& vertex : copy.vertices) {
                const auto position = turn.point({vertex.p.x, vertex.p.y, vertex.p.z});
                const auto normal = turn.vector({vertex.n.x, vertex.n.y, vertex.n.z});
                vertex.p = bank({position.x, position.y, position.z});
                vertex.n = bank({normal.x, normal.y, normal.z});
            }
        }
        result->bounds();
        return result;
    }

    struct ScreenVertex
    {
        float x, y, z, rhw;
        DWORD color;
        float u, v;
    };

    constexpr DWORD format = D3DFVF_XYZRHW | D3DFVF_DIFFUSE | D3DFVF_TEX1;

    inline float uiFade = 1.f;

    inline DWORD color(uint32_t rgb, float a = 1, float light = 1)
    {
        auto c = [&](int shift) {
            return DWORD(std::clamp(float((rgb >> shift) & 255) * light, 0.f, 255.f));
        };
        return (DWORD(std::clamp(a * uiFade, 0.f, 1.f) * 255) << 24) | (c(16) << 16) | (c(8) << 8) | c(0);
    }

    class Renderer
    {
        VehicleLogos logos;
        IconDictionary iconDictionary;
        IconDictionary shopArtworkDictionary;
        IconDictionary tutorialArtworkDictionary;
        std::map<std::wstring,VehicleLogos::Image> iconImages;
        BackgroundArtwork backgroundArtwork;
        ButtonArtwork buttonArtwork;
        VehicleLogos::Image shopLogo, shopStroke;
        bool shopStrokeTried = false;
        std::array<VehicleLogos::Image, 3> tutorialDemos{};
        std::array<bool, 3> tutorialDemoTried{};
        double tutorialLayoutBegan = -1.;
        Tutorial tutorialLayoutMode = Tutorial::None;
        float tutorialLayoutWidth = 760, tutorialLayoutHeight = 444;
        std::array<VehicleLogos::Image, 6> shopArtwork{};
        std::array<bool, 6> shopArtworkTried{};
        std::array<VehicleLogos::Image, 6> suppliedIcons{};
        std::array<bool, 6> suppliedIconsTried{};
        std::filesystem::path shopLogoPath, shopAssetRoot;
        bool shopLogoTried = false;
        std::vector<std::string> shopTaglineLines;
        float shopTaglineWidth = -1, shopTaglineSize = -1;
        int shopTaglineLanguage = -1;
        float lastShadowPhase = 0, lastShadowAngle = 0, lastShadowSize = 1;
        studioLighting::LightFrame studioLight{};
        float pearlLavenderWeight=0;
        bool useStudioShadow = false, staticMainShadow = false;
        float darkGrayShadowWeight = 0.f;
        float studioSurfaceWeight = 0.f;
        float prologueStyle = 0, hotPursuitStyle=0;
        float animatedShadowStyle() const { return std::max(prologueStyle,hotPursuitStyle); }
        uint32_t pursuitWall=0x234EA8,pursuitFloor=0xA5BBDD;
        StudioGradient studioGradient;
        StudioSurfaces studioSurfaces;
        PrologueSky prologueSky;
        uint64_t purchaseSubjectMesh=0;
        double purchaseSubjectStage=-1,purchaseSubjectBegan=-1;
        struct LiveryLayer {
            std::shared_ptr<void> texture;
            std::shared_ptr<const std::vector<std::shared_ptr<void>>> materials;

            bool operator==(const LiveryLayer& other) const
            {
                return texture == other.texture && materials == other.materials;
            }

            IDirect3DTexture9* at(size_t index, const Batch& batch, IDirect3DTexture9* stock) const
            {
                if (materials && index < materials->size() && (*materials)[index]) {
                    return static_cast<IDirect3DTexture9*>((*materials)[index].get());
                }
                return batch.remap && texture ? static_cast<IDirect3DTexture9*>(texture.get()) : stock;
            }
        };
        struct AppearanceBlend {
            int model = -1;
            double opened = -1, paintStarted = 0, liveryStarted = 0;
            Paint fromPaint, toPaint;
            LiveryLayer fromLivery, toLivery;
            uint64_t materialSource = 0;
        } appearance;
        uint64_t appearanceMesh = 0;
        float liveryBlend = 1;
        bool liveryBlendSupported = false;

        Paint appearancePaint(const Entry& entry, const Model& model, const Mesh* main)
        {
            constexpr double duration = .20;
            const Paint target = model.previewPaint(entry);
            const bool browsingExtras = model.page == Page::Extras;
            if (appearance.model != entry.id || appearance.opened != model.opened ||
                model.ui.cinematic.active || model.studioView.active || model.page == Page::Prize) {
                appearance = {};
                appearance.model = entry.id;
                appearance.opened = model.opened;
                appearance.fromPaint = appearance.toPaint = target;
            }
            const auto paintAt = [&] {
                Paint paint = appearance.toPaint;
                const float t = ease(float((model.clock - appearance.paintStarted) / duration));
                for (size_t i = 0; i < 4; ++i) {
                    paint.rgb[i] = studioViewBlend(appearance.fromPaint.rgb[i], paint.rgb[i], t);
                }
                return paint;
            };
            if (browsingExtras) {
                appearance.fromPaint = appearance.toPaint = target;
            } else if (!std::equal(std::begin(target.rgb), std::end(target.rgb), std::begin(appearance.toPaint.rgb))) {
                appearance.fromPaint = paintAt();
                appearance.toPaint = target;
                appearance.paintStarted = model.clock;
            }

            appearanceMesh = 0;
            if (main && !model.ui.cinematic.active && !model.studioView.active) {
                appearanceMesh = main->serial;
                if (appearance.materialSource != main->serial) {
                    if (appearance.fromLivery.materials) { appearance.fromLivery = {}; }
                    if (appearance.toLivery.materials) { appearance.toLivery = {}; }
                    appearance.materialSource = main->serial;
                }
                const bool wantsLivery = model.usesLivery() && model.livery > 0 && model.livery < model.liveries.size();
                LiveryLayer incoming{};
                if (wantsLivery) {
                    const auto& option = model.liveries[model.livery];
                    incoming.texture = option.appearanceTexture;
                    if (option.appearanceSource == main->serial) {
                        incoming.materials = option.appearanceMaterials;
                    }
                }
                if (browsingExtras) {
                    if (!wantsLivery || incoming.texture || incoming.materials) {
                        appearance.fromLivery = appearance.toLivery = std::move(incoming);
                    }
                } else if (model.clock - appearance.liveryStarted >= duration) {
                    appearance.fromLivery = appearance.toLivery;
                    if ((!wantsLivery || incoming.texture || incoming.materials) &&
                        !(incoming == appearance.toLivery)) {
                        appearance.toLivery = std::move(incoming);
                        appearance.liveryStarted = model.clock;
                    }
                }
                liveryBlend = browsingExtras ? 1.f : ease(float((model.clock - appearance.liveryStarted) / duration));
            } else {
                appearance.fromLivery = appearance.toLivery = {};
            }
            return paintAt();
        }
        int entryPreviewModel = -1;
        double entrySelectionStamp = -1., entrySessionStamp = -1., entryRenderableAt = -1.;
        uint32_t studioViewLightTint = 0xFFFFFF;
        std::vector<uint32_t> prizePixels;
        UINT prizeWidth = 0, prizeHeight = 0;
        IDirect3DTexture9* prizeTexture = nullptr;
        int prizeFontEm = 192, prizeFontCell = 256;
        PrivateFont fontAsset, prizeNameAsset, shopHeadingAsset, scriptTitleAsset, bikeTitleAsset;
        IDirect3DTexture9* scriptTitleFont = nullptr;
        IDirect3DTexture9* bikeTitleFont = nullptr;
        struct ModelFontAtlas {PrivateFont asset;IDirect3DTexture9* texture=nullptr;std::array<float,96> widths{};~ModelFontAtlas(){if(texture)texture->Release();}};
        std::map<std::string,std::unique_ptr<ModelFontAtlas>> modelFontAtlases;
        std::array<float, 96> scriptTitleWidths{}, bikeTitleWidths{};
        float footerMainAscent = .8f, footerDescriptionAscent = .8f;
        PrivateFont infoAsset;
        IDirect3DTexture9* infoFont = nullptr;
        std::array<float, 96> infoWidths{};
        IDirect3DTexture9* shopHeadingFont = nullptr;
        std::array<float, 96> shopHeadingWidths{};
        std::string footerText;
        double footerBegan = -1.;
        FooterHelpClock footerHelp;
        FocusDescriptionClock shopFooter;
        IDirect3DTexture9* shopSerifFont = nullptr;
        std::array<float, 96> shopSerifWidths{};
        IDirect3DTexture9* prizeNameFont = nullptr;
        std::array<float, 96> prizeNameWidths{};
        IDirect3DTexture9* flags = nullptr;
        IDirect3DTexture9* font = nullptr;
        int titleFontEm = 80, titleFontCell = 160;
        IDirect3DTexture9* titleFont = nullptr;
        std::array<float, 96> titleWidths{};
        bool titleFontAttempted = false;

        struct TextStyle
        {
            IDirect3DTexture9* texture;
            const std::array<float, 96>& advances;
            float em;
            float cell;
            float widthScale;
            float gutter = 0;
        };

        TextStyle textStyle(bool prize) const
        {
            if (prize) {
                return {prizeNameFont, prizeNameWidths, float(prizeFontEm), float(prizeFontCell), 1.08f};
            }
            return {font, widths, 29, 64, .90f};
        }
        IDirect3DSurface9* depth = nullptr;
        IDirect3DTexture9* target = nullptr;
        UINT tw = 0, th = 0;
        int targetAntialiasing = -1;
        PreviewAntialiasing antialiasing;
        IDirect3DTexture9* photoBackdrop=nullptr;
        UINT photoBackdropW=0,photoBackdropH=0;
        bool photoBackdropReady=false;
        double photoBackdropSession=-1;
        IDirect3DTexture9* uiBackdrop=nullptr;
        UINT uiBackdropW=0, uiBackdropH=0;
        float footerDrop=0;
        bool prologueLabels=false;
        double studioClock = 0;
        PreviewOcclusion occlusion;
        UnicodeText unicodeText;
        int occlusionQuality = 2;
        bool occlusionGeometry = false, occlusionGeometryOkay = true;
        IDirect3DTexture9* studioViewTarget = nullptr;
        IDirect3DTexture9* customStudioTexture = nullptr;
        std::filesystem::path customStudioPath;
        std::filesystem::path collectionPath;
        VehicleLogos::Image collectionLogo;
        bool collectionTried = false;
        std::string galleryTitle;
        bool customStudioLoadAttempted = false;
        IDirect3DSurface9* studioViewTargetSurface = nullptr;
        IDirect3DSurface9* studioViewDepth = nullptr;
        UINT studioViewTargetWidth = 0, studioViewTargetHeight = 0;

        struct OcclusionVertex { Vertex vertex; float cavity = 0; };

        struct CavityWork {
            struct Data {
                std::unique_ptr<CavityOcclusion> bake;
                std::atomic<bool> cancel{false},done{false},failed{false};
            };
            std::shared_ptr<Data> data=std::make_shared<Data>();
            std::future<void> worker;
            ~CavityWork(){data->cancel.store(true);if(worker.valid())worker.wait();}
            inline static std::atomic<int> active{0};
            void start(){
                if(worker.valid())return;
                if(active.fetch_add(1)>=2){active.fetch_sub(1);return;}
                const auto owned=data;
                try{worker=std::async(std::launch::async,[owned]{
                    try{owned->bake->finishParallel(owned->cancel);}
                    catch(...){owned->failed.store(true);}
                    active.fetch_sub(1);
                    if(!owned->cancel.load())owned->done.store(true,std::memory_order_release);
                });}catch(...){active.fetch_sub(1);data->failed.store(true);data->done.store(true,std::memory_order_release);}
            }
        };
        struct GpuMesh
        {
            bool cavityReady = false, cavityUnavailable = false;
            std::unique_ptr<CavityWork> cavityBake;
            std::array<float,9> bakePose{};
            uint64_t bakeFrame=0;
            double cavityBegan = -1;
            std::array<float, 9> cavityPose{}, observedPose{};
            uint64_t poseFrame = 0;
            IDirect3DVertexBuffer9* vb = nullptr;
            std::vector<UINT> starts;
            UINT count = 0;
            uint64_t used = 0;
        };

        std::unordered_map<uint64_t, GpuMesh> buffers;
        std::unique_ptr<Mesh> bikeDisplay;
        uint64_t bikeDisplaySource = 0;
        std::unique_ptr<Mesh> bikeExtrasFrame;
        uint64_t bikeExtrasFrameSource = 0;
        uint64_t frameSerial = 0;
        std::array<float, 96> widths{};
        std::map<std::pair<int, bool>, IDirect3DTexture9*> monitorButtons;
        IDirect3DTexture9* searchGlyph = nullptr;

        static D3DMATRIX identity()
        {
            D3DMATRIX m{};
            m._11 = m._22 = m._33 = m._44 = 1;
            return m;
        }

        void screen(IDirect3DDevice9* d)
        {
            d->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);
            d->SetSamplerState(0, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP);
            d->SetSamplerState(0, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);
            d->SetFVF(format);
            d->SetRenderState(D3DRS_LIGHTING, FALSE);
            d->SetRenderState(D3DRS_SPECULARENABLE, FALSE);
            d->SetRenderState(D3DRS_ALPHATESTENABLE, FALSE);
        }

        GpuMesh* upload(IDirect3DDevice9* d, const Mesh& m)
        {
            auto it = buffers.find(m.serial);
            if (it != buffers.end()) {
                it->second.used = frameSerial;
                return &it->second;
            }
            GpuMesh g;
            size_t count = 0;
            for (const auto& b : m.batches) {
                g.starts.push_back(UINT(count));
                count += b.vertices.size();
            }
            if (!count || count > 360000) {
                return nullptr;
            }
            g.count = UINT(count);
            g.used = frameSerial;
            D3DDEVICE_CREATION_PARAMETERS cp{};
            d->GetCreationParameters(&cp);
            DWORD usage = D3DUSAGE_WRITEONLY;
            if (cp.BehaviorFlags & D3DCREATE_SOFTWARE_VERTEXPROCESSING) {
                usage |= D3DUSAGE_SOFTWAREPROCESSING;
            }
            if (FAILED(d->CreateVertexBuffer(UINT(count * sizeof(OcclusionVertex)),
                                             usage,
                                             D3DFVF_XYZ | D3DFVF_NORMAL | D3DFVF_TEX1,
                                             D3DPOOL_MANAGED,
                                             &g.vb,
                                             nullptr))) {
                return nullptr;
            }
            void* data = nullptr;
            if (FAILED(g.vb->Lock(0, 0, &data, 0))) {
                g.vb->Release();
                return nullptr;
            }
            auto* out = static_cast<OcclusionVertex*>(data);
            for (const auto& b : m.batches) {
                for (const auto& v : b.vertices) { *out++ = {v, 0}; }
            }
            g.vb->Unlock();
            ++uploads;
            while (buffers.size() >= 24) {
                auto old = std::min_element(buffers.begin(), buffers.end(), [](const auto& a, const auto& b) {
                    return a.second.used < b.second.used;
                });
                old->second.vb->Release();
                buffers.erase(old);
            }
            return &buffers.emplace(m.serial, std::move(g)).first->second;
        }

        bool prepareCavity(IDirect3DDevice9* d, const Mesh& mesh, GpuMesh& gpu,
                           const CinematicVehicleState* vehicle, float rideHeight, double budget=0)
        {
            (void)d;
            if (gpu.cavityUnavailable) { return false; }
            std::array<float, 9> pose{};
            if (vehicle) {
                std::copy(vehicle->doors.begin(), vehicle->doors.end(), pose.begin());
                pose[6] = vehicle->steering;
                pose[7] = vehicle->rearSteering;
            }
            pose[8] = rideHeight;
            if (gpu.cavityReady && gpu.cavityPose == pose) {
                if(studioClock<gpu.cavityBegan) gpu.cavityBegan=studioClock-.18;
                return true;
            }
            if (gpu.observedPose != pose) {
                gpu.observedPose = pose;
                gpu.poseFrame = frameSerial;
                if(vehicle || rideHeight!=0.f)return false;
            }
            if ((vehicle || rideHeight!=0.f) && frameSerial - gpu.poseFrame < 2) { return false; }
            try {
                if (!gpu.cavityBake || gpu.bakePose != pose) {
                    gpu.cavityBake = std::make_unique<CavityWork>();
                    gpu.cavityBake->data->bake = std::make_unique<CavityOcclusion>(mesh, [&](int component) {
                        auto part = cinematicPartTransform(mesh.cinematic, vehicle, component);
                        if (component < int(CinematicComponent::FrontLeftWheel)) { part.position.z += rideHeight; }
                        return part;
                    });
                    gpu.cavityBake->start();
                    gpu.bakePose = pose;
                }
                gpu.cavityBake->start();
                gpu.bakeFrame=frameSerial;
                (void)budget;
            } catch (const std::bad_alloc&) {
                gpu.cavityUnavailable = true;
                gpu.cavityBake.reset();
                return false;
            }
            if (!gpu.cavityBake->data->done.load(std::memory_order_acquire)) { return false; }
            if(gpu.cavityBake->data->failed.load()){gpu.cavityUnavailable=true;gpu.cavityBake.reset();return false;}
            void* data = nullptr;
            if (FAILED(gpu.vb->Lock(0, 0, &data, 0))) { return false; }
            auto* vertices = static_cast<OcclusionVertex*>(data);
            for (size_t i = 0; i < gpu.cavityBake->data->bake->values.size(); ++i) {
                vertices[i].cavity = gpu.cavityBake->data->bake->values[i];
            }
            const bool okay = SUCCEEDED(gpu.vb->Unlock());
            gpu.cavityReady = okay;
            gpu.cavityBegan = studioClock;
            gpu.cavityPose = pose;
            gpu.cavityBake.reset();
            return okay;
        }

        void transforms(IDirect3DDevice9* d, const Camera& c, const D3DMATRIX& world)
        {
            D3DMATRIX view = identity(), projection{};
            view._11 = c.right.x;
            view._21 = c.right.y;
            view._31 = c.right.z;
            view._41 = -dot(c.eye, c.right);
            view._12 = c.up.x;
            view._22 = c.up.y;
            view._32 = c.up.z;
            view._42 = -dot(c.eye, c.up);
            view._13 = c.forward.x;
            view._23 = c.forward.y;
            view._33 = c.forward.z;
            view._43 = -dot(c.eye, c.forward);
            projection._11 = 2 * c.focal / c.w;
            projection._31 = 2 * c.offsetX / c.w;
            projection._22 = 2 * c.focal / c.h;
            projection._32 = 1 - 2 * c.cy / c.h;
            projection._33 = 1;
            projection._34 = 1;
            projection._43 = -.1f;
            d->SetTransform(D3DTS_WORLD, &world);
            d->SetTransform(D3DTS_VIEW, &view);
            d->SetTransform(D3DTS_PROJECTION, &projection);
        }

        void ownedState(IDirect3DDevice9* d)
        {
            d->SetStreamSourceFreq(0, 1);
            d->SetRenderState(D3DRS_MULTISAMPLEMASK, 0xFFFFFFFF);
            d->SetRenderState(D3DRS_ZFUNC, D3DCMP_LESSEQUAL);
            d->SetRenderState(D3DRS_SHADEMODE, D3DSHADE_GOURAUD);
            d->SetRenderState(D3DRS_FILLMODE, D3DFILL_SOLID);
            d->SetRenderState(D3DRS_STENCILENABLE, FALSE);
            d->SetRenderState(D3DRS_TWOSIDEDSTENCILMODE, FALSE);
            d->SetRenderState(D3DRS_CLIPPLANEENABLE, 0);
            d->SetRenderState(D3DRS_CLIPPING, TRUE);
            d->SetRenderState(D3DRS_VERTEXBLEND, D3DVBF_DISABLE);
            d->SetRenderState(D3DRS_INDEXEDVERTEXBLENDENABLE, FALSE);
            d->SetRenderState(D3DRS_POINTSPRITEENABLE, FALSE);
            d->SetRenderState(D3DRS_WRAP0, 0);
            d->SetRenderState(D3DRS_DEPTHBIAS, 0);
            d->SetRenderState(D3DRS_SLOPESCALEDEPTHBIAS, 0);
            d->SetRenderState(D3DRS_NORMALIZENORMALS, TRUE);
            d->SetRenderState(D3DRS_COLORVERTEX, FALSE);
            d->SetRenderState(D3DRS_DIFFUSEMATERIALSOURCE, D3DMCS_MATERIAL);
            d->SetRenderState(D3DRS_SPECULARMATERIALSOURCE, D3DMCS_MATERIAL);
            d->SetRenderState(D3DRS_AMBIENTMATERIALSOURCE, D3DMCS_MATERIAL);
            d->SetRenderState(D3DRS_EMISSIVEMATERIALSOURCE, D3DMCS_MATERIAL);
            d->SetRenderState(D3DRS_LOCALVIEWER, TRUE);
            d->SetRenderState(D3DRS_AMBIENT, 0xFF6B6B6B);
            D3DCAPS9 caps{};
            d->GetDeviceCaps(&caps);
            for (DWORD i = 0; i < caps.MaxActiveLights; ++i) {
                d->LightEnable(i, FALSE);
            }
            d->SetTextureStageState(0, D3DTSS_RESULTARG, D3DTA_CURRENT);
            d->SetSamplerState(0, D3DSAMP_MAXMIPLEVEL, 0);
            d->SetSamplerState(0, D3DSAMP_MIPMAPLODBIAS, 0);
            d->SetTextureStageState(0, D3DTSS_TEXCOORDINDEX, 0);
            d->SetTextureStageState(0, D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_DISABLE);
            d->SetTextureStageState(1, D3DTSS_ALPHAOP, D3DTOP_DISABLE);
        }

        void disc(IDirect3DDevice9* d, float x, float y, float radius, float scale, uint32_t rgb, float alpha = 1)
        {
            screen(d);
            ScreenVertex v[50]{};
            v[0] = {x, y, 0, 1, color(rgb, alpha), 0, 0};
            for (int i = 0; i <= 48; ++i) {
                float a = i * 2 * pi / 48;
                v[i + 1] = {x + std::cos(a) * radius * scale,
                            y + std::sin(a) * radius * .78f * scale,
                            0, 1, color(rgb, alpha), 0, 0};
            }
            d->SetTexture(0, nullptr);
            d->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_SELECTARG2);
            d->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG2);
            d->DrawPrimitiveUP(D3DPT_TRIANGLEFAN, 48, v, sizeof(ScreenVertex));
            ++drawCalls;
        }

        void flagsCreate(IDirect3DDevice9* d)
        {
            if (flags) {
                return;
            }
            if (FAILED(d->CreateTexture(
                    UINT(16 * 128), UINT(((countryCount+15)/16)*128), 1, 0, D3DFMT_A8R8G8B8, D3DPOOL_MANAGED, &flags, nullptr))) {
                return;
            }
            D3DLOCKED_RECT l{};
            if (FAILED(flags->LockRect(0, &l, nullptr, 0))) {
                flags->Release();
                flags = nullptr;
                return;
            }
            for (int n = 0; n < int(countryCount); ++n) {
#ifndef GT4_ICON_EXPORT
                const std::string key=countryKeys[size_t(n)];
                std::string name=n==1?"usa":key=="UnitedKingdom"?"uk":key;
                for(char& ch:name) ch=char(std::tolower(static_cast<unsigned char>(ch)));
                const std::string filename=n>=int(builtInCountryCount)?"flag-custom"+std::to_string(n-int(builtInCountryCount)+1)+".png":"flag-"+name+".png";
                auto& png=iconImage(d,std::wstring(filename.begin(),filename.end()).c_str());
                D3DLOCKED_RECT source{};
                if(png.texture && png.width==128 && png.height==128 &&
                   SUCCEEDED(png.texture->LockRect(0,&source,nullptr,D3DLOCK_READONLY))) {
                    for(unsigned y=0;y<128;++y) std::memcpy(
                        static_cast<uint8_t*>(l.pBits)+(y+(n/16)*128)*l.Pitch+(n%16)*128*4,
                        static_cast<const uint8_t*>(source.pBits)+y*source.Pitch,128*4);
                    png.texture->UnlockRect(0);
                    continue;
                }
#endif
                for (int y = 0; y < 128; ++y) {
                    for (int x = 0; x < 128; ++x) {
                        uint32_t out = flagPixel(Country(n), x, y, 128);
                        reinterpret_cast<uint32_t*>(static_cast<uint8_t*>(l.pBits) + (y+(n/16)*128) * l.Pitch)[(n%16) * 128 + x] = out;
                    }
                }
            }
            flags->UnlockRect(0);
        }

        void marker(IDirect3DDevice9* d, float x, float y, float scale, float alpha)
        {
#ifndef GT4_ICON_EXPORT
            if(pngIcon(d,L"thumbnail-arrow.png",{x-16*scale,y-16*scale,32*scale,32*scale},alpha)) return;
#endif
            if (alpha <= .002f) {
                return;
            }
            screen(d);
            d->SetTexture(0, nullptr);
            d->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_SELECTARG2);
            d->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG2);
            auto point = [&](size_t i, float expand, float opacity) {
                const auto p = thumbnailPeak[i];
                const float shade = i == 0 ? .93f : (i == 1 || i == 4) ? .85f : .47f;
                return ScreenVertex{x + p.x * scale * expand,
                                    y + p.y * scale * expand,
                                    0,
                                    1,
                                    color(0xF1F3F4, alpha * opacity, shade),
                                    0,
                                    0};
            };
            for (size_t i = 0; i < thumbnailPeak.size(); ++i) {
                const size_t j = (i + 1) % thumbnailPeak.size();
                const auto a = point(i, 1, 1), b = point(j, 1, 1), c = point(i, 1.09f, 0), e = point(j, 1.09f, 0);
                const ScreenVertex edge[] = {a, b, c, c, b, e};
                d->DrawPrimitiveUP(D3DPT_TRIANGLELIST, 2, edge, sizeof(ScreenVertex));
                ++drawCalls;
            }
            const ScreenVertex fill[] = {point(0, 1, 1),
                                         point(1, 1, 1),
                                         point(2, 1, 1),
                                         point(0, 1, 1),
                                         point(2, 1, 1),
                                         point(3, 1, 1),
                                         point(0, 1, 1),
                                         point(3, 1, 1),
                                         point(4, 1, 1)};
            d->DrawPrimitiveUP(D3DPT_TRIANGLELIST, 3, fill, sizeof(ScreenVertex));
            ++drawCalls;
        }

#include "UserInterface/FontAtlas.inl"

        bool allocate(IDirect3DDevice9* d, UINT w, UINT h, int quality = 0)
        {
            if (target && tw == w && th == h && targetAntialiasing == quality &&
                !(antialiasing.surface && antialiasing.rejectedQuality == quality)) {
                return true;
            }
            releaseTarget();
            if (FAILED(d->CreateTexture(
                    w, h, 1, D3DUSAGE_RENDERTARGET, D3DFMT_A8R8G8B8, D3DPOOL_DEFAULT, &target, nullptr))) {
                return false;
            }
            if (!antialiasing.create(d, w, h, quality, depth) && FAILED(
                    d->CreateDepthStencilSurface(w, h, D3DFMT_D24S8, D3DMULTISAMPLE_NONE, 0, TRUE, &depth, nullptr))) {
                releaseTarget();
                return false;
            }
            tw = w;
            th = h;
            targetAntialiasing = quality;
            return true;
        }

        void releaseTarget()
        {
            releaseStudioViewTarget();
            releaseCustomStudio();
            if (target) {
                target->Release();
            }
            if (depth) {
                depth->Release();
            }
            target = nullptr;
            depth = nullptr;
            antialiasing.reset();
            tw = th = 0;
            targetAntialiasing = -1;
        }

    public:
#include "UserInterface/UIIconAssets.inl"
#include "UserInterface/ButtonArtworkRenderer.inl"
#include "UserInterface/IconExport.inl"

        std::array<unsigned, 4> qualityResources() const
        {
            return {antialiasing.samples, occlusion.width, occlusion.height, unsigned(occlusion.unavailable)};
        }

        uint64_t triangles = 0, drawCalls = 0, uploads = 0;
#ifdef BODY_REVIEW
        unsigned pointerDraws = 0, extrasPanelDraws = 0;
        std::array<DWORD,12> photoEntryStates{};
        void backgroundArtworkForReview(const std::filesystem::path& path) { backgroundArtwork.setPath(path); }
        void buttonArtworkForReview(const std::filesystem::path& path) { buttonArtwork.setPath(path); }
#endif
        bool lastDraw = false;
        double cpuMs = 0;
        float lightPhase = 0, cursorFeedback = 0;
        bool studioEnvironmentAvailable = true;
        unsigned reflectionContext=~0u;
        int mainReflectionQuality = 3;
        int mainEnvironmentRequested = -1;
        unsigned mainEnvironmentResolution = 0;
        bool mainEnvironmentUnavailable = false;
        bool mainReflectionActive = false;
        nativeStudio::EnvironmentMap<IDirect3DDevice9, IDirect3DCubeTexture9, IDirect3DTexture9,
                                     IDirect3DSurface9, IDirect3DStateBlock9, false> mainEnvironment;

        nativeStudio::EnvironmentMap<IDirect3DDevice9,
                                     IDirect3DCubeTexture9,
                                     IDirect3DTexture9,
                                     IDirect3DSurface9,
                                     IDirect3DStateBlock9,
                                     false> studioEnvironment{false};
        float studioZoom = 1.15f;

        void setGalleryBrand(const std::filesystem::path& root, int gallery, const char* title)
        {
            if (collectionLogo.texture) { collectionLogo.texture->Release(); collectionLogo = {}; }
            collectionTried = false;
            galleryTitle = gallery ? title : "";
            constexpr int slots[]{0,1,3,6,4,2,5};
            collectionPath=gallery?assetPath(root/L"logos"/(L"dealership-"+std::to_wstring(slots[gallery])+L".png")):assetPath(root/L"showroom/collection.png");
            if(!gallery&&!std::filesystem::exists(collectionPath))collectionPath=assetPath(root/L"collection.png");
        }

        void setShopLogo(const std::filesystem::path& path)
        {
            shopAssetRoot=path.extension()==L".txd"?path.parent_path():path.parent_path().parent_path();
            backgroundArtwork.setPath(assetPath(shopAssetRoot/L"backgrounds.txd"));
            buttonArtwork.setPath(assetPath(shopAssetRoot/L"buttons.txd"));
            shopLogoPath = assetPath(shopAssetRoot/L"transfender.txd");
            shopHeadingAsset.load((shopAssetRoot / L"fonts/Kalam-Bold.ttf").wstring(), L"Kalam");
            scriptTitleAsset.load((shopAssetRoot / L"fonts/Damion-Regular.ttf").wstring(),
                                  L"Damion", FW_NORMAL);
            bikeTitleAsset.load((shopAssetRoot / L"fonts/RacingSansOne-Regular.ttf").wstring(),
                                L"Racing Sans One", FW_NORMAL);
        }

#include "UserInterface/LogoAssets.inl"

        void releaseTransientTargets()
        {
            releaseTarget();
        }

        void releaseStudioEnvironment()
        {
            studioEnvironment.reset();
            mainEnvironment.reset();
            mainEnvironmentRequested = -1;
            mainEnvironmentUnavailable = false;
            studioEnvironmentAvailable = true;
        }

        int resultFontResolution() const
        {
            return prizeFontEm;
        }

        bool uiTextReady() const
        {
            return font && prizeNameFont;
        }

        float shadowPhase() const
        {
            return lastShadowPhase;
        }

        float shadowCasterAngle() const
        {
            return lastShadowAngle;
        }

        float shadowCasterScale() const
        {
            return lastShadowSize;
        }

        bool loadPrize(const std::wstring& path)
        {
            if(std::filesystem::path(path).extension()==L".txd") {
                IconDictionary dictionary;unsigned w=0,h=0;std::vector<uint32_t> pixels;
                if(!dictionary.pixels(std::filesystem::path(path),"congratulations",w,h,pixels) ||
                   uint64_t(w)*h>4194304)return false;
                prizePixels=std::move(pixels);prizeWidth=w;prizeHeight=h;
                if(prizeTexture)prizeTexture->Release();prizeTexture=nullptr;return true;
            }
            std::ifstream input(std::filesystem::path(path), std::ios::binary | std::ios::ate);
            if (!input) {
                return false;
            }
            const auto length = input.tellg();
            input.seekg(0);
            uint32_t w = 0, h = 0;
            input.read(reinterpret_cast<char*>(&w), 4);
            input.read(reinterpret_cast<char*>(&h), 4);
            if (!input || !w || !h || w > 4096 || h > 4096 || uint64_t(w) * h > 4194304 ||
                uint64_t(length) != 8 + uint64_t(w) * h * 4) {
                return false;
            }
            std::vector<uint32_t> pixels(size_t(w) * h);
            input.read(reinterpret_cast<char*>(pixels.data()), std::streamsize(pixels.size() * 4));
            if (!input) {
                return false;
            }
            prizePixels = std::move(pixels);
            prizeWidth = w;
            prizeHeight = h;
            if (prizeTexture) {
                prizeTexture->Release();
            }
            prizeTexture = nullptr;
            return true;
        }

        bool prizeAssetReady() const
        {
            return !prizePixels.empty();
        }

#include "UserInterface/FontRenderer.inl"

        ~Renderer()
        {
            reset();
        }

        void reset()
        {
            modelFontAtlases.clear();
            presentationWidth = presentationHeight = 0;
            bikeDisplay.reset();
            bikeDisplaySource = 0;
            bikeExtrasFrame.reset();
            bikeExtrasFrameSource = 0;
            antialiasing.rejectedQuality = -1;
            if(photoBackdrop){photoBackdrop->Release();photoBackdrop=nullptr;}
            photoBackdropReady=false;photoBackdropSession=-1;
            if(uiBackdrop) { uiBackdrop->Release(); uiBackdrop=nullptr; }
            occlusion.reset();
            studioGradient.reset();
            studioSurfaces.reset();
            backgroundArtwork.reset();
            buttonArtwork.reset();
            shopArtworkDictionary.reset();
            tutorialArtworkDictionary.reset();
            prologueSky.reset();
            purchaseSubjectMesh=0;purchaseSubjectStage=purchaseSubjectBegan=-1;
            appearance = {};
            appearanceMesh = 0;
            entryPreviewModel = -1;
            entrySelectionStamp = entrySessionStamp = entryRenderableAt = -1.;
            unicodeText.reset();
            releaseStudioEnvironment();
            logos.reset();
            if (collectionLogo.texture) {
                collectionLogo.texture->Release();
                collectionLogo = {};
            }
            collectionTried = false;
            if (shopHeadingFont) {
                shopHeadingFont->Release();
                shopHeadingFont = nullptr;
            }
            if (shopStroke.texture) {
                shopStroke.texture->Release();
                shopStroke = {};
            }
            shopStrokeTried = false;
            shopTaglineLines.clear();
            footerText.clear();
            footerBegan = -1.;
            footerHelp = {};
            shopFooter = {};
            if (infoFont) {
                infoFont->Release();
                infoFont = nullptr;
            }
            if (shopSerifFont) {
                shopSerifFont->Release();
                shopSerifFont = nullptr;
            }
            if (shopLogo.texture) {
                shopLogo.texture->Release();
                shopLogo = {};
            }
            for (auto& image : shopArtwork) {
                if (image.texture) {
                    image.texture->Release();
                    image = {};
                }
            }
            shopArtworkTried.fill(false);
            for (auto& image : suppliedIcons) {
                if (image.texture) {
                    image.texture->Release();
                    image = {};
                }
            }
            suppliedIconsTried.fill(false);
            for(auto& item:iconImages) if(item.second.texture) item.second.texture->Release();
            iconImages.clear();
            for (auto& demo : tutorialDemos) {
                if (demo.texture) { demo.texture->Release(); }
                demo = {};
            }
            tutorialDemoTried.fill(false);
            shopLogoTried = false;
            for (auto& b : monitorButtons) {
                b.second->Release();
            }
            monitorButtons.clear();
            if (searchGlyph) {
                searchGlyph->Release();
                searchGlyph = nullptr;
            }
            if (prizeNameFont) {
                prizeNameFont->Release();
            }
            prizeNameFont = nullptr;
            if (prizeTexture) {
                prizeTexture->Release();
            }
            prizeTexture = nullptr;
            for (auto& b : buffers) {
                if (b.second.vb) {
                    b.second.vb->Release();
                }
            }
            buffers.clear();
            releaseTarget();
            if (font) {
                font->Release();
            }
            font = nullptr;
            releaseTitleFont();
            if (flags) {
                flags->Release();
            }
            flags = nullptr;
        }

#include "UserInterface/InformationRenderer.inl"
#include "Dealership/PurchaseRenderer.inl"

        bool rect(IDirect3DDevice9* d,
                  float x,
                  float y,
                  float w,
                  float h,
                  DWORD col,
                  IDirect3DTexture9* texture = nullptr,
                  float u0 = 0,
                  float v0 = 0,
                  float u1 = 1,
                  float v1 = 1)
        {
            screen(d);
            const ScreenVertex v[] = {{x - .5f, y - .5f, 0, 1, col, u0, v0},
                                      {x + w - .5f, y - .5f, 0, 1, col, u1, v0},
                                      {x + w - .5f, y + h - .5f, 0, 1, col, u1, v1},
                                      {x - .5f, y + h - .5f, 0, 1, col, u0, v1}};
            d->SetTexture(0, texture);
            d->SetTextureStageState(0, D3DTSS_COLOROP, texture ? D3DTOP_MODULATE : D3DTOP_SELECTARG2);
            d->SetTextureStageState(0, D3DTSS_ALPHAOP, texture ? D3DTOP_MODULATE : D3DTOP_SELECTARG2);
            const bool drawn = SUCCEEDED(d->DrawPrimitiveUP(D3DPT_TRIANGLEFAN, 2, v, sizeof(ScreenVertex)));
            ++drawCalls;
            return drawn;
        }

        void roundedRectangle(IDirect3DDevice9* device, float x, float y, float width, float height,
                              float radius, DWORD ink)
        {
            screen(device);
            device->SetTexture(0, nullptr);
            device->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_SELECTARG2);
            device->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG2);
            radius = std::clamp(radius, 0.f, std::min(width, height) * .5f);
            std::array<ScreenVertex, 54> vertices{};
            vertices[0] = {x + width * .5f, y + height * .5f, 0, 1, ink, 0, 0};
            size_t count = 1;
            for (int corner = 0; corner < 4; ++corner) {
                const float cx = x + (corner == 0 || corner == 3 ? radius : width - radius);
                const float cy = y + (corner < 2 ? radius : height - radius);
                for (int step = 0; step <= 12; ++step) {
                    const float angle = (-pi + corner * pi * .5f) + step * pi / 24;
                    vertices[count++] = {cx + std::cos(angle) * radius, cy + std::sin(angle) * radius,
                                         0, 1, ink, 0, 0};
                }
            }
            vertices[count++] = vertices[1];
            device->DrawPrimitiveUP(D3DPT_TRIANGLEFAN, UINT(count - 2), vertices.data(), sizeof(ScreenVertex));
            ++drawCalls;
        }

#include "UserInterface/TextAndFooter.inl"

        static float cloudNoise(float x, float y)
        {
            const auto hash = [](int x, int y) {
                uint32_t value = uint32_t(x & 255) * 0x8DA6B343u ^ uint32_t(y) * 0xD8163841u;
                value ^= value >> 15;
                value *= 0x85EBCA6Bu;
                return float((value ^ (value >> 13)) & 65535u) / 65535.f;
            };
            const int ix = int(std::floor(x)), iy = int(std::floor(y));
            const float u = ease(x - ix), v = ease(y - iy);
            const float top = hash(ix, iy) * (1 - u) + hash(ix + 1, iy) * u;
            const float bottom = hash(ix, iy + 1) * (1 - u) + hash(ix + 1, iy + 1) * u;
            return top * (1 - v) + bottom * v;
        }

        static std::array<float, 3> prologueBackdrop(float u, float v, float drift, float evolution)
        {
            const float x = u * 7.2f + drift, y = v * 9.4f;
            const float warp = cloudNoise(x * .61f, y * .75f);
            const float warpedY = y + warp * 1.3f;
            const float density = .50f * cloudNoise(x + warpedY * .22f, warpedY - x * .17f) +
                .27f * cloudNoise(x * 1.7f - warpedY * .90f + evolution, warpedY * 1.7f + x * .90f) +
                .16f * cloudNoise(x * 2.9f + warpedY * 2.4f, warpedY * 2.9f - x * 2.4f) +
                .07f * cloudNoise(x * 6.f - warpedY * 3.3f, warpedY * 6.f + x * 3.3f);
            const float cloud = ease((density - .27f) / .47f);
            const float cap = 1.f - ease((v - .22f) / .34f);
            const float horizon = .56f + .015f * (u - .5f) * (u - .5f);
            const float floor = ease((v - horizon) / .12f);
            const float deck = floor * (1.f - ease((v - .69f) / .29f));
            const float side = (u - .5f) * 2.f;
            const float floorLight = deck * (18.f + 48.f * std::exp(-side * side * 2.2f));
            const float wall = (1.f - floor) * (18.f + cap * (25.f + 163.f * cloud));
            return {6.f + wall * .87f + floorLight * .88f,
                    7.f + wall * .97f + floorLight * .96f,
                    9.f + wall * 1.08f + floorLight * 1.04f};
        }

#include "UserInterface/PrologueSelection.inl"

        void studio(IDirect3DDevice9* d, const Camera& cam, double seconds,
                    std::array<float, studioBackgroundCount> backdrop = {1}, bool wallTexture = true, float opacity = 1.f, BackdropTransform transform={})
        {
            pearlLavenderWeight=backdrop[PearlLavenderBackground]*(1.f-prologueStyle);
            studioLight = studioLighting::frame(seconds + 16.);
            studioLight.shadowX+=(.10f-studioLight.shadowX)*pearlLavenderWeight;
            studioLight.shadowY+=(.08f-studioLight.shadowY)*pearlLavenderWeight;
            useStudioShadow = true;

            float x = 0, floorY = 0, z = 0, rhw = 0;
            const bool floorVisible = cam.project({0, 0, 0}, x, floorY, z, rhw);
            if(hotPursuitStyle>.999f) {
                if(prologueSky.drawVapor(d,cam.w,cam.h,float(seconds),pursuitWall,pursuitFloor,x/cam.w,floorY/cam.h,opacity,transform))return;
            }
            const float floorShift = floorVisible ? std::clamp(floorY / cam.h - .56f, -.12f, .12f) : 0.f;
            const float nearDrift = float(std::fmod(seconds * .2057, 1.));
            const float farDrift = float(std::fmod(seconds * .1492, 1.));
            const float cloudEvolution = float(std::fmod(seconds * .037, 1.));
            bool cloudLayer = prologueStyle > 0.f && prologueSky.available(d, nearDrift, farDrift, cloudEvolution);
            const float cloudOpacity = opacity * prologueStyle;
            const auto drawPrologue = [&] {
                if (!prologueSky.draw(d, cam.w, cam.h, floorShift, cloudOpacity,transform)) {
                    return false;
                }
                triangles += 2;
                ++drawCalls;
                return true;
            };
            if (cloudLayer && prologueStyle == 1.f) {
                if (drawPrologue()) { return; }
                cloudLayer = false;
            }
            // Account for the next layer's blend so the entry fade keeps the same total opacity
            const float opacityBelowCloud = cloudLayer ? (opacity - cloudOpacity) / (1.f - cloudOpacity) : opacity;
            float shaderWeight = 0.f;
            for (int index = DarkGrayBackground; index < studioBackgroundCount; ++index) {
                shaderWeight += backdrop[size_t(index)];
            }
            shaderWeight = std::clamp(shaderWeight, 0.f, 1.f);
            const bool useSurfaces = shaderWeight > .0001f && studioSurfaces.available(d);
            if (!useSurfaces) {
                backdrop[0] += shaderWeight - backdrop[DarkGrayBackground];
            }
            // Composite weighted backgrounds without dimming the scene during a transition
            float uncovered = 1.f;
            std::array<float, studioBackgroundCount> surfaceAlpha{};
            if (useSurfaces) {
                for (int index = studioBackgroundCount - 1; index >= DarkGrayBackground; --index) {
                    const float layerWeight = backdrop[size_t(index)] * opacityBelowCloud;
                    surfaceAlpha[size_t(index)] = uncovered > 0.f ? std::clamp(layerWeight / uncovered, 0.f, 1.f) : 0.f;
                    uncovered = std::max(0.f, uncovered - layerWeight);
                }
            }
            const float legacyWeight = useSurfaces ? 1.f - shaderWeight : 1.f;
            const float baseOpacity = uncovered > 0.f ? std::clamp(opacityBelowCloud * legacyWeight / uncovered, 0.f, 1.f) : 0.f;
            if (useSurfaces && legacyWeight > .0001f) {
                for (int index = 0; index < DarkGrayBackground; ++index) {
                    backdrop[size_t(index)] /= legacyWeight;
                }
            }
            const float pearlBasis[]{cam.forward.x,cam.forward.y,cam.forward.z,0,cam.right.x,cam.right.y,cam.right.z,0,cam.up.x,cam.up.y,cam.up.z,0};
            const auto finishBackdrop = [&] {
                for (int index = DarkGrayBackground; index < studioBackgroundCount; ++index) {
                    const float alpha = surfaceAlpha[size_t(index)];

                    const float shift=index>=IndustrialGarageBackground && floorVisible?floorY/cam.h-.56f:floorShift;
                    const bool edited=alpha>0.f && wallTexture &&
                        backgroundArtwork.draw(d,cam.w,cam.h,index,.56f+shift,alpha,frameSerial,transform);
                    if (alpha > 0.f && (edited || studioSurfaces.draw(d, cam.w, cam.h, index - StaticBackground,
                                                           shift, seconds, alpha, wallTexture, pearlBasis,transform))) {
                        triangles += 2;
                        ++drawCalls;
                    }
                }
                if (cloudLayer) { drawPrologue(); }
                if(hotPursuitStyle>0)prologueSky.drawVapor(d,cam.w,cam.h,float(seconds),pursuitWall,pursuitFloor,x/cam.w,floorY/cam.h,opacity*hotPursuitStyle,transform);
            };
            if (baseOpacity <= .0001f) {
                finishBackdrop();
                return;
            }
            if (wallTexture && (prologueStyle == 0.f || cloudLayer) && backdrop[0] >= .9999f &&
                studioGradient.drawLookup(d, cam.w, cam.h, floorShift, studioLight, baseOpacity,transform)) {
                triangles += 2;
                ++drawCalls;
                finishBackdrop();
                return;
            }
            constexpr int columns = 64;
            constexpr int rows = 48;
            constexpr int stride = columns + 1;
            static constexpr auto indices = [] {
                std::array<uint16_t, columns * rows * 6> result{};
                size_t index = 0;
                for (int row = 0; row < rows; ++row) {
                    for (int column = 0; column < columns; ++column) {
                        const auto a = uint16_t(row * stride + column);
                        const auto b = uint16_t(a + 1);
                        const auto c = uint16_t(b + stride);
                        const auto e = uint16_t(a + stride);
                        result[index++] = a;
                        result[index++] = b;
                        result[index++] = c;
                        result[index++] = a;
                        result[index++] = c;
                        result[index++] = e;
                    }
                }
                return result;
            }();

            struct GradientVertex { float x, y, z, rhw, r, g, b; };
            std::array<GradientVertex, stride * (rows + 1)> vertices{};
            for (int row = 0; row <= rows; ++row) {
                const float v = float(row) / rows;
                for (int column = 0; column <= columns; ++column) {
                    const float screenU = float(column) / columns;
                    const auto uv=transform.map(screenU,v,cam.w,cam.h);const float u=uv[0],sampleV=uv[1];
                    std::array<float, 3> rgb{};
                    for (int style = 0; style < 3; ++style) {
                        if (backdrop[size_t(style)] <= 0) {
                            continue;
                        }
                        const auto shade = studioLighting::backdrop(style, u, sampleV - floorShift, studioLight,
                                                                    wallTexture);
                        for (size_t channel = 0; channel < rgb.size(); ++channel) {
                            rgb[channel] += shade[channel] * backdrop[size_t(style)];
                        }
                    }
                    if (prologueStyle > 0.f && !cloudLayer) {
                        const auto sky = prologueBackdrop(u, sampleV, float(std::fmod(seconds * .82, 256.)),
                                                         float(2.5 * std::sin(seconds * .22)));
                        for (size_t i = 0; i < rgb.size(); ++i) {
                            rgb[i] += (sky[i] - rgb[i]) * prologueStyle;
                        }
                    }
                    const auto channel = [&](size_t index) { return std::clamp(rgb[index], 0.f, 255.f) / 255.f; };
                    vertices[row * stride + column] = {
                        screenU * cam.w - .5f, v * cam.h - .5f, 1.f, 1.f, channel(0), channel(1), channel(2)};
                }
            }

            screen(d);
            d->SetTexture(0, nullptr);
            d->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_SELECTARG2);
            d->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG2);
            d->SetRenderState(D3DRS_ALPHABLENDENABLE, baseOpacity < 1.f);
            d->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
            d->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
            d->SetRenderState(D3DRS_ZENABLE, FALSE);
            d->SetRenderState(D3DRS_ZWRITEENABLE, FALSE);
            HRESULT result = E_FAIL;
            if (wallTexture && backdrop[0] > 0 && studioGradient.bind(d, false, 0.f, baseOpacity)) {
                if (SUCCEEDED(d->SetFVF(D3DFVF_XYZRHW | D3DFVF_TEX1 | D3DFVF_TEXCOORDSIZE3(0)))) {
                    result = d->DrawIndexedPrimitiveUP(D3DPT_TRIANGLELIST, 0, UINT(vertices.size()),
                        UINT(indices.size() / 3), indices.data(), D3DFMT_INDEX16, vertices.data(), sizeof(GradientVertex));
                }
                d->SetPixelShader(nullptr);
                d->SetFVF(format);
            }
            if (FAILED(result)) {
                std::array<ScreenVertex, stride * (rows + 1)> fallback{};
                for (size_t i = 0; i < vertices.size(); ++i) {
                    const auto& vtx = vertices[i];
                    const auto byte = [backdrop](float component) {
                        const float scaled = component * 255.f;
                        return DWORD(backdrop[0] > 0 ? std::lround(scaled) : int(scaled + .0001f));
                    };
                    const DWORD ink = (DWORD(std::lround(baseOpacity * 255.f)) << 24) | (byte(vtx.r) << 16) | (byte(vtx.g) << 8) | byte(vtx.b);
                    fallback[i] = {vtx.x, vtx.y, vtx.z, vtx.rhw, ink, 0.f, 0.f};
                }
                d->DrawIndexedPrimitiveUP(D3DPT_TRIANGLELIST, 0, UINT(fallback.size()), UINT(indices.size() / 3),
                    indices.data(), D3DFMT_INDEX16, fallback.data(), sizeof(ScreenVertex));
            }
            triangles += indices.size() / 3;
            ++drawCalls;
            finishBackdrop();
        }

#include "CinematicStudioRenderer.inl"

        void mesh(IDirect3DDevice9* d,
                  const Mesh& m,
                  const Camera& cam,
                  float angle,
                  const Paint& paint,
                  float opacity,
                  float size = 1,
                  bool shadow = false,
                  bool reflection = false,
                  bool absolute = false,
                  const CinematicVehicleState* vehicle = nullptr,
                  bool studioViewSubject = false,
                  float rideHeight = 0,
                  bool panoramaReflection = false,
                  bool clean = false,
                  bool thumbnail = false,
                  const V3* origin = nullptr)
        {
            if (opacity <= 0 || m.empty()) {
                return;
            }
            GpuMesh* g = upload(d, m);
            if (!g) {
                return;
            }
            const V3 center = absolute ? V3{} : origin ? *origin : V3{(m.low.x + m.high.x) * .5f, (m.low.y + m.high.y) * .5f, m.low.z};
            const float co = std::cos(angle), si = std::sin(angle);
            D3DMATRIX world = identity();
            world._11 = co * size;
            world._12 = si * size;
            world._21 = -si * size;
            world._22 = co * size;
            world._33 = size;
            world._41 = (-center.x * co + center.y * si) * size;
            world._42 = (-center.x * si - center.y * co) * size;
            world._43 = -center.z * size;
            if (reflection) {
                world._33 = -world._33;
                world._43 = -world._43;
            }
            const float phase = shadow ? lastShadowPhase : lightPhase;
            V3 light = unit({-3.f + std::sin(phase) * 4.f, -4.f + std::cos(phase) * 2.f, 7});
            if (shadow && useStudioShadow) {
                light = {-studioLight.shadowX, -studioLight.shadowY, 1.f};
            }
            if (shadow && thumbnail) {
                light = {0, 0, 1};
            } else if (shadow && staticMainShadow && !studioViewSubject) {
                light = {0, 0, 1};
            } else if (shadow && animatedShadowStyle() > 0.f && !studioViewSubject && !absolute) {
                light.x *= 1.f - animatedShadowStyle();
                light.y *= 1.f - animatedShadowStyle();
            }
            const float directional = shadow && !thumbnail && !studioViewSubject && !absolute ? darkGrayShadowWeight : 0.f;
            const V3 shadowDirection{-.66f, -.55f, 1.f};
            light = light * (1.f - directional) + shadowDirection * directional;
            transforms(d, cam, world);
            d->SetFVF(D3DFVF_XYZ | D3DFVF_NORMAL | D3DFVF_TEX1);
            d->SetStreamSource(0, g->vb, 0, sizeof(OcclusionVertex));
            d->SetRenderState(D3DRS_LIGHTING, !shadow);
            d->SetRenderState(D3DRS_SPECULARENABLE, !shadow);
            d->SetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
            d->SetRenderState(D3DRS_ZENABLE, TRUE);
            d->SetRenderState(D3DRS_ZWRITEENABLE, !shadow);
            d->SetSamplerState(0, D3DSAMP_ADDRESSU, D3DTADDRESS_WRAP);
            d->SetSamplerState(0, D3DSAMP_ADDRESSV, D3DTADDRESS_WRAP);
            auto partWorld = [&](int component) {
                const auto part = cinematicPartTransform(m.cinematic, vehicle, component);
                D3DMATRIX local = identity();
                local._11 = part.right.x;
                local._12 = part.right.y;
                local._13 = part.right.z;
                local._21 = part.forward.x;
                local._22 = part.forward.y;
                local._23 = part.forward.z;
                local._31 = part.up.x;
                local._32 = part.up.y;
                local._33 = part.up.z;
                local._41 = part.position.x;
                local._42 = part.position.y;
                local._43 = part.position.z;
                if (rideHeight && component < int(CinematicComponent::FrontLeftWheel)) {
                    local._43 += rideHeight;
                }
                D3DMATRIX combined{};
                for (int row = 0; row < 4; ++row) {
                    for (int col = 0; col < 4; ++col) {
                        for (int k = 0; k < 4; ++k) {
                            combined.m[row][col] += local.m[row][k] * world.m[k][col];
                        }
                    }
                }
                return combined;
            };
            if (occlusionGeometry) {
                const float cavity = prepareCavity(d,m,*g,vehicle,rideHeight) ? ((vehicle || studioViewSubject) ? ease(float((studioClock-g->cavityBegan)/.18)) : 1.f) : 0.f;
                d->SetFVF(D3DFVF_XYZ | D3DFVF_NORMAL | D3DFVF_TEX2 | D3DFVF_TEXCOORDSIZE1(1));
                d->SetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
                d->SetRenderState(D3DRS_ZWRITEENABLE, TRUE);
                d->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);
                for (size_t i = 0; i < m.batches.size(); ++i) {
                    const auto& batch = m.batches[i];
                    if (batch.alpha < .98f || batch.vertices.empty()) {
                        continue;
                    }
                    transforms(d, cam, (vehicle || rideHeight) ? partWorld(batch.component) : world);
                    auto* texture = clean && batch.cleanTexture ? batch.cleanTexture : batch.texture;
                    d->SetTexture(0, texture);
                    d->SetSamplerState(0, D3DSAMP_ADDRESSU, batch.addressU);
                    d->SetSamplerState(0, D3DSAMP_ADDRESSV, batch.addressV);
                    occlusionGeometryOkay = occlusion.bindGeometry(d, texture != nullptr, cavity) && occlusionGeometryOkay;
                    if (occlusionGeometryOkay) {
                        occlusionGeometryOkay = SUCCEEDED(d->DrawPrimitive(D3DPT_TRIANGLELIST, g->starts[i],
                            UINT(batch.vertices.size() / 3)));
                    }
                }
                return;
            }
            if (shadow) {
                d->SetTexture(0, nullptr);
                float shadowOpacity = thumbnail ? .9f : staticMainShadow && !studioViewSubject ? studioLighting::frame(16.).shadowOpacity : useStudioShadow ? studioLight.shadowOpacity : .55f;
                if (animatedShadowStyle() > 0.f && !thumbnail && !studioViewSubject && !absolute && !staticMainShadow) {
                    shadowOpacity += (studioLighting::frame(16.).shadowOpacity - shadowOpacity) * animatedShadowStyle();
                }
                if (!thumbnail && !studioViewSubject && !absolute) {
                    shadowOpacity += (.80f - shadowOpacity) * studioSurfaceWeight;
                }
                const float pearlShadow=!thumbnail && !studioViewSubject && !absolute?pearlLavenderWeight*(1.f-hotPursuitStyle):0.f;
                shadowOpacity+=(.43f-shadowOpacity)*pearlShadow;
                d->SetRenderState(D3DRS_STENCILENABLE, TRUE);
                d->SetRenderState(D3DRS_STENCILFUNC, D3DCMP_NOTEQUAL);
                d->SetRenderState(D3DRS_STENCILMASK, 255);
                d->SetRenderState(D3DRS_STENCILWRITEMASK, 255);
                d->SetRenderState(D3DRS_STENCILPASS, D3DSTENCILOP_REPLACE);
                d->SetRenderState(D3DRS_STENCILFAIL, D3DSTENCILOP_KEEP);
                d->SetRenderState(D3DRS_STENCILZFAIL, D3DSTENCILOP_KEEP);
                d->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_SELECTARG1);
                d->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
                d->SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TFACTOR);
                d->SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_TFACTOR);
                const D3DMATRIX subjectWorld = world;
                const auto projectShadow = [&](V3 ray, DWORD stencil, float strength) {
                    for (int row = 0; row < 4; ++row) {
                        world.m[row][0] = subjectWorld.m[row][0] - subjectWorld.m[row][2] * ray.x / ray.z;
                        world.m[row][1] = subjectWorld.m[row][1] - subjectWorld.m[row][2] * ray.y / ray.z;
                        world.m[row][2] = row == 3 ? .003f : 0.f;
                    }
                    d->SetRenderState(D3DRS_STENCILREF, stencil);
                    d->SetRenderState(D3DRS_TEXTUREFACTOR, color(pearlShadow>.001f?0x27223B:0, opacity * strength));
                    if ((vehicle || rideHeight) && m.cinematic.any()) {
                        for (size_t i = 0; i < m.batches.size(); ++i) {
                            const auto& b = m.batches[i];
                            if (b.vertices.empty()) { continue; }
                            transforms(d, cam, partWorld(b.component));
                            d->DrawPrimitive(D3DPT_TRIANGLELIST, g->starts[i], UINT(b.vertices.size() / 3));
                            triangles += b.vertices.size() / 3;
                            ++drawCalls;
                        }
                    } else {
                        transforms(d, cam, world);
                        d->DrawPrimitive(D3DPT_TRIANGLELIST, 0, g->count / 3);
                        triangles += g->count / 3;
                        ++drawCalls;
                    }
                };
                if (directional > .001f) {
                    // The light's small angular spread softens elevated parts while tire contact stays fixed
                    constexpr V3 spread[]{{-.024f, 0, 0}, {.024f, 0, 0}, {0, -.046f, 0}, {0, .046f, 0}};
                    for (DWORD i = 0; i < std::size(spread); ++i) {
                        projectShadow(light + spread[i], i + 2, .095f * directional);
                    }
                    shadowOpacity += (.63f - shadowOpacity) * directional;
                }
                projectShadow(light, 1, shadowOpacity);
                d->SetRenderState(D3DRS_STENCILENABLE, FALSE);
                d->SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
                d->SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
                return;
            }
            if (occlusionQuality > 0 && !reflection && !absolute) {
                // the soft footprint stays independent of the moving cast shadow
                struct ContactVertex { V3 position; DWORD diffuse; };
                ContactVertex contact[50]{};
                const float contactAngle = angle;
                const float contactCo = std::cos(contactAngle), contactSi = std::sin(contactAngle);
                const float radiusX = (m.high.x - m.low.x) * size * .46f;
                const float radiusY = (m.high.y - m.low.y) * size * .46f;
                contact[0] = {{0, 0, .006f}, color(0, opacity * .22f)};
                for (unsigned i = 0; i <= 48; ++i) {
                    const float theta = float(i) * 2 * pi / 48;
                    const float x = std::cos(theta) * radiusX, y = std::sin(theta) * radiusY;
                    contact[i + 1] = {{x * contactCo - y * contactSi, x * contactSi + y * contactCo, .006f}, 0};
                }
                transforms(d, cam, identity());
                d->SetFVF(D3DFVF_XYZ | D3DFVF_DIFFUSE);
                d->SetTexture(0, nullptr);
                d->SetRenderState(D3DRS_LIGHTING, FALSE);
                d->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);
                d->SetRenderState(D3DRS_ZWRITEENABLE, FALSE);
                d->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
                d->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
                d->SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_DIFFUSE);
                d->SetTextureStageState(0, D3DTSS_ALPHAARG2, D3DTA_DIFFUSE);
                d->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_SELECTARG2);
                d->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG2);
                d->DrawPrimitiveUP(D3DPT_TRIANGLEFAN, 48, contact, sizeof(ContactVertex));
                transforms(d, cam, world);
                d->SetFVF(D3DFVF_XYZ | D3DFVF_NORMAL | D3DFVF_TEX1);
                d->SetStreamSource(0, g->vb, 0, sizeof(OcclusionVertex));
                d->SetRenderState(D3DRS_LIGHTING, TRUE);
            }
            if (studioViewSubject) {
                d->SetRenderState(D3DRS_AMBIENT, 0xFF7C7C7C);
            }
            auto* room = studioViewSubject && mainReflectionQuality>0 && (m.paintMask || panoramaReflection) ? studioEnvironment.cubeTexture() :
                !thumbnail && mainReflectionActive && mainReflectionQuality > 0 && !reflection ? mainEnvironment.cubeTexture() : nullptr;
            const bool remapActive = m.serial == appearanceMesh && !absolute && !thumbnail;
            const bool blendRemap = remapActive && liveryBlendSupported &&
                                    !(appearance.fromLivery == appearance.toLivery);
            const DWORD roomStage = blendRemap ? 3 : 1;
            if (room) {
                D3DMATRIX roomTransform = identity();
                roomTransform._11 = cam.right.x;
                roomTransform._12 = cam.right.z;
                roomTransform._13 = cam.right.y;
                roomTransform._21 = cam.up.x;
                roomTransform._22 = cam.up.z;
                roomTransform._23 = cam.up.y;
                roomTransform._31 = cam.forward.x;
                roomTransform._32 = cam.forward.z;
                roomTransform._33 = cam.forward.y;
                d->SetTransform(D3DTRANSFORMSTATETYPE(D3DTS_TEXTURE0 + roomStage), &roomTransform);
                d->SetTexture(roomStage, room);
                d->SetTextureStageState(roomStage, D3DTSS_TEXCOORDINDEX, D3DTSS_TCI_CAMERASPACEREFLECTIONVECTOR);
                d->SetTextureStageState(roomStage, D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_COUNT3);
                d->SetTextureStageState(roomStage, D3DTSS_COLORARG0, D3DTA_CURRENT);
                d->SetTextureStageState(roomStage, D3DTSS_COLORARG1, D3DTA_TEXTURE);
                d->SetTextureStageState(roomStage, D3DTSS_COLORARG2, D3DTA_TFACTOR);
                d->SetTextureStageState(roomStage, D3DTSS_ALPHAARG1, D3DTA_CURRENT);
                d->SetTextureStageState(roomStage, D3DTSS_RESULTARG, D3DTA_CURRENT);
                const DWORD reflectionGain = !panoramaReflection ? 0xFF333333
                                               : m.paintMask      ? 0xFF171717
                                                                  : 0xFF0B0B0B;
                d->SetRenderState(D3DRS_TEXTUREFACTOR, reflectionGain);
                d->SetRenderState(D3DRENDERSTATETYPE(D3DRS_WRAP0 + roomStage), 0);
                d->SetSamplerState(roomStage, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP);
                d->SetSamplerState(roomStage, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);
                d->SetSamplerState(roomStage, D3DSAMP_ADDRESSW, D3DTADDRESS_CLAMP);
                d->SetSamplerState(roomStage, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
                d->SetSamplerState(roomStage, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
                d->SetSamplerState(roomStage, D3DSAMP_MIPFILTER, D3DTEXF_LINEAR);
                d->SetSamplerState(roomStage, D3DSAMP_MAXMIPLEVEL, 0);
                const float mipBias = panoramaReflection ? .6f : 0.f;
                DWORD mipBiasBits = 0;
                std::memcpy(&mipBiasBits, &mipBias, sizeof(mipBiasBits));
                d->SetSamplerState(roomStage, D3DSAMP_MIPMAPLODBIAS, mipBiasBits);
                d->SetSamplerState(roomStage, D3DSAMP_SRGBTEXTURE, FALSE);
                d->SetTextureStageState(2, D3DTSS_COLOROP, D3DTOP_DISABLE);
                d->SetTextureStageState(2, D3DTSS_ALPHAOP, D3DTOP_DISABLE);
            }
            bool reflective = false;
            D3DLIGHT9 lamp{};
            lamp.Type = D3DLIGHT_DIRECTIONAL;
            lamp.Direction = {-light.x, -light.y, -light.z};
            lamp.Diffuse = {.58f, .58f, .58f, 1};
            lamp.Specular = {.65f, .65f, .65f, 1};
            if (studioViewLightTint != 0xFFFFFF) {
                lamp.Diffuse.r *= .8f + .2f * float((studioViewLightTint >> 16) & 255) / 255;
                lamp.Diffuse.g *= .8f + .2f * float((studioViewLightTint >> 8) & 255) / 255;
                lamp.Diffuse.b *= .8f + .2f * float(studioViewLightTint & 255) / 255;
                lamp.Specular.r *= float((studioViewLightTint >> 16) & 255) / 255;
                lamp.Specular.g *= float((studioViewLightTint >> 8) & 255) / 255;
                lamp.Specular.b *= float(studioViewLightTint & 255) / 255;
            }
            d->SetLight(0, &lamp);
            d->LightEnable(0, TRUE);
            for (int pass = 0; pass < 2; ++pass) {
                for (size_t i = 0; i < m.batches.size(); ++i) {
                    const auto& b = m.batches[i];
                    if (((b.alpha < .98f) ? 1 : 0) != pass || b.vertices.empty()) {
                        continue;
                    }
                    if (vehicle || rideHeight) {
                        transforms(d, cam, partWorld(b.component));
                    }
                    const bool untaggedBody = panoramaReflection && !m.paintMask &&
                                              b.component < int(CinematicComponent::FrontLeftWheel);
                    const bool glossyPaint = room && ((pass == 0 && (b.paint >= 0 || untaggedBody)) ||
                                                       (mainReflectionActive && pass == 1 && b.alpha > .1f));
                    if (glossyPaint != reflective) {
                        reflective = glossyPaint;
                        d->SetTextureStageState(roomStage, D3DTSS_COLOROP, reflective ? D3DTOP_MULTIPLYADD : D3DTOP_DISABLE);
                        d->SetTextureStageState(roomStage, D3DTSS_ALPHAOP, reflective ? D3DTOP_SELECTARG1 : D3DTOP_DISABLE);
                    }
                    const uint32_t rgb = b.paint >= 0 ? paint.rgb[b.paint] : b.rgb;
                    D3DMATERIAL9 mat{};
                    mat.Diffuse = {float(rgb >> 16 & 255) / 255,
                                   float(rgb >> 8 & 255) / 255,
                                   float(rgb & 255) / 255,
                                   std::clamp(opacity * b.alpha, 0.f, 1.f)};
                    mat.Ambient = mat.Diffuse;
                    const float spec = b.paint >= 0 ? .72f : .20f;
                    mat.Specular = {spec, spec, spec, 1};
                    mat.Power = 40;
                    d->SetMaterial(&mat);
                    const bool openPanel =
                        vehicle && b.component >= 0 && b.component < 6 && vehicle->doors[size_t(b.component)] > .001f;
                    d->SetRenderState(D3DRS_CULLMODE, openPanel ? D3DCULL_NONE : reflection ? D3DCULL_CCW : D3DCULL_CW);
                    d->SetSamplerState(0, D3DSAMP_ADDRESSU, b.addressU);
                    d->SetSamplerState(0, D3DSAMP_ADDRESSV, b.addressV);
                    d->SetSamplerState(0, D3DSAMP_MIPFILTER, D3DTEXF_LINEAR);
                    d->SetSamplerState(0, D3DSAMP_MAXMIPLEVEL, 0);
                    auto* texture = clean && b.cleanTexture ? b.cleanTexture : b.texture;
                    d->SetTexture(0, texture);
                    d->SetTextureStageState(0, D3DTSS_COLOROP, texture ? D3DTOP_MODULATE : D3DTOP_SELECTARG2);
                    d->SetTextureStageState(0, D3DTSS_ALPHAOP, texture ? D3DTOP_MODULATE : D3DTOP_SELECTARG2);
                    auto* to = remapActive ? appearance.toLivery.at(i, b, texture) : texture;
                    if (to != texture) {
                        d->SetTexture(0, to);
                    }
                    if (blendRemap) {
                        auto* from = appearance.fromLivery.at(i, b, texture);
                        const bool mix = from && to && from != to;
                        if (mix) {
                            d->SetTexture(0, from);
                            d->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_SELECTARG1);
                            d->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
                            d->SetTexture(1, to);
                            d->SetTextureStageState(1, D3DTSS_TEXCOORDINDEX, 0);
                            d->SetTextureStageState(1, D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_DISABLE);
                            d->SetSamplerState(1, D3DSAMP_ADDRESSU, b.addressU);
                            d->SetSamplerState(1, D3DSAMP_ADDRESSV, b.addressV);
                            d->SetSamplerState(1, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
                            d->SetSamplerState(1, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
                            d->SetSamplerState(1, D3DSAMP_MIPFILTER, D3DTEXF_LINEAR);
                            d->SetSamplerState(1, D3DSAMP_SRGBTEXTURE, FALSE);
                            const DWORD t = DWORD(std::round(liveryBlend * 255)) * 0x01010101u;
                            d->SetTextureStageState(1, D3DTSS_CONSTANT, t);
                        }
                        const DWORD action = mix ? D3DTOP_LERP : D3DTOP_SELECTARG2;
                        for (const auto type : {D3DTSS_COLOROP, D3DTSS_ALPHAOP}) {
                            d->SetTextureStageState(1, type, action);
                            d->SetTextureStageState(2, type, mix ? D3DTOP_MODULATE : D3DTOP_SELECTARG1);
                        }
                        for (const auto type : {D3DTSS_COLORARG0, D3DTSS_ALPHAARG0}) {
                            d->SetTextureStageState(1, type, D3DTA_CONSTANT);
                        }
                        for (const auto type : {D3DTSS_COLORARG1, D3DTSS_ALPHAARG1}) {
                            d->SetTextureStageState(1, type, D3DTA_TEXTURE);
                            d->SetTextureStageState(2, type, D3DTA_CURRENT);
                        }
                        for (const auto type : {D3DTSS_COLORARG2, D3DTSS_ALPHAARG2}) {
                            d->SetTextureStageState(1, type, D3DTA_CURRENT);
                            d->SetTextureStageState(2, type, D3DTA_DIFFUSE);
                        }
                    }
                    d->SetRenderState(D3DRS_ZWRITEENABLE, pass == 0);
                    d->SetRenderState(D3DRS_ALPHATESTENABLE, TRUE);
                    d->SetRenderState(D3DRS_ALPHAFUNC, D3DCMP_GREATER);
                    d->SetRenderState(D3DRS_ALPHAREF, 4);
                    d->DrawPrimitive(D3DPT_TRIANGLELIST, g->starts[i], UINT(b.vertices.size() / 3));
                    triangles += b.vertices.size() / 3;
                    ++drawCalls;
                }
                // shade opaque cabin surfaces first; the glass then attenuates their occlusion naturally
                if (pass == 0 && occlusionQuality > 0 && !reflection && !absolute) {
                    transforms(d, cam, world);
                    occlusion.apply(d, occlusionQuality, m.span() * size * .13f, opacity, [&]() {
                        occlusionGeometry = true;
                        occlusionGeometryOkay = true;
                        mesh(d, m, cam, angle, paint, opacity, size, false, false, absolute, vehicle,
                             studioViewSubject, rideHeight, panoramaReflection, clean, false, origin);
                        occlusionGeometry = false;
                        if (!occlusionGeometryOkay) {
                            return false;
                        }
                        const float extent = m.span() * size;
                        const OcclusionVertex floor[]{{{{-extent, -extent, 0}, {0, 0, 1}, 0, 0}, 0},
                                                      {{{extent, -extent, 0}, {0, 0, 1}, 1, 0}, 0},
                                                      {{{-extent, extent, 0}, {0, 0, 1}, 0, 1}, 0},
                                                      {{{extent, extent, 0}, {0, 0, 1}, 1, 1}, 0}};
                        transforms(d, cam, identity());
                        d->SetTexture(0, nullptr);
                        return occlusion.bindGeometry(d, false) && SUCCEEDED(d->DrawPrimitiveUP(
                            D3DPT_TRIANGLESTRIP, 2, floor, sizeof(OcclusionVertex)));
                    });
                }
            }
            if (room) {
                d->SetTextureStageState(roomStage, D3DTSS_COLOROP, D3DTOP_DISABLE);
                d->SetTextureStageState(roomStage, D3DTSS_ALPHAOP, D3DTOP_DISABLE);
                d->SetTextureStageState(roomStage, D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_DISABLE);
                d->SetTexture(roomStage, nullptr);
            }
            if (blendRemap) {
                d->SetTexture(1, nullptr);
                for (DWORD stage : {1u, 2u}) {
                    d->SetTextureStageState(stage, D3DTSS_COLOROP, D3DTOP_DISABLE);
                    d->SetTextureStageState(stage, D3DTSS_ALPHAOP, D3DTOP_DISABLE);
                }
            }
            if (studioViewSubject) {
                d->SetRenderState(D3DRS_AMBIENT, 0xFF6B6B6B);
            }
            d->SetRenderState(D3DRS_ALPHATESTENABLE, FALSE);
        }

        void veil(IDirect3DDevice9* d, float opacity)
        {
            if (!d || opacity <= 0) {
                return;
            }
            RenderTargets targets(d);
            if (!targets.valid()) {
                return;
            }
            IDirect3DStateBlock9* saved = nullptr;
            if (FAILED(d->CreateStateBlock(D3DSBT_ALL, &saved)) || !saved) {
                return;
            }
            if (!targets.isolate()) {
                saved->Release();
                return;
            }
            const auto vp = targets.view();
            d->SetVertexShader(nullptr);
            d->SetPixelShader(nullptr);
            ownedState(d);
            d->SetRenderState(D3DRS_MULTISAMPLEMASK, 0xFFFFFFFF);
            d->SetRenderState(D3DRS_MULTISAMPLEANTIALIAS, FALSE);
            d->SetRenderState(D3DRS_ZENABLE, FALSE);
            d->SetRenderState(D3DRS_ZWRITEENABLE, FALSE);
            d->SetRenderState(D3DRS_SCISSORTESTENABLE, FALSE);
            d->SetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
            d->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
            d->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
            d->SetRenderState(D3DRS_BLENDOP, D3DBLENDOP_ADD);
            d->SetRenderState(D3DRS_SEPARATEALPHABLENDENABLE, FALSE);
            d->SetRenderState(D3DRS_COLORWRITEENABLE, 15);
            d->SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_DIFFUSE);
            d->SetTextureStageState(0, D3DTSS_ALPHAARG2, D3DTA_DIFFUSE);
            rect(d, float(vp.X), float(vp.Y), float(vp.Width), float(vp.Height), color(0, opacity));
            saved->Apply();
            targets.restore();
            saved->Release();
        }

        void prizeButtonBackground(IDirect3DDevice9* d, UIRect box, float viewportHeight, float alpha)
        {
#ifndef GT4_ICON_EXPORT
            if(buttonBackdrop(d,"prize-confirm",box,alpha))return;
#endif
            const float bx=box.x,by=box.y,bw=box.w,bh=box.h;
            for (int line = 0; line < 24; ++line) {
                const float t = float(line) / 23, inset = (line == 0 || line == 23) ? bh * .24f
                                                          : (line < 3 || line > 20) ? bh * .10f
                                                                                    : 0;
                const float light = (line == 0 || line == 23) ? .43f : .73f + .27f * std::sin(t * 3.14159265f);
                rect(d,
                     bx + inset,
                     by + bh * line / 24,
                     bw - inset * 2,
                     bh / 24 + .5f,
                     color(0xE4BD60, alpha, light));
            }
            rect(d, bx + bh * .11f, by + bh * .09f, bw - bh * .22f, viewportHeight * .0012f, color(0xFFF0B0, alpha * .65f));
        }

        void prizeScene(IDirect3DDevice9* d, float W, float H, const Model& s, const Entry& e, const Mesh* car)
        {
            if (!prizeTexture && !prizePixels.empty() &&
                SUCCEEDED(d->CreateTexture(
                    prizeWidth, prizeHeight, 1, 0, D3DFMT_A8R8G8B8, D3DPOOL_MANAGED, &prizeTexture, nullptr))) {
                D3DLOCKED_RECT l{};
                if (SUCCEEDED(prizeTexture->LockRect(0, &l, nullptr, 0))) {
                    for (UINT y = 0; y < prizeHeight; ++y) {
                        std::memcpy(static_cast<uint8_t*>(l.pBits) + size_t(y) * l.Pitch,
                                    prizePixels.data() + size_t(y) * prizeWidth,
                                    size_t(prizeWidth) * 4);
                    }
                    prizeTexture->UnlockRect(0);
                } else {
                    prizeTexture->Release();
                    prizeTexture = nullptr;
                }
            }
            const double age = s.prizeReady ? std::max(0., s.clock - s.prizeBegan) : 0;
            const auto pose = prizePose(age);
            d->SetRenderState(D3DRS_ZENABLE, FALSE);
            d->SetRenderState(D3DRS_ZWRITEENABLE, FALSE);
            d->SetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
            rect(d, 0, 0, W, H, 0xFF000000);
            if (prizeTexture) {
                const PrizeBackdrop backdrop(W, H);
                const auto band = [&](float x, float width, float u0, float u1) {
                    for (size_t i = 1; i < prizeBackdropBands.size(); ++i) {
                        const auto a = prizeBackdropBands[i - 1], b = prizeBackdropBands[i];
                        rect(d,
                             x,
                             H * a.first,
                             width,
                             H * (b.first - a.first),
                             0xFFFFFFFF,
                             prizeTexture,
                             u0,
                             a.second,
                             u1,
                             b.second);
                    }
                };
                if (backdrop.wing > 0) {
                    band(0, backdrop.wing, backdrop.edge, 0);
                    band(W - backdrop.wing, backdrop.wing, 1, 1 - backdrop.edge);
                }
                band(backdrop.wing, backdrop.center, 0, 1);
            } else {
                label(d, "Congratulations", W * .5f, H * .12f, H * .055f, 1, true);
            }
            if (s.prizeReady && car && pose.alpha > 0) {
                const Camera camera = prizeCamera(W, H, pose);
                const Paint paint = e.paints.empty() ? Paint{} : e.paints[std::min(s.paint, e.paints.size() - 1)];
                const float size = prizeMeshScale(car->span(), car->high.z - car->low.z);
                d->Clear(0, nullptr, D3DCLEAR_ZBUFFER | D3DCLEAR_STENCIL, 0, 1, 0);
                RECT reflectionClip{0, LONG(H * .61f), LONG(W), LONG(H * .895f)};
                d->SetScissorRect(&reflectionClip);
                d->SetRenderState(D3DRS_SCISSORTESTENABLE, TRUE);
                mesh(d, *car, camera, pose.yaw, paint, pose.alpha * .33f, size, false, true);
                d->SetRenderState(D3DRS_SCISSORTESTENABLE, FALSE);
                d->SetRenderState(D3DRS_ZENABLE, FALSE);
                d->SetRenderState(D3DRS_ZWRITEENABLE, FALSE);
                for (int i = 0; i < 24; ++i) {
                    rect(d, 0, H * (.79f + i * .0046f), W, H * .0047f, color(0, smoothFade(float(i) / 23)));
                }
                rect(d, 0, H * .900f, W, H * .100f, 0xFF000000);
                d->Clear(0, nullptr, D3DCLEAR_ZBUFFER | D3DCLEAR_STENCIL, 0, 1, 0);
                if (s.ui.shadows()) {
                    mesh(d, *car, camera, pose.yaw, paint, pose.alpha * .38f, size, true);
                }
                mesh(d, *car, camera, pose.yaw, paint, pose.alpha, size);
            }
            d->SetRenderState(D3DRS_ZENABLE, FALSE);
            d->SetRenderState(D3DRS_ZWRITEENABLE, FALSE);
            d->SetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
            if (!s.prizeReady) {
                const std::string message = s.status.empty() ? "PREPARING PRIZE CAR" : s.status;
                label(d, message, W * .5f, H * .91f, fitted(message, H * .014f, W * .9f), 1, true);
                return;
            }
            const float nameAlpha = smoothFade(float((age - prizeNameTime) / .6));
            label(d,
                  e.name,
                  W * .5f,
                  H * prizeNameY,
                  fitted(e.name, H * .032f, std::min(W * .88f, H * 1.25f), true),
                  nameAlpha,
                  true,
                  0,
                  true);
            const float readyAlpha = smoothFade(float((age - prizeReadyTime) / .3));
            const float bw = prizeButtonWidth(W, H), bh = H * prizeButtonHeight, bx = (W - bw) * .5f,
                        by = H * prizeButtonTop;
            prizeButtonBackground(d,{bx,by,bw,bh},H,readyAlpha);
            text(d, "OK", W * .5f, by - H * .0035f, H * .018f, color(0x151515, readyAlpha), true);
            rect(d, 0, H * .944f, W, H * .056f, 0xFF000000);
            const std::string message = s.status.empty() ? bonusLabel(s.prize.ability) : s.status;
            label(d, message, W * .5f, H * .951f, fitted(message, H * .014f, W * .9f), nameAlpha, true);
            if (age >= prizeReadyTime && s.pointerVisible) {
                cursor(d, s.pointerX * W, s.pointerY * H, H / 720.f * .85f, readyAlpha);
            }
        }

#include "UserInterface/MonitorWidgets.inl"

        bool savePhoto(IDirect3DDevice9* d,
                       const Model& s,
                       const std::filesystem::path& folder,
                       std::filesystem::path& saved)
        {
            return saveStudioViewPhoto(d, target, s.photo, folder, saved);
        }

        void drawStudioViewPhoto(IDirect3DDevice9* d, float W, float H, const Model& s, bool cropOnly=false)
        {
#ifdef BODY_REVIEW
            const D3DTEXTURESTAGESTATETYPE types[]{D3DTSS_TEXCOORDINDEX,D3DTSS_TEXTURETRANSFORMFLAGS,D3DTSS_COLORARG1,D3DTSS_COLORARG2,D3DTSS_ALPHAARG1,D3DTSS_ALPHAARG2};
            for(size_t i=0;i<6;++i)d->GetTextureStageState(0,types[i],&photoEntryStates[i]);
            d->GetTextureStageState(1,D3DTSS_COLOROP,&photoEntryStates[6]);
            d->GetTextureStageState(2,D3DTSS_COLOROP,&photoEntryStates[7]);
            d->GetRenderState(D3DRS_STENCILENABLE,&photoEntryStates[8]);d->GetRenderState(D3DRS_SCISSORTESTENABLE,&photoEntryStates[9]);
            d->GetRenderState(D3DRS_CLIPPLANEENABLE,&photoEntryStates[10]);d->GetRenderState(D3DRS_ZENABLE,&photoEntryStates[11]);
#endif
            d->SetPixelShader(nullptr);d->SetVertexShader(nullptr);d3dShopOverlay(d);
            d->SetRenderState(D3DRS_STENCILENABLE,FALSE);d->SetRenderState(D3DRS_SCISSORTESTENABLE,FALSE);d->SetRenderState(D3DRS_CLIPPLANEENABLE,0);
            d->SetRenderState(D3DRS_SRCBLEND,D3DBLEND_SRCALPHA);d->SetRenderState(D3DRS_DESTBLEND,D3DBLEND_INVSRCALPHA);
            d->SetRenderState(D3DRS_SEPARATEALPHABLENDENABLE,FALSE);d->SetRenderState(D3DRS_COLORWRITEENABLE,15);
            d->SetTextureStageState(0,D3DTSS_TEXCOORDINDEX,0);d->SetTextureStageState(0,D3DTSS_TEXTURETRANSFORMFLAGS,D3DTTFF_DISABLE);
            d->SetTextureStageState(0,D3DTSS_COLORARG1,D3DTA_TEXTURE);d->SetTextureStageState(0,D3DTSS_COLORARG2,D3DTA_DIFFUSE);
            d->SetTextureStageState(0,D3DTSS_ALPHAARG1,D3DTA_TEXTURE);d->SetTextureStageState(0,D3DTSS_ALPHAARG2,D3DTA_DIFFUSE);
            for(DWORD stage:{1u,2u}){d->SetTextureStageState(stage,D3DTSS_COLOROP,D3DTOP_DISABLE);d->SetTextureStageState(stage,D3DTSS_ALPHAOP,D3DTOP_DISABLE);}
            const auto& photo = s.photo;
            if (photo.requested) {
                return;
            }
            const auto crop = photo.crop(unsigned(W), unsigned(H));
            rect(d, 0, 0, W, float(crop.y), 0xFF000000);
            rect(d, 0, float(crop.y + crop.height), W, H - crop.y - crop.height, 0xFF000000);
            rect(d, 0, float(crop.y), float(crop.x), float(crop.height), 0xFF000000);
            rect(d, float(crop.x + crop.width), float(crop.y), W - crop.x - crop.width, float(crop.height), 0xFF000000);
            if (cropOnly || s.interfaceReveal<=0) {
                return;
            }
            const float scale = StudioViewPhoto::uiScale(W, H);
            {
            const auto box = photo.panel(W, H);
            rect(d, box.x + 3 * scale, box.y + 3 * scale, box.w, box.h, color(0, .26f));
            rect(d, box.x, box.y, box.w, box.h, 0xFFB6B6BB);
            rect(d, box.x, box.y, box.w, 21 * scale, 0xFF17130A);
            text(d,
                 "Photo Lab",
                 box.x + box.w * .5f,
                 box.y + 3 * scale,
                 fitted("Photo Lab", 13 * scale, box.w - 20 * scale, true),
                 0xFFD0D0D2,
                 true,
                 0,
                 true);
            const char* names[]{"Zoom", "FOV", "Roll", "Ratio", "Preset"};
            for (int row = 0; row < StudioViewPhoto::settingCount; ++row) {
                const auto item = photo.choice(W, H, row);
                const auto field = photo.field(W, H, row);
                rect(d, item.x, item.y, item.w, item.h, row % 2 ? 0xFFACACB1 : 0xFFB4B4B9);
                text(d,
                     names[row],
                     box.x + 12 * scale,
                     item.y + 4 * scale,
                     fitted(names[row], 13.5f * scale, field.x - box.x - 22 * scale, true),
                     0xFF08080C,
                     false,
                     0,
                     true);
                monitorBevel(d, field, 1, scale, false, false, false);
                for (const int direction : {-1, 1}) {
                    monitorStepArrow(d,
                                     photo.arrow(W, H, row, direction),
                                     scale,
                                     !photo.visuals && photo.row == row && photo.side == direction,
                                     direction);
                }
                char value[48]{};
                if (row == 0) {
                    std::snprintf(value, sizeof(value), "%.2fx", photo.zoom);
                } else if (row == 1) {
                    std::snprintf(value, sizeof(value), "%.0f", photo.fov);
                } else if (row == 2) {
                    std::snprintf(value, sizeof(value), "%+.0f", photo.roll);
                } else if (row == 3) {
                    std::snprintf(value, sizeof(value), "%s", StudioViewPhoto::ratios[size_t(photo.ratio)]);
                } else {
                    std::snprintf(value, sizeof(value), "%d%s", photo.preset + 1,
                                  photo.presets[size_t(photo.preset)].valid ? "" : " - Empty");
                }
                const auto left = photo.arrow(W, H, row, -1);
                const auto right = photo.arrow(W, H, row, 1);
                text(d,
                     value,
                     field.x + field.w * .5f,
                     field.y + 3.4f * scale,
                     fitted(value, 13.5f * scale, right.x - left.x - left.w - 10 * scale, true),
                     0xFF08080C,
                     true,
                     0,
                     true);
            }
            for (int row : {StudioViewPhoto::saveRow, StudioViewPhoto::loadRow}) {
                const auto area = photo.choice(W, H, row);
                rect(d, area.x, area.y, area.w, area.h, row % 2 ? 0xFFACACB1 : 0xFFB4B4B9);
                text(d, row == StudioViewPhoto::saveRow ? "Save Preset" : "Load Preset", area.x + 10 * scale,
                     area.y + 4 * scale, 13.5f * scale, 0xFF08080C, false, 0, true);
                auto button = photo.field(W, H, row);
                monitorButton(d, button, "Enter", 1, scale, !photo.visuals && photo.row == row, 1.f);
            }
            monitorButton(d, photo.choice(W, H, StudioViewPhoto::captureRow), "Take Image", 1, scale,
                          !photo.visuals && photo.row == StudioViewPhoto::captureRow, 1.f);
            monitorButton(d, photo.choice(W, H, StudioViewPhoto::backRow), "Back", 1, scale,
                          !photo.visuals && photo.row == StudioViewPhoto::backRow, 1.f);

            }
            {
            const auto box = photo.visualPanel(W,H);
            rect(d, box.x + 3 * scale, box.y + 3 * scale, box.w, box.h, color(0, .26f));
            rect(d, box.x, box.y, box.w, box.h, 0xFFB6B6BB);
            rect(d, box.x, box.y, box.w, 21 * scale, 0xFF17130A);
            text(d,
                 "Visuals",
                 box.x + box.w * .5f,
                 box.y + 3 * scale,
                 fitted("Visuals", 13 * scale, box.w - 20 * scale, true),
                 0xFFD0D0D2,
                 true,
                 0,
                 true);
                for(int i=0;i<photo.visualCount();++i) {
                    const auto b=photo.visualItem(W,H,i);
                    const auto f=photo.visualField(W,H,i);
                    rect(d,b.x,b.y,b.w,b.h,i%2?0xFFACACB1:0xFFB4B4B9);
                    text(d,s.photoVisualName(i),b.x+10*scale,b.y+4*scale,13.5f*scale,0xff111114,false,0,true);
                    monitorBevel(d,f,1,scale,false,false,false);
                    const auto left=photo.visualArrow(W,H,i,-1),right=photo.visualArrow(W,H,i,1);
                    const float edge=left.w;
                    monitorStepArrow(d,left,scale,photo.visuals && photo.row==i && photo.side<0,-1);
                    monitorStepArrow(d,right,scale,photo.visuals && photo.row==i && photo.side>0,1);
                    const auto value=s.photoVisualValue(i);
                    text(d,value,f.x+f.w*.5f,f.y+3*scale,fitted(value,13*scale,f.w-2*edge,true),0xff151519,true,0,true);
                }
            }
            // keep the same footer and reveal as browsing; short pages leave the type at its normal size
            const auto message = !photo.status.empty() && s.clock < photo.statusUntil
                                     ? photo.status
                                     : photo.help(s.clock, s.ui.controllerUsed);
            rect(d, 0, H * .907f+footerDrop, W, H * .093f, 0xFF000000);
            const bool description = !photo.status.empty() && s.clock < photo.statusUntil;
            drawFooterText(d, W, H, message, description, s.clock);
            if (s.pointerVisible && !s.ui.controllerUsed) {
                cursor(d, s.pointerX * W, s.pointerY * H, scale * .85f, 1);
            }
        }

#include "UserInterface/MonitorRenderer.inl"

    public:

        Rect carHit;
        float lastIdentityHeaderOffset=0;
        Camera lastCarCamera{1280,720,5};
        bool inspectionWasVisible=false;
        double returnAngleSelection=-1,returnAngleSession=-1;
        float returnAngleOffset=0;
        int vehicleWarningMaxScroll=0;
        UINT presentationWidth = 0, presentationHeight = 0;
        float lastCarAngle = 0, lastCarSize = 1;
#ifdef BODY_REVIEW
        bool reviewCavityReady(const Mesh& mesh)const{const auto it=buffers.find(mesh.serial);return it!=buffers.end() && it->second.cavityReady;}
        float lastCarOpacity = 0;
        double lastPurchaseCavityReady=-1;
        float lastPurchaseOpacity=0;
        bool lastPurchaseAoReady=false;
#endif
        uint64_t lastCarSerial = 0;

        bool hitCar(const Mesh& source, float x, float y) const
        {
            const Mesh& m = bikeDisplay && source.serial == bikeDisplaySource ? *bikeDisplay : source;
            if (m.serial != lastCarSerial || !carHit.contains(x, y)) {
                return false;
            }
            const V3 center{(m.low.x + m.high.x) * .5f, (m.low.y + m.high.y) * .5f, m.low.z};
            const float co = std::cos(lastCarAngle), si = std::sin(lastCarAngle);
            auto point = [&](V3 p) {
                p = (p - center) * lastCarSize;
                return V3{p.x * co - p.y * si, p.x * si + p.y * co, p.z};
            };
            auto side = [](float ax, float ay, float bx, float by, float px, float py) {
                return (bx - ax) * (py - ay) - (by - ay) * (px - ax);
            };
            for (const auto& b : m.batches) {
                for (size_t i = 0; i + 2 < b.vertices.size(); i += 3) {
                    float a[3], v[3], z, r;
                    bool valid = true;
                    for (int k = 0; k < 3; ++k) {
                        valid = lastCarCamera.project(point(b.vertices[i + size_t(k)].p), a[k], v[k], z, r) && valid;
                    }
                    if (!valid) {
                        continue;
                    }
                    const float c0 = side(a[0], v[0], a[1], v[1], x, y), c1 = side(a[1], v[1], a[2], v[2], x, y),
                                c2 = side(a[2], v[2], a[0], v[0], x, y);
                    if (std::abs(side(a[0], v[0], a[1], v[1], a[2], v[2])) > .01f &&
                        ((c0 >= 0 && c1 >= 0 && c2 >= 0) || (c0 <= 0 && c1 <= 0 && c2 <= 0))) {
                        return true;
                    }
                }
            }
            return false;
        }

        V3 cinematicPoint(const Mesh& m, const CinematicVehicleState& state, int component, CinematicPoint p) const
        {
            p = cinematicPartTransform(m.cinematic, &state, component).point(p);
            const float co = std::cos(lastCarAngle), si = std::sin(lastCarAngle);
            const V3 center{(m.low.x + m.high.x) * .5f, (m.low.y + m.high.y) * .5f, m.low.z};
            const V3 v = (V3{p.x, p.y, p.z} - center) * lastCarSize;
            return {v.x * co - v.y * si, v.x * si + v.y * co, v.z};
        }

        CinematicHotspotList hotspots(const Mesh& m, const CinematicVehicleState& state) const
        {
            CinematicHotspotList result;
            if (m.serial != lastCarSerial) {
                return result;
            }
            const float scale = lastCarCamera.h / 720.f, co = std::cos(lastCarAngle), si = std::sin(lastCarAngle);
            for (size_t i = 0; i < cinematicComponentCount; ++i) {
                if ((i >= 6 && !state.canSteer(int(i))) || !m.cinematic.supported(int(i))) {
                    continue;
                }
                const auto& p = m.cinematic.parts[i];
                const auto n = cinematicPartTransform(m.cinematic, &state, int(i)).vector(p.outward);
                const V3 outward{n.x * co - n.y * si, n.x * si + n.y * co, n.z};
                const auto anchor = cinematicPoint(m, state, int(i), p.anchor + p.outward * .025f);
                if (dot(outward, lastCarCamera.eye - anchor) <= .01f) {
                    continue;
                }
                float x = 0, y = 0, z = 0, r = 0;
                if (!lastCarCamera.project(anchor, x, y, z, r) || x < 8 * scale || x > lastCarCamera.w - 8 * scale ||
                    y < 8 * scale || y > lastCarCamera.h - 8 * scale) {
                    continue;
                }
                result.items[result.count++] = {int(i), x, y, 4.3f * scale};
            }
            return result;
        }

        int hitHotspot(const Mesh& m, const CinematicVehicleState& state, float x, float y) const
        {
            const auto projected = hotspots(m, state);
            const float scale = lastCarCamera.h / 720.f;
            for (size_t i = 0; i < projected.count; ++i) {
                const auto& h = projected.items[i];
                if (std::hypot(x - h.x, y - h.y) > h.radius + 5 * scale) {
                    continue;
                }
                const auto& p = m.cinematic.parts[size_t(h.component)];
                const V3 end = cinematicPoint(m, state, h.component, p.anchor + p.outward * .025f),
                         ray = end - lastCarCamera.eye;
                bool hidden = false;
                for (const auto& b : m.batches) {
                    if (b.component == h.component || b.alpha < .98f) {
                        continue;
                    }
                    for (size_t j = 0; j + 2 < b.vertices.size(); j += 3) {
                        auto point = [&](size_t k) {
                            const auto& v = b.vertices[j + k].p;
                            return cinematicPoint(m, state, b.component, {v.x, v.y, v.z});
                        };
                        const V3 a = point(0), edge1 = point(1) - a, edge2 = point(2) - a, q = cross(ray, edge2);
                        const float det = dot(edge1, q);
                        if (std::abs(det) < 1.e-7f) {
                            continue;
                        }
                        const V3 t = lastCarCamera.eye - a;
                        const float u = dot(t, q) / det;
                        if (u < 0 || u > 1) {
                            continue;
                        }
                        const V3 v = cross(t, edge1);
                        const float w = dot(ray, v) / det;
                        if (w < 0 || u + w > 1) {
                            continue;
                        }
                        const float distance = dot(edge2, v) / det;
                        if (distance > .001f && distance < .985f) {
                            hidden = true;
                            break;
                        }
                    }
                    if (hidden) {
                        break;
                    }
                }
                if (!hidden) {
                    return h.component;
                }
            }
            return -1;
        }

        void drawHotspots(IDirect3DDevice9* d, const Mesh& m, const CinematicVehicleState& state, float alpha = 1)
        {
            if (!d || alpha <= 0) {
                return;
            }
            const auto projected = hotspots(m, state);
            screen(d);
            d->SetTexture(0, nullptr);
            d->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_SELECTARG2);
            d->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG2);
            d->SetRenderState(D3DRS_ZENABLE, FALSE);
            d->SetRenderState(D3DRS_ZWRITEENABLE, FALSE);
            d->SetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
            auto circle = [&](float x, float y, float radius, DWORD fill) {
#ifndef GT4_ICON_EXPORT
                if(pngIcon(d,L"hotspot-disc.png",{x-1.6f*radius,y-1.6f*radius,3.2f*radius,3.2f*radius},
                           float(fill>>24)/255.f,fill&0xffffff)) return;
#endif
                std::array<ScreenVertex, 26> points{};
                points[0] = {x, y, 0, 1, fill, 0, 0};
                for (size_t j = 0; j <= 24; ++j) {
                    const float a = float(j) * 2 * pi / 24;
                    points[j + 1] = {x + std::cos(a) * radius, y + std::sin(a) * radius, 0, 1, fill, 0, 0};
                }
                d->DrawPrimitiveUP(D3DPT_TRIANGLEFAN, 24, points.data(), sizeof(ScreenVertex));
                ++drawCalls;
            };
            for (size_t i = 0; i < projected.count; ++i) {
                const auto& h = projected.items[i];
                circle(h.x, h.y + h.radius * .20f, h.radius * 1.35f, color(0x36383A, alpha * .55f));
                circle(h.x,
                       h.y,
                       h.radius * (h.component == state.focus ? 1.30f : 1.f),
                       color(h.component == state.focus ? 0xFFE1A0 : 0xFFFFFF, alpha));
            }
        }

#include "TransFenderRenderer.inl"
#include "UserInterface/SearchRenderer.inl"
#include "UserInterface/CountryPickerRenderer.inl"

        bool compositeStudioTexture(IDirect3DDevice9* d, const D3DVIEWPORT9& viewport, const Model& model)
        {
            d->SetRenderState(D3DRS_ZENABLE, FALSE);
            d->SetRenderState(D3DRS_ZWRITEENABLE, FALSE);
            d->SetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
            const float motion = model.fade.action != CloseAction::None
                ? smoothFade(float((model.clock - model.fade.began) / MenuFade::duration))
                : 1.f - model.opening();
            const float dolly = .009f * motion;
            return rect(d, float(viewport.X), float(viewport.Y), float(viewport.Width), float(viewport.Height),
                        0xFFFFFFFF, target, dolly, dolly, 1.f - dolly, 1.f - dolly);
        }

        bool presentStudio(IDirect3DDevice9* d, const Model& model)
        {
            D3DVIEWPORT9 viewport{};
            IDirect3DStateBlock9* saved = nullptr;
            if (!target || FAILED(d->GetViewport(&viewport)) ||
                FAILED(d->CreateStateBlock(D3DSBT_ALL, &saved)) || !saved) {
                return false;
            }

            d->SetVertexShader(nullptr);
            d->SetPixelShader(nullptr);
            ownedState(d);
            d->SetRenderState(D3DRS_SCISSORTESTENABLE, FALSE);
            d->SetRenderState(D3DRS_MULTISAMPLEANTIALIAS, antialiasing.samples ? TRUE : FALSE);
            d->SetRenderState(D3DRS_FOGENABLE, FALSE);
            d->SetRenderState(D3DRS_LIGHTING, FALSE);
            d->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);
            d->SetRenderState(D3DRS_ALPHATESTENABLE, FALSE);
            d->SetRenderState(D3DRS_COLORWRITEENABLE, 15);
            d->SetRenderState(D3DRS_SRGBWRITEENABLE, FALSE);
            d->SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
            d->SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_DIFFUSE);
            d->SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
            d->SetTextureStageState(0, D3DTSS_ALPHAARG2, D3DTA_DIFFUSE);
            d->SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_DISABLE);
            d->SetSamplerState(0, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
            d->SetSamplerState(0, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
            d->SetSamplerState(0, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP);
            d->SetSamplerState(0, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);
            d->SetSamplerState(0, D3DSAMP_SRGBTEXTURE, FALSE);
            const bool drawn = compositeStudioTexture(d, viewport, model);
            lastDraw = SUCCEEDED(saved->Apply()) && drawn;
            saved->Release();
            return lastDraw;
        }

        template <class Lookup>
        bool draw(IDirect3DDevice9* d, UINT width, UINT height, const Model& model,
                  const std::vector<Entry>& entries, Lookup lookup)
        {
            return draw(d, width, height, model, entries, lookup, [](int) -> const Mesh* { return nullptr; });
        }

        template <class Lookup, class Parts>
        bool draw(IDirect3DDevice9* d,
                  UINT width,
                  UINT height,
                  const Model& s,
                  const std::vector<Entry>& entries,
                  Lookup lookup,
                  Parts parts,
                  bool stageOnly = false,
                  const Mesh* extrasFraming = nullptr)
        {
            prologueLabels=false;
            LARGE_INTEGER begin{}, frequency{};
            QueryPerformanceCounter(&begin);
            QueryPerformanceFrequency(&frequency);
            lastDraw = false;
            lastIdentityHeaderOffset=0;
            if (!s.shop.open()) {
                shopFooter = {};
            }
            const bool customStudio = s.studioView.settings.scene == StudioViewScene::Custom;
            studioViewLightTint = s.studioView.active && !s.studioView.settings.inheritStudio && !customStudio ? s.studioView.settings.lighting().color : 0xFFFFFF;
            if(s.studioView.active && s.photo.returning) {
                const auto& previous=s.photo.returnStudioView.settings;
                const uint32_t from=previous.inheritStudio?0xFFFFFF:previous.lighting().color;
                studioViewLightTint=studioViewBlend(from,studioViewLightTint,s.photo.returnAlpha(s.clock));
            }
            triangles = drawCalls = uploads = 0;
#ifdef BODY_REVIEW
            pointerDraws = extrasPanelDraws = 0;
#endif
            ++frameSerial;
            studioClock=s.clock;
            if(!s.photo.active && !s.photo.returning && photoBackdrop) {
                photoBackdrop->Release();photoBackdrop=nullptr;photoBackdropReady=false;photoBackdropSession=-1;
            }
            if(s.photo.active && photoBackdropSession!=s.photo.originalBegan) {
                photoBackdropReady=false;photoBackdropSession=s.photo.originalBegan;
            }
            lightPhase = float(s.clock) * .42f;
            lastShadowPhase = lightPhase;
            useStudioShadow = false;
            const bool inheritedRoom = s.studioView.active && s.studioView.settings.inheritStudio;
            const bool mainStudio = (!s.studioView.active || inheritedRoom) && s.page != Page::Prize;
            prologueStyle = mainStudio
                ? s.prologueMix : 0.f;
            hotPursuitStyle=mainStudio?s.hotPursuitMix:0.f;
            pursuitWall=s.ui.hotPursuitWall>=0?studioViewSurfaceColor(s.ui.hotPursuitWall):0x234EA8;
            pursuitFloor=s.ui.hotPursuitFloor>=0?studioViewSurfaceColor(s.ui.hotPursuitFloor):0xA5BBDD;
            if(s.studioView.active && studioBackdropCode(s.studioView.settings,s.activeStyle(),s.activeBackground())==3) {
                pursuitWall=s.studioView.settings.wallColor>=0?studioViewSurfaceColor(s.studioView.settings.wallColor):0x234EA8;
                pursuitFloor=s.studioView.settings.floorColor>=0?studioViewSurfaceColor(s.studioView.settings.floorColor):0xA5BBDD;
            }
            if(hotPursuitStyle>.999f && !s.studioView.active)studioViewLightTint=studioViewPalettes[size_t(s.ui.hotPursuitLighting)].color;
            studioSurfaceWeight = 0.f;
            if (mainStudio) {
                for (int index = StaticBackground; index < studioBackgroundCount; ++index) {
                    studioSurfaceWeight += s.backgroundBlend[size_t(index)];
                }
                studioSurfaceWeight = std::clamp(studioSurfaceWeight, 0.f, 1.f) * (1.f - animatedShadowStyle());
            }
            staticMainShadow = s.activeBackground() != 0 && s.activeStyle()!=2 && mainStudio && !s.shop.open();
            darkGrayShadowWeight = mainStudio
                ? std::clamp(s.backgroundBlend[DarkGrayBackground], 0.f, 1.f) * (1.f - animatedShadowStyle()) : 0.f;
            if (!d || !s.open || (!entries.empty() && s.selected >= entries.size())) {
                return false;
            }
            presentationWidth = width;
            presentationHeight = height;
            RenderTargets targets(d);
            if (!targets.valid()) {
                return false;
            }
            IDirect3DStateBlock9* saved = nullptr;
            if (FAILED(d->CreateStateBlock(D3DSBT_ALL, &saved)) || !saved) {
                return false;
            }
            const auto oldVP = targets.view();
            occlusionQuality = s.ui.ambientOcclusion;
            mainReflectionQuality = s.renderVehicleQuality();
            mainReflectionActive = (!s.studioView.active || inheritedRoom) && !s.shop.open();
            if (!allocate(d, width, height, s.ui.antialiasing)) {
                saved->Release();
                return false;
            }
            const BOOL oldSoftware = d->GetSoftwareVertexProcessing();
            D3DDEVICE_CREATION_PARAMETERS creation{};
            d->GetCreationParameters(&creation);
            const bool mixed = (creation.BehaviorFlags & D3DCREATE_MIXED_VERTEXPROCESSING) != 0;
            if (mixed) {
                d->SetSoftwareVertexProcessing(FALSE);
            }
            fontCreate(d);
            flagsCreate(d);
            IDirect3DSurface9* surface = nullptr;
            if (FAILED(target->GetSurfaceLevel(0, &surface)) || !surface) {
                saved->Apply();
                if (mixed) {
                    d->SetSoftwareVertexProcessing(oldSoftware);
                }
                if (surface) {
                    surface->Release();
                }
                saved->Release();
                return false;
            }
            D3DVIEWPORT9 vp{0, 0, width, height, 0, 1};
            if (!targets.select(antialiasing.surface ? antialiasing.surface : surface, depth, vp)) {
                saved->Apply();
                if (mixed) {
                    d->SetSoftwareVertexProcessing(oldSoftware);
                }
                targets.restore();
                surface->Release();
                saved->Release();
                return false;
            }
            d->SetVertexShader(nullptr);
            d->SetPixelShader(nullptr);
            d->SetFVF(format);
            ownedState(d);
            d->SetRenderState(D3DRS_SCISSORTESTENABLE, FALSE);
            d->SetRenderState(D3DRS_MULTISAMPLEANTIALIAS, antialiasing.samples ? TRUE : FALSE);
            d->SetRenderState(D3DRS_FOGENABLE, FALSE);
            d->SetRenderState(D3DRS_LIGHTING, FALSE);
            d->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);
            d->SetRenderState(D3DRS_ALPHATESTENABLE, FALSE);
            d->SetRenderState(D3DRS_COLORWRITEENABLE, 15);
            d->SetRenderState(D3DRS_SRGBWRITEENABLE, FALSE);
            d->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
            d->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
            d->SetRenderState(D3DRS_BLENDOP, D3DBLENDOP_ADD);
            d->SetRenderState(D3DRS_SEPARATEALPHABLENDENABLE, FALSE);
            d->SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
            d->SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_DIFFUSE);
            d->SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
            d->SetTextureStageState(0, D3DTSS_ALPHAARG2, D3DTA_DIFFUSE);
            d->SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_DISABLE);
            d->SetSamplerState(0, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
            d->SetSamplerState(0, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
            d->SetSamplerState(0, D3DSAMP_MIPFILTER, D3DTEXF_LINEAR);
            d->SetSamplerState(0, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP);
            d->SetSamplerState(0, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);
            d->SetSamplerState(0, D3DSAMP_SRGBTEXTURE, FALSE);
            d->Clear(0, nullptr, D3DCLEAR_TARGET | D3DCLEAR_ZBUFFER | D3DCLEAR_STENCIL, 0xFF62686A, 1, 0);
            const float W = float(width), H = float(height), scale = H / 720.f;
            cursorFeedback = s.cursorPressMix;
            const Entry emptyEntry{};
            const Entry& e = entries.empty() ? emptyEntry : entries[s.selected];
            const Mesh* main = entries.empty() ? nullptr : lookup(e.id);
            D3DCAPS9 materialCaps{};
            liveryBlendSupported = SUCCEEDED(d->GetDeviceCaps(&materialCaps)) &&
                materialCaps.MaxTextureBlendStages >= 4 && materialCaps.MaxSimultaneousTextures >= 3 &&
                (materialCaps.PrimitiveMiscCaps & D3DPMISCCAPS_PERSTAGECONSTANT) != 0;
            for(auto& cached:buffers)if(cached.second.cavityBake && cached.second.bakeFrame+1<frameSerial)cached.second.cavityBake.reset();
            if(main && occlusionQuality>0 && !s.shop.open() && !s.studioView.active && !s.ui.cinematic.active) {
                if(auto* gpu=upload(d,*main)) prepareCavity(d,*main,*gpu,nullptr,0,16.);
            }
            const bool bikePose = main && (e.kind == 9 || e.kind == 10) && !s.shop.open() &&
                s.page != Page::Prize;
            if (bikePose && !s.purchase.blackView() && !(s.purchasePlate && s.plateOpen)) {
                if (bikeDisplaySource != main->serial) {
                    bikeDisplay.reset();
                    bikeDisplaySource = main->serial;
                    try {
                        bikeDisplay = bikeDisplayMesh(*main);
                    } catch (const std::bad_alloc&) {
                        // a display pose is optional; keep the valid upright mesh if memory is exhausted
                    }
                }
                if (bikeDisplay) {
                    main = bikeDisplay.get();
                }
            } else {
                bikeDisplay.reset();
                bikeDisplaySource = 0;
            }
            if (extrasFraming && bikePose) {
                if (bikeExtrasFrameSource != extrasFraming->serial) {
                    bikeExtrasFrame.reset();
                    bikeExtrasFrameSource = extrasFraming->serial;
                    try { bikeExtrasFrame = bikeDisplayMesh(*extrasFraming); }
                    catch (const std::bad_alloc&) { }
                }
                extrasFraming = bikeExtrasFrame.get();
            } else {
                bikeExtrasFrame.reset();
                bikeExtrasFrameSource = 0;
            }
            const bool keepExtrasFraming = extrasFraming && !s.ui.cinematic.active &&
                !s.studioView.active && s.ui.cinematic.mix <= .001f && s.page != Page::Prize;
            const Mesh* framing = keepExtrasFraming ? extrasFraming : main;
            const V3 framingHigh = framing ? previewFramingHigh(e, *framing) : V3{};
            const float span = framing ? std::max({framingHigh.x - framing->low.x,
                framingHigh.y - framing->low.y, framingHigh.z - framing->low.z, 2.f}) : 5.f;
            appearanceMesh = 0;
            if (s.purchase.blackView() || (s.purchasePlate && s.plateOpen)) {
                drawPurchase(d,W,H,s,e,main);
            } else if (s.shop.open() && s.shop.page != ShopPage::Closed) {
                drawTransFender(d, W, H, s, e, main, parts);
                spawnReviewDialog(d, W, H, s);
                drawPlate(d, W, H, s);
                keyboardPanel(d, W, H, s);
                if ((s.spawnReview != SpawnReview::None || s.plateOpen) && s.pointerVisible && !s.ui.controllerUsed) {
                    cursor(d, s.pointerX * W, s.pointerY * H, scale * .85f, 1);
                }
            } else if (s.page == Page::Prize) {
                prizeScene(d, W, H, s, e, main);
            } else {
                Camera cam(W, H, 5.f);
                const float zoom = std::isfinite(studioZoom) ? std::clamp(studioZoom, .65f, 1.75f) : 1.15f;
                const V3 mainFocus{0, 0, .55f};
                const float distance = std::sqrt(dot(cam.eye - mainFocus, cam.eye - mainFocus)) / (zoom * 1.04f);
                cam.eye = mainFocus + V3{0, -distance * std::cos(.15f), distance * std::sin(.15f)};
                cam.forward = unit(mainFocus - cam.eye);
                cam.right = unit(cross(cam.forward, {0, 0, 1}));
                cam.up = cross(cam.right, cam.forward);
                const double studioTime = s.ui.cinematic.active ? s.ui.cinematic.lightTime(s.clock)-s.backdropPause : s.clock-s.backdropPause;
                lastShadowPhase = float(studioTime) * .42f;
                const Paint paint = appearancePaint(e, s, main);
                const bool browseEntry = !s.enthusia && !s.studioView.active && !s.photo.active &&
                    !s.ui.cinematic.active && s.ui.cinematic.mix <= .001f;
                // Keep the floor at its settled position while models load and their entry camera moves
                Camera browseBackdrop = cam;
                Camera variantLabelCamera = cam;
                float variantLabelSize = 1.f;
                const float darkWeight = std::clamp(s.backgroundBlend[DarkGrayBackground], 0.f, 1.f) *
                                         (1.f - prologueStyle);
                browseBackdrop.focal *= 1.f + (1.06f * 1.065f - 1.f) * darkWeight;
                if (main) {
                    Camera mainCam = cam;
                    const bool protectedBike = twoWheelerPreview(e);
                    float angle = s.heading(s.clock - s.changed, protectedBike) + pi;
                    const bool normalAutomobile = (e.kind == 0 || e.kind == 1) && !s.enthusia &&
                                                  !s.studioView.active && !s.photo.active;
                    const float browseMix = normalAutomobile ? (1.f - s.ui.cinematic.mix) : 0.f;
                    const int framingClass = classIndex(e.classId);
                    const bool framingVan=e.vanBody || e.modelKey==modelNameKey("boxmaa");
                    const bool stagedEntry = (normalAutomobile || protectedBike) && browseEntry;
                    if (entryPreviewModel != e.id || entrySelectionStamp != s.changed ||
                        entrySessionStamp != s.opened || entryRenderableAt > s.clock) {
                        entryPreviewModel = e.id;
                        entrySelectionStamp = s.changed;
                        entrySessionStamp = s.opened;
                        entryRenderableAt = -1.;
                    }
                    const bool inspectionReturned=!s.studioView.active && inspectionWasVisible;
                    if (inspectionReturned) entryRenderableAt=s.clock-2.;
                    inspectionWasVisible=s.studioView.active;
                    if (browseEntry) {
                        if(auto* gpu=upload(d,*main)) {
                            if(occlusionQuality>0)prepareCavity(d,*main,*gpu,nullptr,0,16.);
                            if(entryRenderableAt<0.) entryRenderableAt=s.clock;
                        }
                    }
                    const double revealAge = browseEntry
                        ? (entryRenderableAt < 0. ? 0. : std::max(0., s.clock - entryRenderableAt))
                        : s.clock - s.changed;
                    const float entryScale = s.scale(revealAge);
                    const float targetSpan = adaptivePreviewSpan(span, compactThumbnail(e) || span < 2.8f);
                    float previewSize = stagedEntry ? targetSpan / span : (browseEntry ? entryScale : s.scale()) * targetSpan / span;
                    if (stagedEntry && !protectedBike) {
                        angle = s.heading(revealAge) + pi;
                    }
                    Camera backdropCamera = mainCam;
                    if (browseMix > 0.f) {
                        const float length = std::max(framing->high.y - framing->low.y, 1.f);
                        const float height = (framing->raisedAccessory ? framing->framingBodyHigh.z :
                            previewFramingHigh(e, *framing).z) - framing->low.z;
                        const float tall = ease((height / length - .31f) / .22f);
                        const float pitch = .15f + (.08f - .15f) * browseMix;
                        mainCam.focal *= 1.f + (.11f - .31f * tall) * browseMix;
                        mainCam.cy += H * .006f * browseMix;
                        mainCam.eye = mainFocus + V3{0, -distance * std::cos(pitch), distance * std::sin(pitch)};
                        mainCam.forward = unit(mainFocus - mainCam.eye);
                        mainCam.right = unit(cross(mainCam.forward, {0, 0, 1}));
                        mainCam.up = cross(mainCam.right, mainCam.forward);

                        // Use a rotation-independent footprint so the framing cannot bob with the turntable
                        const float width = framing->high.x - framing->low.x;
                        const float unscaledRadius = .5f * std::hypot(width, length);
                        const float safeSize = distance * .68f / unscaledRadius;
                        previewSize -= std::max(0.f, previewSize - safeSize) * browseMix;
                        const float radius = unscaledRadius * previewSize;
                        const auto tile = Carousel(W, H, s, entries.size()).box(int(s.selected));
                        const float upperLimit = H * .12f, lowerLimit = tile.y - s.lowerSelectionOffset(H) - 30.f * scale * s.paintMix - H * .040f;
                        float top = mainCam.cy, bottom = mainCam.cy;
                        for (V3 corner : {V3{0, -radius, 0}, V3{0, radius, 0},
                                          V3{0, -radius, height * previewSize}, V3{0, radius, height * previewSize}}) {
                            float x = 0, y = 0, depth = 0, rhw = 0;
                            if (mainCam.project(corner, x, y, depth, rhw)) {
                                top = std::min(top, y);
                                bottom = std::max(bottom, y);
                            }
                        }
                        const float fit = std::min(1.f, (lowerLimit - upperLimit) / std::max(1.f, bottom - top));
                        const float zoomFactor = 1.f - (1.f - fit) * browseMix;
                        mainCam.focal *= zoomFactor;
                        top = mainCam.cy + (top - mainCam.cy) * zoomFactor;
                        bottom = mainCam.cy + (bottom - mainCam.cy) * zoomFactor;
                        mainCam.cy += (std::max(0.f, upperLimit - top) -
                                       std::max(0.f, bottom - lowerLimit)) * browseMix;
                    }
                    if (browseMix>0.f && !protectedBike) {
                        const float measuredLength=std::max(.5f,framing->framingBodyHigh.y-framing->framingBodyLow.y);
                        // A long rooftop overhang can survive the area trim. Confirm that a
                        // substantial lower body exists before sizing it from the middle sections
                        const float middleLength=framing->middleBodyLength;
                        const float bodyWidth=std::max(.5f,framing->framingBodyHigh.x-framing->framingBodyLow.x);
                        const float narrowOverhang=1.f-ease((bodyWidth/measuredLength-.39f)/.07f);
                        const float compactRack = ease((middleLength-3.5f)/.6f) *
                            (1.f-ease((middleLength/measuredLength-.60f)/.07f)) * ease((framing->framingBodyHigh.z-framing->low.z-2.6f)/.4f);
                        const float lengthMix=.60f*std::max(ease((middleLength-6.7f)/.65f),compactRack) * narrowOverhang *
                            ease((measuredLength/std::max(.5f,middleLength)-1.14f)/.18f);
                        const float bodyLength=measuredLength+(std::min(measuredLength,middleLength)-measuredLength)*lengthMix;
                        const float bodyHeight=std::max(.5f,framing->framingBodyHigh.z-framing->low.z);
                        const bool monsterProfile = e.kind == 1 ||
                            (e.kind == 0 && e.handlingDrive == '4' &&
                             e.framingWheelDiameter/bodyLength >= .23f && bodyHeight/bodyLength > .40f);

                        const float radius=.5f*std::hypot(bodyWidth,bodyLength)*previewSize;
                        float left=1e9f,right=-1e9f,top=1e9f,bottom=-1e9f;
                        // A fixed full-turn envelope keeps the size steady throughout rotation
                        for (unsigned turn=0;turn<48;++turn) {
                            const float yaw=float(turn)*2.f*pi/48.f;
                            for (float z:{0.f,bodyHeight*previewSize}) {
                                float x=0,y=0,depth=0,rhw=0;
                                if (mainCam.project({radius*std::cos(yaw),radius*std::sin(yaw),z},x,y,depth,rhw)) {
                                    left=std::min(left,x);right=std::max(right,x);
                                    top=std::min(top,y);bottom=std::max(bottom,y);
                                }
                            }
                        }
                        const float upright=std::max(ease((bodyHeight/bodyLength-.40f)/.16f),
                            std::max(ease((bodyHeight/bodyWidth-1.05f)/.25f),ease((bodyHeight-2.f)/.8f)));
                        const float bodyScreenWidth=std::max(1.f,right-left);
                        const float bodyScreenHeight=std::max(1.f,bottom-top);
                        const float standardFit=std::min(W*(.615f+.085f*upright)/bodyScreenWidth,
                            H*(.44f+.18f*upright)/bodyScreenHeight);

                        // Class labels describe the catalogue, while the body dimensions identify
                        // crossover shapes such as an off-road wagon or an armored cargo van
                        const float mediumBody=ease((bodyLength-3.65f)/.55f) *
                            (1.f-ease((bodyLength-6.6f)/1.1f));
                        const float tallCar=ease((bodyHeight-1.55f)/.30f) *
                            ease((bodyHeight/bodyLength-.29f)/.075f);
                        const float utilityBody=mediumBody*tallCar*(1.f-ease((bodyHeight-2.95f)/.55f));
                        const float compactLength=1.f-ease((bodyLength-3.45f)/.45f);
                        const float bodyOverhang=framing->high.y-framing->low.y-bodyLength;
                        const float shortBody=std::max({1.f-ease((bodyHeight-1.23f)/.14f),
                            ease((bodyHeight/bodyLength-.48f)/.1f),ease((bodyOverhang-.3f)/.4f)});
                        const float utilityHeight=ease((bodyHeight-.42f)/.18f)*(1.f-ease((bodyHeight/bodyLength-.74f)/.15f));
                        const float wideFootprint=ease((bodyLength-2.5f)/.45f)*ease((bodyWidth/bodyLength-.55f)/.09f);
                        const float enclosedLowBody = ease((framing->roofBodyLength/bodyLength-.28f)/.16f) *
                            (1.f-ease((bodyHeight/bodyWidth-.68f)/.15f));
                        const float compactUtility=compactLength*shortBody*utilityHeight*(1.f-wideFootprint)*(1.f-enclosedLowBody);
                        const float uprightFit=std::min(W*.71f/bodyScreenWidth,
                            H*(.56f+.08f*upright)/bodyScreenHeight);
                        // Very short enclosed cabins need the earlier, quieter framing
                        // Keep open utility bodies and longer mini-trucks on the larger envelope
                        const float smallCabin = (1.f-ease((bodyLength-2.45f)/.25f)) *
                            ease((bodyHeight-1.16f)/.08f) * ease((framing->roofBodyLength/bodyLength-.64f)/.10f);
                        // Lightweight microcars share the compact envelope despite different roof proportions
                        // A short cab and an open bed need slightly more prominence than an enclosed cabin
                        const float lightweight = e.kind == 0 && e.handlingMass > 0.f ?
                            (1.f-ease((e.handlingMass-900.f)/50.f)) * ease((bodyLength-2.05f)/.15f) *
                            (1.f-ease((bodyLength-3.85f)/.20f)) *
                            (1.f-ease((bodyWidth-1.80f)/.12f)) *
                            (1.f-ease((bodyHeight-1.70f)/.15f)) : 0.f;
                        const float shortCabPickup = lightweight * ease((bodyHeight/bodyLength-.48f)/.06f) *
                            (1.f-ease((framing->roofBodyLength/bodyLength-.38f)/.10f));
                        const float canopyCoverage=framing->roofBodyLength/bodyLength;
                        const float compactCanopy=ease((bodyHeight-1.60f)/.20f)*
                            (1.f-ease((bodyLength-2.85f)/.30f))*
                            ease((canopyCoverage-.30f)/.10f)*(1.f-ease((canopyCoverage-.58f)/.07f));
                        const float compactFit=std::min(W*(.48f-.03f*smallCabin+.06f*shortCabPickup+.10f*compactCanopy)/bodyScreenWidth,
                            H*(.46f-.04f*smallCabin+.05f*shortCabPickup+.10f*compactCanopy)/bodyScreenHeight);
                        float boost=standardFit+(std::max(standardFit,uprightFit)-standardFit)*utilityBody;
                        boost+=(std::min(boost,compactFit)-boost)*compactUtility;
                        boost+=(std::min(boost,compactFit)-boost)*lightweight*ease((bodyLength-2.45f)/.15f);
                        const bool openCompact=e.id==424 || e.id==568 || e.id==571 || e.id==441 ||
                            e.modelKey==modelNameKey("bfinject") || e.modelKey==modelNameKey("bandit") || e.modelKey==modelNameKey("bandito") ||
                            e.modelKey==modelNameKey("rcbandit") || e.modelKey==modelNameKey("kart");
                        if(openCompact)boost=compactFit;
                        if (monsterProfile) {
                            boost = std::min(W*.62f/bodyScreenWidth,H*.52f/bodyScreenHeight);
                        }

                        // Thin protrusions may use more of the top margin once the main body
                        // has been sized. The complete mesh still bounds the turning envelope
                        const float headroom=utilityBody*ease((framing->high.z-framing->framingBodyHigh.z-.30f)/.7f);
                        const float upper = H * (framing->raisedAccessory ? .022f : .055f - .032f * headroom);
                        const auto tile = Carousel(W,H,s,entries.size()).box(int(s.selected));
                        const float lower = tile.y - s.lowerSelectionOffset(H) - 30.f*scale*s.paintMix - H*.020f;
                        for (const auto& slice : framing->framingSlices) {
                            if (slice.high < slice.low) { continue; }
                            const float bodyCeiling=framing->framingBodyHigh.z-framing->low.z;
                            if ((framing->thinUpperAccessory || framing->antennaUpperAccessory) && slice.low>bodyCeiling) { continue; }
                            const float upperHeight=(framing->thinUpperAccessory || framing->antennaUpperAccessory) ? std::min(slice.high,bodyCeiling) : slice.high;
                            for (float height : {slice.low,upperHeight}) {
                                for (float direction : {-1.f,1.f}) {
                                    float x=0,y=0,depth=0,rhw=0;
                                    if (mainCam.project({0,direction*slice.radius*previewSize,height*previewSize},x,y,depth,rhw)) {
                                        if (y < mainCam.cy) { boost=std::min(boost,(mainCam.cy-upper)/std::max(1.f,mainCam.cy-y)); }
                                        if (y > mainCam.cy) { boost=std::min(boost,(lower-mainCam.cy)/std::max(1.f,y-mainCam.cy)); }
                                    }
                                    const float radius=slice.radius*previewSize;
                                    const float centerDepth=dot(V3{0,0,height*previewSize}-mainCam.eye,mainCam.forward);
                                    // For an overhang, use the tangent of the turning circle
                                    // A projected square corner combines two mutually exclusive extrema
                                    const float tangentY=-radius*radius*mainCam.forward.y/std::max(.1f,centerDepth);
                                    const float tangentX=std::sqrt(std::max(0.f,radius*radius-tangentY*tangentY));
                                    const float centerX=W*.5f+mainCam.offsetX;
                                    const float room=direction<0.f?centerX-W*.045f:W*.955f-centerX;
                                    if (mainCam.project({direction*radius,-radius,height*previewSize},x,y,depth,rhw)) {
                                        const float originalLimit=room/std::max(1.f,std::abs(x-centerX));
                                        float rotationLimit=originalLimit;
                                        const bool tallNarrowBody = bodyHeight > 3.5f && bodyWidth/bodyLength < .40f;
                                        if ((framing->raisedAccessory || lengthMix > 0.f || tallNarrowBody) &&
                                            mainCam.project({direction*tangentX,tangentY,height*previewSize},x,y,depth,rhw)) {
                                            const float tangentRoom = framing->raisedAccessory || tallNarrowBody ? room : std::min(room,W*.365f);
                                            const float overhangLimit = tangentRoom / std::max(1.f,std::abs(x-centerX));
                                            const float relief = framing->raisedAccessory || tallNarrowBody ? 1.f : lengthMix / .60f;
                                            rotationLimit += (std::max(originalLimit,overhangLimit) - originalLimit) * relief;
                                        }
                                        boost=std::min(boost,rotationLimit);
                                    }
                                }
                            }
                        }

                        // The shorter upper cabin distinguishes an SUV from a full-length van roof
                        const float roofCoverage=framing->roofBodyLength/bodyLength;
                        const float shortRoof=ease((roofCoverage-.42f)/.10f)*
                            (1.f-ease((roofCoverage-.66f)/.065f));
                        const bool cargoCategory=framingClass==4 || framingClass==5;
                        const float suvHeight=ease((bodyHeight-1.7f)/.1f)*
                            (1.f-ease((bodyHeight-2.2f)/.25f));
                        const float suvMix=cargoCategory?0.f:utilityBody*shortRoof*suvHeight;
                        const bool rearDoors = main->cinematic.parts[size_t(CinematicComponent::RearLeftDoor)].present ||
                                               main->cinematic.parts[size_t(CinematicComponent::RearRightDoor)].present;
                        // Rear doors, a tall cabin and a shorter roof identify enclosed SUVs
                        // Cargo vans have long roofs, and pickup beds leave a much shorter cabin
                        const float enclosedRoof = ease((roofCoverage-.54f)/.065f) *
                            (1.f-ease((roofCoverage-.69f)/.025f));
                        const float fourDoorSUV = rearDoors && !cargoCategory ?
                            mediumBody * ease((bodyHeight-1.55f)/.10f) * (1.f-ease((bodyHeight-2.20f)/.18f)) * enclosedRoof : 0.f;
                        const float suvAdjustment=monsterProfile ?1.f:(1.f-.06f*suvMix*(rearDoors?1.f:.25f))*(1.f-.06f*fourDoorSUV);
                        boost*=suvAdjustment;
                        if(e.kind==0 && framingVan && !monsterProfile && roofCoverage>.5f)boost*=.86f;
                        const bool narrowUtility=bodyLength>3.8f&&bodyLength<5.3f&&bodyWidth<2.18f&&bodyHeight>1.75f&&bodyHeight<2.3f;
                        const bool tallMPV=roofCoverage>.65f&&bodyHeight/bodyWidth>1.05f;
                        const bool raisedPickup=framingClass==4&&roofCoverage>.58f&&roofCoverage<.65f;
                        if(e.kind==0&&!framingVan&&!monsterProfile&&narrowUtility&&(tallMPV||raisedPickup))boost*=.95f;
                        const bool frontDoors=main->cinematic.parts[size_t(CinematicComponent::FrontLeftDoor)].present ||
                                              main->cinematic.parts[size_t(CinematicComponent::FrontRightDoor)].present;
                        if(e.kind==0 && frontDoors && !rearDoors && !cargoCategory && !framingVan && !monsterProfile && !openCompact)
                            boost*=.95f;
                        if(e.kind==0 && frontDoors && !rearDoors && !cargoCategory && !framingVan && !monsterProfile)
                            boost*=1.f-.12f*suvMix;
                        const bool pickupBody=framingClass==4 && frontDoors && roofCoverage<.65f && bodyLength>3.8f && bodyHeight<2.6f;
                        const bool peopleCarrier=roofCoverage>.70f && bodyHeight>1.65f && bodyLength>3.8f && bodyLength<5.8f;
                        const bool camperBody=framingClass==4 && bodyLength>5.3f && bodyHeight>2.4f;
                        if(e.kind==0 && !framingVan && !monsterProfile && (pickupBody || camperBody || peopleCarrier))boost*=.90f;
                        const bool substantialSedan=frontDoors && rearDoors && !cargoCategory && !framingVan &&
                            !monsterProfile && bodyLength>4.8f && bodyHeight<1.8f && roofCoverage<.65f;
                        if(substantialSedan)boost*=1.f-.09f*ease((bodyHeight-1.35f)/.25f);
                        const bool boxCargo=cargoCategory && bodyLength>5.8f && bodyHeight>2.5f && roofCoverage>.72f;
                        if(boxCargo)boost*=1.07f;
                        if (framing->thinUpperAccessory) {
                            const float shortCabin=1.f-ease((bodyHeight-2.15f)/.30f);
                            const float tallCabin=ease((bodyHeight-3.0f)/.60f) * ease((bodyWidth/bodyLength-.33f)/.06f);
                            boost*=1.f-.06f*shortCabin-.13f*tallCabin;
                        }
                        if(e.modelKey==modelNameKey("bunger"))boost=std::min(W*.49f/bodyScreenWidth,H*.39f/bodyScreenHeight);
                        if(e.modelKey==modelNameKey("hotknife"))boost=std::min(W*.55f/bodyScreenWidth,H*.48f/bodyScreenHeight);
                        for(const char* name:{"kart","landstal","patriot","baggage","tractor","burrito","newsvan"})
                            if(e.modelKey==modelNameKey(name)){boost*=.94f;break;}
                        if(e.modelKey==modelNameKey("gusion"))boost*=1.12f;
                        mainCam.focal *= 1.f+(std::max(.2f,boost)-1.f)*browseMix;
                    }
                    if (protectedBike && !s.studioView.active && !s.photo.active && !s.enthusia) {
                        const float showroomMix = 1.f - s.ui.cinematic.mix;
                        mainCam.focal *= 1.f + .06f * showroomMix;
                        const float poseSize = bikePose ? 1.08f : 1.f;
                        const float settledSize = targetSpan / span * poseSize;
                        const float radius = .5f * std::hypot(framing->high.x - framing->low.x, framing->high.y - framing->low.y);
                        const float height = framing->high.z - framing->low.z;
                        const float upper = H * .045f;
                        const float lower = H * (.725f - 15.f * 1.30f / 720.f - .027f);
                        // A full-turn cylinder contains the mirrors and handlebars at every heading
                        const auto clearance = [&](float focal) {
                            const auto limit = [&](V3 inward) {
                                const float reach = radius * std::hypot(inward.x, inward.y) +
                                    std::max(0.f, -inward.z * height);
                                return -dot(mainCam.eye, inward) / std::max(.0001f, reach);
                            };
                            const float sideSlope = W * .465f / focal;
                            return std::min({limit(mainCam.forward * sideSlope + mainCam.right),
                                             limit(mainCam.forward * sideSlope - mainCam.right),
                                             limit(mainCam.forward * ((mainCam.cy - upper) / focal) - mainCam.up),
                                             limit(mainCam.forward * ((lower - mainCam.cy) / focal) + mainCam.up)});
                        };
                        const float closerFocal = mainCam.focal * (1.f + .065f * showroomMix);
                        const float fit = clearance(closerFocal);
                        mainCam.focal = closerFocal;
                        if (showroomMix > 0.f && settledSize > 0.f) {
                            const float fittedSize = std::min(settledSize, std::max(.001f, fit));
                            if (stagedEntry) {
                                previewSize = fittedSize / poseSize;
                            } else {
                                const float allowedRetreat = std::clamp(fit / settledSize - 1.f, 0.f, .95f);
                                const float fittedScale = 1.f + (entryScale - 1.f) * allowedRetreat / .95f;
                                previewSize += (fittedSize * fittedScale / poseSize - previewSize) * showroomMix;
                            }
                        }
                    }
                    if (!s.studioView.active && !s.photo.active && !s.enthusia && !s.shop.open() && s.page != Page::Prize) {
                        // Apply the shared showroom margin after each body has been fitted
                        const float showroomMix = 1.f - s.ui.cinematic.mix;
                        mainCam.focal *= 1.f - .06f * showroomMix;
                        const float bodyHeight = framing->framingBodyHigh.z - framing->low.z;
                        const bool allowAntennaOverhang = framing->antennaUpperAccessory && bodyHeight <= 2.5f;
                        if (!allowAntennaOverhang && framing->high.z - framing->framingBodyHigh.z > .5f) {
                            float top = mainCam.cy;
                            for (const auto& slice : framing->framingSlices) {
                                if (slice.high < slice.low) {
                                    continue;
                                }
                                for (float side : {-1.f, 1.f}) {
                                    float x, y, depth, reciprocalW;
                                    if (mainCam.project({0, side * slice.radius * previewSize, slice.high * previewSize},
                                                        x, y, depth, reciprocalW)) {
                                        top = std::min(top, y);
                                    }
                                }
                            }
                            const float upperMargin = H * .015f;
                            if (top < upperMargin) {
                                const float fit = (mainCam.cy - upperMargin) / (mainCam.cy - top);
                                mainCam.focal *= 1.f + (fit - 1.f) * showroomMix;
                            }
                        }
                    }
                    const float vehicleZoom = (s.variantSession ? s.variantBase : e).framingPercent / 100.f;
                    if (!s.studioView.active && !s.photo.active && !s.enthusia && !s.shop.open() && s.page != Page::Prize) {
                        mainCam.focal *= vehicleZoom;
                    }
                    variantLabelCamera=mainCam;
                    const float variantBodyHeight=framing->framingBodyHigh.z-framing->low.z;
                    const float variantTall=ease((variantBodyHeight-1.45f)/.55f);
                    variantLabelSize=previewSize*(1.f+(std::max(1.f,s.scale(0))-1.f)*variantTall);
                    // fit the settled pose first; feeding the dolly into camera fitting makes it pump during entry
                    if (stagedEntry && entryScale > 1.f) {
                        previewSize *= entryScale;
                    }
                    const float opacity = s.carAlpha(revealAge);
#ifdef BODY_REVIEW
                    lastCarOpacity = opacity;
#endif
                    const float materialOpacity = stagedEntry && opacity > 0.f ? 1.f : opacity;
                    if (s.enthusia) {
                        const auto pose = enthusiaPose(s.clock - s.motionBegan);
                        angle = pose.yaw;
                        mainCam.cy = H * pose.centerY;
                        const V3 targetPoint{0, 0, .55f};
                        const float distance = std::sqrt(dot(cam.eye - targetPoint, cam.eye - targetPoint)) /
                                               (pose.zoom * enthusiaFraming);
                        const float pitch = pose.pitch * pi / 180;
                        mainCam.eye = targetPoint + V3{0, -std::cos(pitch) * distance, std::sin(pitch) * distance};
                        mainCam.forward = unit(targetPoint - mainCam.eye);
                        mainCam.right = unit(cross(mainCam.forward, {0, 0, 1}));
                        mainCam.up = cross(mainCam.right, mainCam.forward);
                    }
                    if (s.ui.cinematic.mix > .001f) {
                        const auto& cv = s.ui.cinematic;
                        const float mix = cv.mix;
                        if (cv.active) {
                            angle = cv.angle(s.clock);
                        } else {
                            angle += std::remainder(cv.angle(s.clock) - angle, 2 * pi) * mix;
                        }
                        const V3 focus{0, 0, .55f};
                        const float distance = std::sqrt(dot(mainCam.eye - focus, mainCam.eye - focus)) / cv.zoom;
                        const float pitch =
                            std::atan2(mainCam.eye.z - focus.z,
                                       std::sqrt(mainCam.eye.x * mainCam.eye.x + mainCam.eye.y * mainCam.eye.y)) *
                                (1 - mix) +
                            cv.pitch * mix;
                        mainCam.eye = focus + V3{0, -std::cos(pitch) * distance, std::sin(pitch) * distance};
                        mainCam.cy += H * .015f * mix;
                        mainCam.forward = unit(focus - mainCam.eye);
                        mainCam.right = unit(cross(mainCam.forward, {0, 0, 1}));
                        mainCam.up = cross(mainCam.right, mainCam.forward);
                    }
                    const unsigned earlyContext=unsigned(s.photo.active)|(unsigned(s.photo.returning)<<1)|(unsigned(s.studioView.active)<<2)|(unsigned(inheritedRoom)<<3);
                    if(reflectionContext!=earlyContext){reflectionContext=earlyContext;mainEnvironment.invalidate();studioEnvironment.invalidate();mainEnvironmentUnavailable=false;studioEnvironmentAvailable=true;}
                    if (s.studioView.active) {
                        lightPhase = lastShadowPhase = s.renderStudioViewLightPhase();
                        if (!inheritedRoom && s.renderVehicleQuality()>0 && (main->paintMask || customStudio)) {
                            studioEnvironment.resolution(1u << (5+s.renderVehicleQuality()));
                            updateStudioEnvironment(d, s.studioView, s.clock);
                        }
                        auto& view = s.studioView;
                        if (!view.showroomCamera) {
                            const auto& c = lastCarCamera;
                            view.cameraSeed = {c.eye.x,c.eye.y,c.eye.z,c.forward.x,c.forward.y,c.forward.z,
                                c.right.x,c.right.y,c.right.z,c.up.x,c.up.y,c.up.z,
                                c.focal/c.h,c.cy/c.h,c.offsetX/c.w,c.offsetY/c.h,c.w,c.h};
                            view.seedYaw=view.yaw(s.clock);view.seedPitch=view.pitch;view.seedZoom=view.zoom;
                            view.seedSize=lastCarSize;view.seedAngle=lastCarAngle;
                            view.showroomCamera=true;
                        }
                        previewSize = view.seedSize;
                        mainCam = s.photo.active ? studioViewPhotoCamera(W,H,s.photo,s.studioView,s.clock) :
                            s.photo.returning ? studioViewPhotoCamera(W,H,returningPhotoPose(s.photo,s.studioView,s.clock),s.studioView,s.clock) :
                            studioViewCamera(W,H,s.studioView,s.clock);
                        if (!s.photo.active && !s.photo.returning) mainCam.focal *= vehicleZoom;
                        angle = s.studioView.seedAngle;
                    } else {
                        if (s.photo.active || s.photo.returning) {
                            mainCam=cinematicPhotoCamera(mainCam,s.photo.active?s.photo:returningPhotoPose(s.photo,s.studioView,s.clock));
                        }
                    }
                    BackdropTransform photoBackdropTransform;
                    if(s.photo.active || s.photo.returning){const auto pose=s.photo.active?s.photo:returningPhotoPose(s.photo,s.studioView,s.clock);photoBackdropTransform={pose.roll*pi/180.f,(mainCam.w*.5f+mainCam.offsetX)/mainCam.w,(mainCam.cy+mainCam.offsetY)/mainCam.h};}
                    if (!s.studioView.active || inheritedRoom) {
                        if (mainEnvironmentRequested != mainReflectionQuality) {
                            mainEnvironmentRequested = mainReflectionQuality;
                            mainEnvironmentResolution = 1u << (5 + std::clamp(mainReflectionQuality, 1, 4));
                            mainEnvironmentUnavailable = false;
                        }
                        if (mainReflectionQuality > 0 && !mainEnvironmentUnavailable &&
                            s.backgroundBlend[size_t(s.activeBackground())]>.999f &&
                            std::abs(s.prologueMix-float(s.activeStyle()))<.001f) {
                            const double interval = 1. / (mainReflectionQuality == 1 ? 4 :
                                mainReflectionQuality == 2 ? 8 : mainReflectionQuality == 3 ? 15 : 30);
                            const uint64_t style = uint64_t(s.activeBackground() + 1) + (studioBackgroundCount + 1) * uint64_t(s.activeStyle());
                            for (unsigned candidate = mainEnvironmentResolution; candidate >= 64; candidate >>= 1) {
                                mainEnvironment.resolution(candidate);
                                if (mainEnvironment.update(d, style, studioTime, {0, 0, .8f}, [&](const Camera& view) {
                                    ownedState(d);
                                    studio(d, view, studioTime, s.backgroundBlend, false);
                                    return true;
                                }, interval)) {
                                    mainEnvironmentResolution = candidate;
                                    break;
                                }
                                if (candidate == 64) {
                                    mainEnvironmentUnavailable = true;
                                }
                            }
                        }
                    }
                    if (!s.studioView.active) {
                        backdropCamera = browseEntry ? browseBackdrop : mainCam;
                        if (!browseEntry && browseMix > 0.f) {
                            // Reframing the car should not move the floor during ordinary browsing
                            float x = 0, originalFloor = 0, reframedFloor = 0, z = 0, rhw = 0;
                            if (cam.project({}, x, originalFloor, z, rhw) &&
                                mainCam.project({}, x, reframedFloor, z, rhw)) {
                                backdropCamera.cy += (originalFloor - reframedFloor) * (1.f - s.ui.cinematic.mix);
                            }
                        }
                        studio(d,unrolledPhotoBackdropCamera(backdropCamera,photoBackdropTransform.angle),studioTime,s.backgroundBlend,true,1.f,photoBackdropTransform);
                    }
                    if(inspectionReturned) {
                        const float orbit=std::atan2(lastCarCamera.eye.x,-lastCarCamera.eye.y);
                        returnAngleOffset=std::remainder(lastCarAngle-orbit-angle,2*pi);
                        returnAngleSelection=s.changed;returnAngleSession=s.opened;
                    }
                    if(!s.studioView.active && returnAngleSelection==s.changed && returnAngleSession==s.opened)
                        angle+=returnAngleOffset;
                    lastCarCamera = mainCam;
                    lastCarAngle = angle;
                    lastCarSize = previewSize;
                    if (bikePose && !s.studioView.active) {
                        lastCarSize *= 1.f + .08f * (1.f - std::clamp(s.ui.cinematic.mix, 0.f, 1.f));
                    }
                    lastShadowAngle = angle;
                    lastShadowSize = lastCarSize;
                    lastCarSerial = main->serial;
                    float lowX = W, lowY = H, highX = 0, highY = 0;
                    const V3 center{
                        (framing->low.x + framing->high.x) * .5f, (framing->low.y + framing->high.y) * .5f, framing->low.z};
                    const auto* origin = keepExtrasFraming ? &center : nullptr;
                    for (int z = 0; z < 2; ++z) {
                        for (int y = 0; y < 2; ++y) {
                            for (int x = 0; x < 2; ++x) {
                                V3 p = {(x ? main->high.x : main->low.x) - center.x,
                                        (y ? main->high.y : main->low.y) - center.y,
                                        (z ? main->high.z : main->low.z) - center.z};
                                p = p * lastCarSize;
                                const float co = std::cos(angle), si = std::sin(angle);
                                p = {p.x * co - p.y * si, p.x * si + p.y * co, p.z};
                                float px, py, depth, rhw;
                                if (mainCam.project(p, px, py, depth, rhw)) {
                                    lowX = std::min(lowX, px);
                                    lowY = std::min(lowY, py);
                                    highX = std::max(highX, px);
                                    highY = std::max(highY, py);
                                }
                            }
                        }
                    }
                    carHit = {lowX, lowY, highX - lowX, highY - lowY};
                    const auto* vehicle = s.ui.cinematic.active ? &s.ui.vehicle : nullptr;
                    const float rideHeight = float(s.shop.confirmedRideHeight) * .025f;
                    if (inheritedRoom) {
                        studio(d,browseBackdrop,studioTime,s.backgroundBlend,true,1.f,photoBackdropTransform);
                        if(s.renderFloorQuality()>0) shopMirror(d,*main,mainCam,angle,paint,materialOpacity,lastCarSize,rideHeight,s.shop.washed,s.renderFloorQuality(),vehicle);
                    } else if (s.studioView.active) {
                        studioViewRoom(d,
                                   mainCam,
                                   s.studioView,
                                   s.clock,
                                   *main,
                                   angle,
                                   paint,
                                   s.carAlpha(),
                                   lastCarSize,
                                   vehicle,
                                   rideHeight,
                                   s.shop.washed,photoBackdropTransform);
                    }
                    if (!s.studioView.active && s.renderFloorQuality() > 0) {
                        shopMirror(d, *main, mainCam, angle, paint, materialOpacity, lastCarSize, rideHeight,
                                   s.shop.washed, s.renderFloorQuality(), vehicle, .31f + .22f * studioSurfaceWeight, origin);
                    }
                    if(s.photo.active) {
                        if(!photoBackdrop || photoBackdropW!=width || photoBackdropH!=height) {
                            if(photoBackdrop){photoBackdrop->Release();photoBackdrop=nullptr;}
                            photoBackdropW=width;photoBackdropH=height;photoBackdropReady=false;
                            d->CreateTexture(width,height,1,D3DUSAGE_RENDERTARGET,D3DFMT_A8R8G8B8,D3DPOOL_DEFAULT,&photoBackdrop,nullptr);
                        }
                        IDirect3DSurface9* snapshot=nullptr;
                        if(photoBackdrop && SUCCEEDED(photoBackdrop->GetSurfaceLevel(0,&snapshot))) {
                            photoBackdropReady=SUCCEEDED(d->StretchRect(antialiasing.surface?antialiasing.surface:surface,nullptr,snapshot,nullptr,D3DTEXF_NONE));
                            snapshot->Release();
                        }
                    } else if(s.photo.returning && photoBackdropReady && photoBackdrop && photoBackdropW==width && photoBackdropH==height) {
                        d3dShopOverlay(d);
                        rect(d,0,0,W,H,color(0xffffff,1.f-s.photo.returnAlpha(s.clock)),photoBackdrop);
                    }
                    if (s.renderShadows()) {
                        mesh(d,
                             *main,
                             mainCam,
                             angle,
                             paint,
                             materialOpacity,
                             lastCarSize,
                             true,
                             false,
                             false,
                             vehicle,
                             false,
                             rideHeight, false, false, false, origin);
                    }
                    mesh(d,
                         *main,
                         mainCam,
                         angle,
                         paint,
                         materialOpacity,
                         lastCarSize,
                         false,
                         false,
                         false,
                         vehicle,
                         s.studioView.active && !inheritedRoom,
                         rideHeight,
                         customStudio,
                         s.shop.washed, false, origin);
                    if (stagedEntry && opacity > 0.f && opacity < 1.f) {
                        // composite the subject once so interior faces cannot stack through the body during the fade
                        studio(d, backdropCamera, studioTime, s.backgroundBlend, true, 1.f - opacity);
                    }
                } else {
                    studio(d, browseEntry ? browseBackdrop : cam, studioTime, s.backgroundBlend);
                }
                d->SetRenderState(D3DRS_ZENABLE, FALSE);
                d->SetRenderState(D3DRS_ZWRITEENABLE, FALSE);
                d->SetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
                // Crop bars belong to the photo composition and remain in the UI fade backdrop
                if(s.photo.active && !s.photo.requested)drawStudioViewPhoto(d,W,H,s,true);
                const bool modalUI = s.ui.menu.open || s.spawnReview!=SpawnReview::None || s.tutorialOpen() || s.informationOpen || s.plateOpen;
                const float reveal = modalUI ? 1.f : ease(s.interfaceReveal);
                const bool hideBrowseUI = reveal <= 0;
                bool fadingUI=false;
                if(reveal>0 && reveal<1) {
                    if (!uiBackdrop || uiBackdropW!=width || uiBackdropH!=height) {
                        if(uiBackdrop) { uiBackdrop->Release(); uiBackdrop=nullptr; }
                        uiBackdropW=width; uiBackdropH=height;
                        d->CreateTexture(width,height,1,D3DUSAGE_RENDERTARGET,D3DFMT_A8R8G8B8,D3DPOOL_DEFAULT,&uiBackdrop,nullptr);
                    }
                    IDirect3DSurface9* snapshot=nullptr;
                    if(uiBackdrop && SUCCEEDED(uiBackdrop->GetSurfaceLevel(0,&snapshot))) {
                        fadingUI=SUCCEEDED(d->StretchRect(antialiasing.surface ? antialiasing.surface : surface,nullptr,snapshot,nullptr,D3DTEXF_NONE));
                        snapshot->Release();
                    }
                }
                prologueLabels=s.ui.showroomStyle==1 && !s.ui.cinematic.active && !s.photo.active;
                const float footerOnlyReveal=(!s.ui.cinematic.active&&!s.photo.active)?ease(s.prologueFooterReveal):1.f;
                footerDrop=(1.f-reveal*footerOnlyReveal)*H*.093f;
                if (s.plateOpen) {
                    drawPlate(d, W, H, s);
                    keyboardPanel(d,W,H,s);
                    if (s.pointerVisible) cursor(d,s.pointerX*W,s.pointerY*H,scale*.85f,1);
                } else if (!s.photo.active && (!hideBrowseUI || s.spawnReview != SpawnReview::None)) {
                    if (!s.ui.cinematic.active) {
                        const float carStrip = (s.purchase.active() ? 0.f : s.page==Page::Variant ? (s.variantFromCars?1.f-s.variantArrows.alpha(s.clock):0.f) : (s.variantSession && s.page!=Page::Cars?0.f:1.f)) * (1-s.paintMix)*(1-s.ui.cinematic.mix);
                        const float colorStrip = s.selectionPanelAlpha(Page::Paint)*(1-s.ui.cinematic.mix);
                        const float liveryStrip = s.selectionPanelAlpha(Page::Livery)*(1-s.ui.cinematic.mix);
                        const float colorsOffset=s.selectionPanelOffset(Page::Paint,scale);
                        const float liveriesOffset=s.selectionPanelOffset(Page::Livery,scale);
                        const Carousel layout(W, H, s, entries.size());
                        for (int i = layout.first; i < layout.last; ++i) {
                            const auto box = layout.box(i);
                            const int edge=prologueStyle>0.f?int(W*.065f):0;
                            if(prologueStyle>0.f && (box.x<edge || box.x+box.w>W-edge))continue;
                            RECT stripClip{edge,0,int(width)-edge,int(height)};
                            d->SetScissorRect(&stripClip);
                            d->SetRenderState(D3DRS_SCISSORTESTENABLE,TRUE);
                            if (prologueStyle < 1.f) {
                                roundedRectangle(d, box.x, box.y, box.w, box.h, 4 * scale,
                                                 color(0x242829, carStrip * (1.f - prologueStyle) * .55f));
                            }
                            if (prologueStyle > 0.f) {
                                const bool selected = i == int(s.selected);
                                const float alpha = carStrip * prologueStyle;
                                const float radius = 6.8f * scale;
                                if (selected) {
                                    const float pulse = prologuePulse(s.clock);
                                    const DWORD glow = color(prologueGlow, alpha * .90f * pulse);
                                    const DWORD clear = color(prologueGlow, 0);
                                    const DWORD stroke = color(prologueOrange, alpha * pulse);
                                    prologueFrameBand(d, box, radius, -2.25f, -.75f, glow, clear);
                                    prologueFrameBand(d, box, radius, -.75f, 9.f, glow, clear);
                                    prologueFrameBand(d, box, radius, -prologueStroke, 0, stroke, stroke);
                                } else {
                                    Rect shadow = box;
                                    shadow.y += 2.2f * scale;
                                    const DWORD shade = color(0x050508, alpha * .31f);
                                    prologueFrameBand(d, shadow, radius, -2.f * scale, 2.5f * scale,
                                                      shade, color(0x050508, 0));
                                    const DWORD stroke = color(0x585F68, alpha);
                                    prologueFrameBand(d, box, radius, -3.f * scale, 0, stroke, stroke);
                                }
                            }
                            if (const Mesh* thumb = lookup(entries[i].id)) {
                                constexpr float thumbAngle = pi - .78f;
                                const int fullX = int(std::floor(box.x + 2 * scale)),
                                          fullY = int(std::floor(box.y + 2 * scale)),
                                          fullW = std::max(1, int(box.w - 4 * scale)),
                                          fullH = std::max(1, int(box.h - 4 * scale));
                                const int clipX = std::max(edge, fullX), clipY = std::max(0, fullY),
                                          right = std::min(int(width)-edge, fullX + fullW),
                                          bottom = std::min(int(height), fullY + fullH);
                                if (right > clipX && bottom > clipY) {
                                    D3DVIEWPORT9 thumbVP{
                                        DWORD(clipX), DWORD(clipY), DWORD(right - clipX), DWORD(bottom - clipY), 0, 1};
                                    d->SetViewport(&thumbVP);
                                    RECT clip{clipX, clipY, right, bottom};
                                    d->SetScissorRect(&clip);
                                    d->SetRenderState(D3DRS_SCISSORTESTENABLE, TRUE);
                                    d->Clear(0, nullptr, D3DCLEAR_ZBUFFER | D3DCLEAR_STENCIL, 0, 1, 0);
                                    Camera small = fittedThumbnail(float(fullW),
                                                                   float(fullH),
                                                                   thumb->low,
                                                                   previewFramingHigh(entries[i], *thumb),
                                                                   thumbAngle,
                                                                   thumbnailOccupancy(entries[i]));
                                    small.offsetX += float(fullX - clipX) + (float(fullW) - float(thumbVP.Width)) * .5f;
                                    small.cy += float(fullY - clipY);
                                    small.w = float(thumbVP.Width);
                                    small.h = float(thumbVP.Height);
                                    d->SetRenderState(D3DRS_ZENABLE, TRUE);
                                    if (s.ui.shadows()) {
                                        mesh(d, *thumb, small, thumbAngle, Paint{}, carStrip, 1,
                                             true, false, false, nullptr, false, 0, false, false, true);
                                    }
                                    mesh(d,
                                         *thumb,
                                         small,
                                         thumbAngle,
                                         entries[i].paints.empty() ? Paint{} : entries[i].paints[0],
                                         carStrip,
                                         1, false, false, false, nullptr, false, 0, false, false, true);
                                    d->SetRenderState(D3DRS_SCISSORTESTENABLE, FALSE);
                                    d->SetViewport(&vp);
                                    d->SetRenderState(D3DRS_ZENABLE, FALSE);
                                    d->SetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
                                }
                            }
                        }
                        d->SetRenderState(D3DRS_SCISSORTESTENABLE,FALSE);
                        if (carStrip > .01f) {
                            const auto selected = layout.box(int(s.selected));
                            if (s.page == Page::Cars && !entries.empty() && s.selected < entries.size()) {
                                marker(d,
                                       selected.x + selected.w * .5f,
                                       selected.y - 13.f * scale,
                                       1.30f * scale,
                                       carStrip * (1.f-prologueStyle) * thumbnailPulse(s.clock - s.changed));
                            }
                            if(s.page!=Page::Variant){
                            const auto caption = vehicleCaption(e, s.ui);
                            label(d,
                                  caption,
                                  W * .5f,
                                  H * (.82f+.036f*prologueStyle) + 25 * scale * s.paintMix+s.lowerSelectionOffset(H),
                                  fitted(caption, (22+4*prologueStyle) * scale, W * .86f),
                                  carStrip*(1.f-s.variantArrows.alpha(s.clock)),
                                  true, 0, false);
                            }
                            const BrowseBar bar(W, H, s, entries.size());
                            if(prologueStyle<1.f) {
                                rect(d, bar.track.x, bar.track.y, bar.track.w, bar.track.h, color(0x171D1D, carStrip*(1.f-prologueStyle)));
                                rect(d, bar.thumb.x, bar.thumb.y, bar.thumb.w, bar.thumb.h, color(0x737978, carStrip*(1.f-prologueStyle)));
                            }
                            if(prologueStyle>0.f) {
                                const float alpha=carStrip*prologueStyle;
                                constexpr int dots=49;
                                const float start=W*.085f, pitch=W*.83f/(dots-1);
                                const float position=entries.size()>1?std::clamp((float(s.selected)+s.scroll-s.scrollTarget())/float(entries.size()-1),0.f,1.f)*(dots-1):0.f;
                                for(int dot=0;dot<dots;++dot) {
                                    const float active=1.f-ease((std::abs(dot-position)-2.f)/1.2f);
                                    const float radius=4.2f*scale;
                                    const UIRect dotBox{start+dot*pitch-radius,H*.8376667f-radius+s.lowerSelectionOffset(H),2*radius,2*radius};
                                    pngIcon(d,L"prologue-dot.png",dotBox,alpha,0x363636);
                                    if(active>0.f)pngIcon(d,L"prologue-dot.png",dotBox,alpha*active,0xFFB52C);
                                }
                                const float blink=.35f+.65f*(.5f+.5f*std::cos(float(s.clock)*2.f*pi*8.f));
                                for(int direction:{-1,1}) {
                                    const float x=direction<0?W*.045f:W*.955f,y=layout.y+28.f*scale;
                                    pngIcon(d,direction<0?L"prologue-arrow-left.png":L"prologue-arrow-right.png",
                                        {x-29.f*scale,y-21.f*scale,58.f*scale,42.f*scale},alpha*blink*((s.variantArrows.visible && s.variantMorphFromThumb)?0.f:1.f-s.variantArrows.alpha(s.clock)),0xFFB52C);
                                }
                            }
                        }
                        if (colorStrip > .01f) {
                            const size_t n = std::max(size_t(1), e.paints.size());
                            for (size_t i = 0; i < n; ++i) {
                                const auto p = e.paints.empty() ? Paint{} : e.paints[i];
                                auto box = paintBox(W, H, i, n);
                                box.y += colorsOffset;
                                if (prologueStyle < 1.f) {
                                    drawSelectionChip(d, box, scale, colorStrip * (1.f - prologueStyle), i == s.paint,
                                                      &p, main ? paintSlotCount(main->paintMask) : 2, nullptr);
                                }
                                if (prologueStyle > 0.f) {
                                    auto circle = paintBox(W, H, i, n, 1.f);
                                    circle.y += colorsOffset;
                                    prologuePaintChip(d, circle, p, i == s.paint, colorStrip * prologueStyle,
                                                      s.clock, main ? main->paintMask : uint8_t(1));
                                }
                            }
                            const Paint& selectedPaint = e.paints.empty() ? paint : e.paints[std::min(s.paint,e.paints.size()-1)];
                            std::string paintLabel =
                                selectedPaint.name.empty() ? "Paint " + std::to_string(s.paint + 1) + " / " + std::to_string(n)
                                                   : selectedPaint.name;
                            const unsigned displayedSlots = main ? paintSlotCount(main->paintMask) : 2;
                            for (unsigned slot = 2; slot < displayedSlots; ++slot) {
                                paintLabel += " / " + paintNames.name(selectedPaint.ids[slot], selectedPaint.rgb[slot]);
                            }
                            label(d,
                                  paintLabel,
                                  W * .5f,
                                  H * .830f + colorsOffset,
                                  fitted(paintLabel, 19 * scale, W * .8f),
                                  colorStrip,
                                  true, 0, false);
                        }
                        if (liveryStrip > .01f) {
                            for (size_t i = 0; i < s.liveries.size(); ++i) {
                                auto b = liveryBox(W, H, i, s.liveries.size());
                                b.y+=liveriesOffset;
                                drawSelectionChip(d, b, scale, liveryStrip, i == s.livery, nullptr,
                                                  0, &s.liveries[i]);
                            }
                            const std::string name = s.livery == 0 ? "No Livery" : "Livery " + std::to_string(s.livery);
                            label(d, name, W * .5f, H * .830f + liveriesOffset, 19 * scale, liveryStrip, true);
                        }
                        const float variantGroupAlpha=s.variantArrows.alpha(s.clock);
                        const float variantGroupRise=s.variantArrowRise()*scale;
                        if(variantGroupAlpha>.001f)
                            label(d,"Select the vehicle's variant",W*.5f,H*.78f+variantGroupRise,24*scale,variantGroupAlpha,true);
                        const float variantArrowAlpha=s.variantArrows.alpha(s.clock);
                        if(variantArrowAlpha>.001f){
                            const float blink=.35f+.65f*(.5f+.5f*std::cos(float(s.clock)*2.f*pi*8.f));
                            const float motion=ease(float((s.clock-s.variantArrowMorphBegan)/.25));
                            const float rise=s.variantArrowRise()*scale;
                            for(int direction:{-1,1}){
                                float x=direction<0?W*.065f+29.f*scale:W*.935f-29.f*scale;
                                float y=H*.44f+21.f*scale;
                                if(s.variantMorphFromThumb){
                                    const float fromX=direction<0?W*.045f:W*.955f;
                                    const float fromY=H*.725f+28.f*scale+s.lowerSelectionOffset(H);
                                    x=fromX+(x-fromX)*motion;y=fromY+(y-fromY)*motion;
                                }
                                pngIcon(d,direction<0?L"prologue-arrow-left.png":L"prologue-arrow-right.png",
                                    {x-29.f*scale,y-21.f*scale+rise,58.f*scale,42.f*scale},variantArrowAlpha*blink,0xFFB52C);
                            }
                        }
                        float dealerHeaderOffset=0;
                        if(s.page!=Page::Variant){
                        auto logo = [&](bool brand, float centerX, float top, float maxW, float maxH, float alpha) {
                            unsigned iw = 0, ih = 0;
                            auto* t = logos.get(d, e.modelKey, brand, iw, ih);
                            if (!t || !iw || !ih) {
                                return false;
                            }
                            const float fit = std::min(maxW / iw, maxH / ih);
                            rect(d, centerX - iw * fit * .5f, top, iw * fit, ih * fit, color(0xFFFFFF, alpha), t);
                            return true;
                        };
                        unsigned identityWidth=0,identityHeight=0;
                        const bool hasIdentity=!galleryTitle.empty()||s.ui.collectionLogo||(s.ui.brandLogo&&logos.get(d,e.modelKey,true,identityWidth,identityHeight)&&identityWidth&&identityHeight);
                        const float identityMix=hasIdentity?s.titleMix():0.f;
                        const bool carLogo =
                            !s.ui.favoritesOnly && s.ui.carLogo && logo(false, W * .77f, prologueLabels?80.f*scale:H*.065f, W * .4f, H * .13f, prologueLabels?1.f:1 - identityMix);
                        if (!carLogo && (!s.ui.favoritesOnly || !entries.empty())) {
                            const auto& name = e.title.empty() ? e.name : e.title;
                            const auto regular = textStyle(false);
                            const auto baseStyle = titleFont ? TextStyle{titleFont,
                                                                     titleWidths,
                                                                     float(titleFontEm),
                                                                     float(titleFontCell),
                                                                     regular.widthScale}
                                                         : regular;
                            const auto style = [&]() -> TextStyle {
                                if(!e.titleFontOverride.empty()){
                                    static const std::map<std::string,std::pair<const wchar_t*,const wchar_t*>> choices={{"times new roman",{L"",L"Times New Roman"}},{"michroma",{L"Michroma-Regular.ttf",L"Michroma"}},{"damion",{L"Damion-Regular.ttf",L"Damion"}},{"kalam",{L"Kalam-Bold.ttf",L"Kalam"}},{"racing sans one",{L"RacingSansOne-Regular.ttf",L"Racing Sans One"}},{"liberation sans",{L"LiberationSans-Regular.ttf",L"Liberation Sans"}},{"liberation sans bold",{L"LiberationSans-Bold.ttf",L"Liberation Sans"}}};
                                    const auto selected=choices.find(e.titleFontOverride);
                                    if(selected!=choices.end()){
                                        auto& saved=modelFontAtlases[e.titleFontOverride];if(!saved){saved=std::make_unique<ModelFontAtlas>();saved->asset.load((shopAssetRoot/L"fonts"/selected->second.first).wstring(),selected->second.second,e.titleFontOverride=="liberation sans bold"||e.titleFontOverride=="kalam"?FW_BOLD:FW_NORMAL);}
                                        fontAtlas(d,saved->texture,saved->widths,saved->asset,64,128,e.titleFontOverride=="times new roman"?L"Times New Roman":nullptr,true,16);
                                        if(saved->texture)return {saved->texture,saved->widths,64,128,1.f,16};
                                    }
                                }
                                if (e.classId == 1 || e.classId == 4 || e.classId == 5 || e.classId == 11) {
                                    fontAtlas(d, shopSerifFont, shopSerifWidths, prizeNameAsset, 48, 80, L"Times New Roman");
                                    if (shopSerifFont) {
                                        return {shopSerifFont, shopSerifWidths, 48, 80, 1.f};
                                    }
                                } else if (e.classId == 2 || e.classId == 3 || e.classId == 7) {
                                    fontAtlas(d, scriptTitleFont, scriptTitleWidths, scriptTitleAsset,
                                              64, 128, nullptr, true, 16);
                                    if (scriptTitleFont) {
                                        return {scriptTitleFont, scriptTitleWidths, 64, 128, 1.f, 16};
                                    }
                                } else if (e.classId == 12) {
                                    fontAtlas(d, shopHeadingFont, shopHeadingWidths, shopHeadingAsset, 64, 128);
                                    if (shopHeadingFont) {
                                        return {shopHeadingFont, shopHeadingWidths, 64, 128, 1.f};
                                    }
                                } else if (e.classId == 8) {
                                    fontAtlas(d, bikeTitleFont, bikeTitleWidths, bikeTitleAsset, 64, 128, nullptr, true, 8);
                                    if (bikeTitleFont) {
                                        return {bikeTitleFont, bikeTitleWidths, 64, 128, 1.f, 8};
                                    }
                                }
                                return baseStyle;
                            }();
                            label(d,
                                  name,
                                  W * .77f,
                                  (prologueLabels?80.f*scale:H*.065f),
                                  fitted(name, (e.classId == 2 || e.classId == 3 || e.classId == 7 ? 58.f : 50.f) * scale,
                                         W * .40f, style),
                                  prologueLabels?1.f:1 - identityMix,
                                  true,
                                  0,
                                  style);
                        }
                        unsigned brandWidth=0,brandHeight=0,nameWidth=0,nameHeight=0;
                        const bool pairAvailable=s.ui.brandLogo && s.ui.carLogo &&
                            logos.get(d,e.modelKey,true,brandWidth,brandHeight) && brandWidth && brandHeight &&
                            logos.get(d,e.modelKey,false,nameWidth,nameHeight) && nameWidth && nameHeight;
                        const bool dealerAtLeft=prologueLabels || (pairAvailable && !galleryTitle.empty() && s.ui.dealershipLogo);
                        dealerHeaderOffset=dealerAtLeft&&!prologueLabels?52.f*scale:0.f;
                        lastIdentityHeaderOffset=dealerHeaderOffset;
                        const bool brandLogo =
                            !s.ui.favoritesOnly && !(s.ui.dealershipLogo&&!galleryTitle.empty()&&!dealerAtLeft) && !(prologueLabels&&!galleryTitle.empty()) && s.ui.brandLogo && logo(true, prologueLabels?W*.20f:W*.80f, prologueLabels?80.f*scale:H*.065f, W * .30f, H * .12f, prologueLabels?1.f:identityMix);
                        if (!s.ui.favoritesOnly && (!galleryTitle.empty()||s.ui.collectionLogo) && ((!brandLogo || dealerAtLeft) && !(prologueLabels && brandLogo && galleryTitle.empty()))) {
                            if (!collectionTried) {
                                collectionTried = true;
                                collectionLogo = galleryTitle.empty()?iconDictionary.load(d, assetPath(shopAssetRoot/L"icons.txd"), collectionPath.stem().wstring()):VehicleLogos::load(d,collectionPath);
                            }
                            if(!galleryTitle.empty() && collectionLogo.texture) {
                                D3DLOCKED_RECT pixels{};if(SUCCEEDED(collectionLogo.texture->LockRect(0,&pixels,nullptr,D3DLOCK_READONLY))){bool visible=false;for(unsigned y=0;y<collectionLogo.height&&!visible;++y){const auto* row=static_cast<const uint8_t*>(pixels.pBits)+y*pixels.Pitch;for(unsigned x=0;x<collectionLogo.width;++x)if(row[4*x+3]){visible=true;break;}}collectionLogo.texture->UnlockRect(0);if(!visible){collectionLogo.texture->Release();collectionLogo={};}}
                            }
                            if ((galleryTitle.empty()||s.ui.dealershipLogo) && collectionLogo.texture && collectionLogo.width && collectionLogo.height) {
                                const float fit = std::min((dealerAtLeft&&!prologueLabels?W*.32f:W*.34f) / collectionLogo.width,
                                                           (dealerAtLeft&&!prologueLabels?40.f*scale:H*.15f) / collectionLogo.height);
                                rect(d, dealerAtLeft?46.f*scale:W * .79f - collectionLogo.width * fit * .5f, dealerAtLeft?(prologueLabels?80.f:19.f)*scale:H * .065f,
                                     collectionLogo.width * fit, collectionLogo.height * fit,
                                     color(0xFFFFFF, dealerAtLeft?1.f:identityMix), collectionLogo.texture);
                            } else if (!galleryTitle.empty()) {
                                fontAtlas(d, shopSerifFont, shopSerifWidths, prizeNameAsset, 48, 80, L"Times New Roman");
                                const auto heading = shopSerifFont ? TextStyle{shopSerifFont, shopSerifWidths, 48, 80, 1.f} : textStyle(true);
                                label(d, galleryTitle, dealerAtLeft?(prologueLabels?58.f:46.f)*scale:W * .79f, dealerAtLeft?(prologueLabels?80.f:19.f)*scale:H * .079f,
                                      fitted(galleryTitle, (dealerAtLeft&&!prologueLabels?30.f:37.f) * scale, W * (dealerAtLeft&&!prologueLabels?.34f:.38f), heading), dealerAtLeft?1.f:identityMix, !dealerAtLeft, 0, heading);
                            } else {
                                label(d, e.brand, dealerAtLeft?46.f*scale:W * .80f, dealerAtLeft?(prologueLabels?80.f:19.f)*scale:H * .085f, 26 * scale, dealerAtLeft?1.f:identityMix, !dealerAtLeft);
                                label(d, "motor collection", dealerAtLeft?46.f*scale:W * .80f, dealerAtLeft?(prologueLabels?110.f:44.f)*scale:H * .128f, 13 * scale, dealerAtLeft?1.f:identityMix, !dealerAtLeft);
                            }
                        }
                        }
                        const std::string controls = s.purchase.active() ? (s.ui.controllerUsed ? "CROSS Accept" : "RETURN Accept") :
                            showroomControlHint(s.page, s.ui.controllerUsed, s.liveries.size() > 1,
                                                s.hasExtras(), s.selectionHasColors,s.galleryFavorites);
                        std::string info = e.information;
                        if (e.handlingValid && !e.customInformation) {
                            wchar_t measure[4]{};
                            const bool imperial = s.ui.unitFormat == 2 ||
                                (s.ui.unitFormat == 0 && GetLocaleInfoW(LOCALE_USER_DEFAULT, LOCALE_IMEASURE,
                                                                      measure, 4) && measure[0] == L'1');
                            char details[192]{};
                            std::snprintf(details, sizeof(details),
                                "Type: %s  \x1f  Mass: %.0f %s  \x1f  Limit: %.0f %s  \x1f  Gears: %u",
                                e.handlingDrive == '4' ? "AWD" : e.handlingDrive == 'F' ? "FWD" :
                                e.handlingDrive == 'R' ? "RWD" : "--",
                                e.handlingMass * (imperial ? 2.20462262f : 1.f), imperial ? "LB" : "KG",
                                e.topSpeed * (imperial ? .621371192f : 1.f), imperial ? "MPH" : "KM/H",
                                e.handlingGears);
                            info = details;
                        }
                        if (!e.power.empty()) {
                            info += "    Power: " + e.power;
                        }
                        if (!e.torque.empty()) {
                            info += "    Torque: " + e.torque;
                        }
                        const auto help = contextualHelp(s, W, H, &e);
                        const bool describe = footerHelp.describe(help, s.ui.menu.focus(), s.clock);
                        const bool handling = !prologueLabels && help.empty() && s.status.empty() && !describe &&
                                              s.handlingFooterVisible();
                        std::string message = controls;
                        if (describe) {
                            message = help;
                        } else if (help.empty() && !s.status.empty()) {
                            message = s.status;
                        } else if (help.empty() && handling) {
                            message = info;
                        }
                        const bool heavy = !s.purchase.active() && s.clock < s.heavyUntil;
                        if (heavy) {
                            message = "Heavy. Why are things so heavy in the future? Is there a problem with the Earth's gravitational pull?";
                        }
                        if(prologueLabels && s.page!=Page::Variant){
                            // Presentation-only game-performance figures; native handling is never modified
                            const bool powerValid=e.handlingValid&&std::isfinite(e.handlingMass)&&e.handlingMass>0&&std::isfinite(e.handlingAcceleration)&&e.handlingAcceleration>0&&std::isfinite(e.topSpeed)&&e.topSpeed>0;
                            const double power=std::clamp(double(e.handlingMass)*std::max(0.f,e.handlingAcceleration)*.25*(std::max(0.f,e.topSpeed)/7.2)/745.7,0.,5000.);
                            const double band=e.handlingEngine=='D'?2800.:e.kind==9?9000.:6000.;
                            const double torque=power*7121./band/9.80665;
                            char powerText[64]{},torqueText[64]{};std::snprintf(powerText,sizeof(powerText),"%.0f BHP / %.0f rpm",power,band);std::snprintf(torqueText,sizeof(torqueText),"%.2f kgfm / %.0f rpm",torque,band*.7);
                            const std::string values[4]={e.handlingDrive=='4'?"4WD":e.handlingDrive=='F'?"FF":e.handlingDrive=='R'?"2WD":"--",e.power.empty()?(powerValid?powerText:"Power unavailable"):e.power,e.torque.empty()?(powerValid?torqueText:"Torque unavailable"):e.torque,std::to_string(int(e.handlingMass))+" kg"};
                            const float xs[4]={.045f,.155f,.45f,.81f},ws[4]={.10f,.285f,.35f,.145f};
                            for(int i=0;i<4;++i){UIRect box{W*xs[i],18*scale,W*ws[i],38*scale};buttonBackdrop(d,"prologue-handling",box,1,false);
                                const float size=fitted(values[i],20*scale,box.w-16*scale,false);float x=box.x+(box.w-textWidth(values[i],size,false))*.5f;
                                std::istringstream words(values[i]);std::string word;while(words>>word){const bool white=i==0||(!word.empty()&&std::isdigit(static_cast<unsigned char>(word[0])));if(white)label(d,word,x,box.y-3.f*scale,size,1,false,0,false);else{text(d,word,x+scale,box.y-2.f*scale,size,color(0xFFFFFF,.35f),false,0,false);text(d,word,x,box.y-3.f*scale,size,color(0),false,0,false);}x+=textWidth(word+" ",size,false);}
                            }
                        }
                        if (s.showDealerPrices && s.interfaceReveal>0 && !entries.empty()) {
                            if(s.page!=Page::Variant&&!prologueLabels)drawVehicleAccount(d, W, scale, e, paint, s.dealerBalance);
                            if (e.price >= 0 && s.page!=Page::Variant) {
                                const float x = (prologueLabels?87.f:63.f) * scale;
                                const float y = (prologueLabels?155.f:(s.ui.classFilter >= 0 || s.ui.countryFilter >= 0 ? 112.f : 91.f)) * scale+dealerHeaderOffset;
                                shopPriceMark(d, x, y, scale, true);
                                const std::string price = shopMoney(e.price);
                                if(prologueLabels)label(d,price,127*scale,y-19*scale,34.667f*scale,1,false,0,true);
                                else{
                                text(d, price, 104 * scale, y - 17 * scale, 34.667f * scale,
                                     color(0x21150D, .8f), false, 0, true);
                                text(d, price, 103 * scale, y - 19 * scale, 34.667f * scale,
                                     color(0xFFFFFF), false, 0, true);
                                }
                            }
                        }
                        const bool emptyFavorites = s.ui.favoritesOnly && entries.empty();
                        const float savedFooterFade=uiFade;uiFade*=footerOnlyReveal;
                        if (s.interfaceReveal>0 || s.ui.menu.open) {
                            rect(d, 0, H * .907f+footerDrop, W, H * .093f, color(0));
                        }
                        if ((s.interfaceReveal>0 || s.ui.menu.open) && !emptyFavorites) {
                            drawFooterText(d, W, H, message, heavy || describe || handling || !s.status.empty(),
                                           s.clock, !heavy, !handling);
                            const FooterLayout footer(H);
                            if (!prologueLabels && !heavy && s.page==Page::Cars && !s.purchase.active() && !(s.purchasePlate && s.plateOpen)) {
                                label(d,
                                  std::to_string(entries.empty() ? 0 : s.selected + 1) + " / " +
                                      std::to_string(entries.size()),
                                  W * .94f, footer.countY + footerDrop, footer.countHeight, 1, true);
                            }
                        }
                        uiFade=savedFooterFade;
                        if(s.page!=Page::Variant && !prologueLabels){
                        const float cx = 63 * scale, cy = 47 * scale+dealerHeaderOffset;
                        if (flags && !emptyFavorites) {
                            const float index = float(e.country);
                            rect(d,
                                 cx - 17 * scale,
                                 cy - 13.26f * scale,
                                 34 * scale,
                                 26.52f * scale,
                                 0xFFFFFFFF,
                                 flags,
                                 std::fmod(index,16.f)/16.f,
                                 std::floor(index/16.f)/float((countryCount+15)/16),
                                 (std::fmod(index,16.f)+1)/16.f,
                                 (std::floor(index/16.f)+1)/float((countryCount+15)/16));
                        }
                        if (!emptyFavorites) {
                            const int countryHeading = s.ui.singleCountryHeading();
                            if (countryHeading >= 0) {
                                fontAtlas(d, shopSerifFont, shopSerifWidths, prizeNameAsset, 48, 80, L"Times New Roman");
                                const auto heading = shopSerifFont ? TextStyle{shopSerifFont, shopSerifWidths, 48, 80, 1.f} : textStyle(true);
                                const auto title = localization.countryShowroom(countryHeading, countryLabel(Country(countryHeading)));
                                label(d, title, 104 * scale, 28 * scale + dealerHeaderOffset,
                                      fitted(title, 34 * scale, W * .36f, heading), 1, false, 0, heading);
                            } else {
                                label(d, e.category, 104 * scale, 19 * scale+dealerHeaderOffset, 26 * scale);
                            }
                        } else if (s.hasAvailableFavorites) {
                            if (s.ui.classFilter >= 0) {
                                label(d, classNames[size_t(s.ui.classFilter)], 104 * scale, 19 * scale, 26 * scale);
                            } else if (s.ui.countryFilter >= 0) {
                                label(d, countryLabel(Country(s.ui.countryFilter)), 104 * scale, 19 * scale, 26 * scale);
                            }
                        }
                        if (!emptyFavorites && s.ui.singleCountryHeading() < 0 && (s.ui.countryFilter >= 0 || s.ui.classFilter >= 0)) {
                            label(d,
                                  (s.ui.countryFilter >= 0
                                           ? (s.ui.countryFilter == 0 ? "UNASSIGNED"
                                                                      : countryLabel(Country(s.ui.countryFilter)))
                                           : "") +
                                      (s.ui.classFilter >= 0 ? (s.ui.countryFilter >= 0 ? " / " : "") + std::string(classNames[size_t(s.ui.classFilter)])
                                                             : ""),
                                  104 * scale,
                                  56 * scale+dealerHeaderOffset,
                                  11 * scale);
                        }
                        }
                        if (entries.empty()) {
                            label(d,
                                  s.ui.favoritesOnly ? (s.hasAvailableFavorites ? "NO FAVORITES IN THIS FILTER - CHANGE FILTER IN SETTINGS" : "NO FAVORITES YET - UP / SQUARE ADDS A VEHICLE")
                                                     : "NO CARS IN THIS FILTER - RMB / SELECT CHANGES FILTER",
                                  W * .5f,
                                  H * .50f,
                                  19 * scale,
                                  1,
                                  true);
                        }
                    }
                    if (s.ui.cinematic.active && (s.interfaceReveal>0 || s.ui.menu.open)) {
                        std::string controls = s.ui.controllerUsed ? "CIRCLE Return" : "BACKSPACE Return";
                        if (s.ui.menu.allowHotspots) {
                            controls += s.ui.controllerUsed ? "    L1+R1 Explode" : "    T Explode";
                        }
                        if (s.ui.vehicle.wheelsTurned()) controls += s.ui.controllerUsed ? "    SQUARE+L1 Reset" : "    R Reset";
                        controls += s.ui.controllerUsed ? "    SELECT Settings    SQUARE+TRIANGLE Info    L3 Hide UI" : "    RMB Settings    I Info    H Hide UI";
                        const auto help = contextualHelp(s, W, H);
                        const bool describe = footerHelp.describe(help, s.ui.menu.focus(), s.clock);
                        rect(d, 0, H * .907f+footerDrop, W, H * .093f, 0xFF000000);
                        drawFooterText(d, W, H, describe ? help : controls, describe, s.clock);
                    }
                    if (s.searching || s.searchOpacity() > .001f) {
                        drawSearch(d, W, H, s);
                    }
                    const bool notice = !s.searchNotice.empty() && s.clock < s.searchUntil;
                    if (notice) {
                        drawSearchNotice(d, W, H, s);
                    } else if (!prologueLabels && !s.plateOpen && !s.searching && s.searchOpacity() <= .001f && !entries.empty() &&
                               s.selected < entries.size() && s.ui.countryNotice(entries[s.selected].country, false, false)) {
                        drawCountryNotice(d, W, H);
                    }
                    if (main && s.ui.cinematic.active && s.hotspotsEnabled() && !s.ui.menu.open && !s.plateOpen &&
                        s.spawnReview == SpawnReview::None && !s.tutorialOpen()) {
                        drawHotspots(d, *main, s.ui.vehicle, s.carAlpha());
                    }
                    keyboardPanel(d, W, H, s);
                    studioMenu(d, W, H, s);
                    if (s.postSelectionCinematic && s.ui.cinematic.active && !s.appearanceReady && !s.ui.menu.open &&
                        s.spawnReview == SpawnReview::None && !s.tutorialOpen()) {
                        const std::string message = s.status.empty() ? "Preparing customization preview..." : s.status;
                        const float boxWidth = std::min(W * .7f, 720 * scale);
                        rect(d, (W - boxWidth) * .5f, H * .86f, boxWidth, 36 * scale, color(0x080B0D, .94f));
                        label(d,
                              message,
                              W * .5f,
                              H * .86f + 6 * scale,
                              fitted(message, 12 * scale, boxWidth - 28 * scale),
                              1,
                              true);
                    }
                    spawnReviewDialog(d, W, H, s);
                    drawCountryPicker(d,W,H,s);
                    if (!s.vehicleWarningOpen && !s.purchase.active() && s.pointerVisible && (!s.ui.cinematic.active || s.ui.menu.open ||
                                             s.spawnReview != SpawnReview::None || s.plateOpen ||
                                             s.clock - s.ui.pointerMoved < 2.5)) {
                        cursor(d, s.pointerX * W, s.pointerY * H, scale * .85f, 1);
                    }
                } else if (s.photo.active && reveal>0) {
                    if(main && !s.photo.hidden && !s.photo.requested && s.hotspotsEnabled())
                        drawHotspots(d,*main,s.ui.vehicle,s.carAlpha());
                    drawStudioViewPhoto(d, W, H, s);
                }
                if(s.purchase.active() && s.purchase.studioView()) drawPurchase(d,W,H,s,e,main);
                if(fadingUI) rect(d,0,0,W,H,color(0xffffff,1.f-reveal),uiBackdrop);
                footerDrop=0;
            }
            if (s.informationOpen || s.tutorialOpen()) {
                drawInformation(d, W, H, s);
            }
            drawVehicleWarning(d,W,H,s);
            if (s.photo.active && !s.photo.requested && s.clock - s.photo.flashBegan < .32) {
                rect(d,0,0,W,H,color(0xFFFFFF,1.f-ease(float((s.clock-s.photo.flashBegan)/.32))));
            }
            const float blackout =
                s.shop.page == ShopPage::Closed ? std::max(s.blackAlpha(), s.shop.fade(s.clock)) : s.blackAlpha();
            if (s.fade.action==CloseAction::Spawn) rect(d,0,0,W,H,color(0));
            if (blackout > 0) {
                rect(d, 0, 0, W, H, color(0x000000, blackout));
            }
            const bool resolved = targets.primary() && antialiasing.resolve(d, surface, s.ui.antialiasing);
            const bool composited = resolved && (stageOnly || compositeStudioTexture(d, oldVP, s));
            const bool stateRestored = SUCCEEDED(saved->Apply());
            if (mixed) {
                d->SetSoftwareVertexProcessing(oldSoftware);
            }
            const bool restored = targets.restore();
            surface->Release();
            saved->Release();
            if (!composited || !stateRestored || !restored) {
                return false;
            }
            lastDraw = !stageOnly;
            LARGE_INTEGER end{};
            QueryPerformanceCounter(&end);
            cpuMs = 1000. * double(end.QuadPart - begin.QuadPart) / double(frequency.QuadPart);
            return true;
        }
    };
}
