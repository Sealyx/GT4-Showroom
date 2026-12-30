#pragma once
#include "Renderer.hpp"
#include "RuntimeModels.hpp"
#include "RegisteredNames.hpp"
#include "RuntimeColors.hpp"
#include "UserInterface/PaintNames.hpp"
#include "UserInterface/InputState.hpp"
#include "UserInterface/KeyboardInput.hpp"
#include "FrontendState.hpp"
#include "DriverSeat.hpp"
#include "Handling.hpp"
#include "NativeTexture.hpp"
#include "PreviewPlate.hpp"
#include "HookEntry.hpp"
#include "TextureSnapshot.hpp"
#include <memory>

namespace gt4::game
{
    template <class T> T& at(uintptr_t p)
    {
        return *reinterpret_cast<T*>(p);
    }

    template <class T> T& field(void* p, size_t o)
    {
        return *reinterpret_cast<T*>(static_cast<uint8_t*>(p) + o);
    }

    inline bool applyPlateSymbols(void* texture, const char* text)
    {
        const std::string value(text, 8);
        if (!plateHasSymbols(value)) {
            return true;
        }
        std::array<uint8_t, 64 * 16> mask{};
        if (!plateSymbolMask(value, mask)) {
            return false;
        }
        void* raster = nullptr;
        void* charset = nullptr;
        void* charsetRaster = nullptr;
        const uint8_t* charsetPixels = nullptr;
        int charsetStride = 0;
        if (!gta::read(uintptr_t(texture), raster) || !raster ||
            field<int>(raster, 12) != 64 || field<int>(raster, 16) != 16 || field<int>(raster, 20) != 32 ||
            !gta::read(0xC3EF5C, charset) || !charset || !gta::read(uintptr_t(charset), charsetRaster) || !charsetRaster ||
            !gta::read(0xC3EF78, charsetPixels) || !charsetPixels ||
            !gta::read(uintptr_t(charsetRaster) + 24, charsetStride) || charsetStride < 32 * 4 || charsetStride > 16384) {
            return false;
        }
        DWORD ink = 0;
        unsigned darkest = 766;
        for (unsigned y = 0; y < 16; ++y) {
            std::array<DWORD, 8> row{};
            if (!gta::reader(uintptr_t(charsetPixels) + size_t(y) * size_t(charsetStride), row.data(), sizeof(row))) {
                return false;
            }
            for (DWORD color : row) {
                const unsigned light = (color & 255) + ((color >> 8) & 255) + ((color >> 16) & 255);
                if (light < darkest) {
                    darkest = light;
                    ink = color;
                }
            }
        }
        auto* pixels = reinterpret_cast<uint8_t*(__cdecl*)(void*, uint8_t, int)>(0x7FB2D0)(raster, 0, 3);
        if (!pixels) {
            return false;
        }
        const int stride = field<int>(raster, 24);
        const bool valid = stride >= 64 * 4 && stride <= 16384;
        if (valid) {
            for (unsigned y = 0; y < 16; ++y) {
                for (unsigned x = 0; x < 64; ++x) {
                    const unsigned alpha = mask[size_t(y) * 64 + x];
                    if (!alpha) {
                        continue;
                    }
                    auto& pixel = reinterpret_cast<DWORD*>(pixels + size_t(y) * stride)[x];
                    DWORD blended = pixel & 0xFF000000;
                    for (unsigned channel : {0u, 8u, 16u}) {
                        const unsigned background = (pixel >> channel) & 255;
                        const unsigned foreground = (ink >> channel) & 255;
                        blended |= ((background * (255 - alpha) + foreground * alpha + 127) / 255) << channel;
                    }
                    pixel = blended;
                }
            }
        }
        reinterpret_cast<void*(__cdecl*)(void*)>(0x7FAEC0)(raster);
        return valid;
    }

    // this is the vehicle's owned reference, never the shared model's plate material
    inline bool applySpawnPlate(void* vehicle, const std::string& text)
    {
        if (text.empty()) {
            return true;
        }
        void* original = nullptr;
        if (!vehicle || !gta::read(uintptr_t(vehicle) + 0x588, original)) {
            return false;
        }
        if (!original) {
            return true;
        }
        constexpr std::array<uint8_t, 8> createPrefix{{0x53, 0x8A, 0x5C, 0x24, 0x0C, 0x80, 0xFB, 0xFF}};
        constexpr std::array<uint8_t, 8> destroyPrefix{{0x56, 0x8B, 0x74, 0x24, 0x08, 0x8B, 0x56, 0x54}};
        std::array<uint8_t, 8> create{}, destroy{};
        void* charset = nullptr;
        void* pixels = nullptr;
        if (!gta::read(0x6FDEA0, create) || create != createPrefix ||
            !gta::read(0x7F3820, destroy) || destroy != destroyPrefix ||
            !gta::read(0xC3EF5C, charset) || !charset || !gta::read(0xC3EF78, pixels) || !pixels) {
            return false;
        }
        return replacePlateTexture(field<void*>(vehicle, 0x588), text,
            [](const char* nativeText) {
                void* texture = reinterpret_cast<void*(__cdecl*)(const char*, uint8_t)>(0x6FDEA0)(nativeText, 255);
                if (texture && !applyPlateSymbols(texture, nativeText)) {
                    reinterpret_cast<bool(__cdecl*)(void*)>(0x7F3820)(texture);
                    return static_cast<void*>(nullptr);
                }
                return texture;
            },
            [](void* texture) {
                reinterpret_cast<bool(__cdecl*)(void*)>(0x7F3820)(texture);
            });
    }

    struct Matrix
    {
        V3 right;
        uint32_t a;
        V3 up;
        uint32_t b;
        V3 forward;
        uint32_t c;
        V3 pos;
        uint32_t d;
    };

    inline V3 point(const Matrix& m, V3 p)
    {
        return m.pos + m.right * p.x + m.up * p.y + m.forward * p.z;
    }

    inline bool supported()
    {
        auto* b = reinterpret_cast<uint8_t*>(GetModuleHandleW(nullptr));
        if (uintptr_t(b) != 0x400000) {
            return false;
        }
        auto* dos = reinterpret_cast<IMAGE_DOS_HEADER*>(b);
        if (dos->e_magic != IMAGE_DOS_SIGNATURE) {
            return false;
        }
        auto* pe = reinterpret_cast<IMAGE_NT_HEADERS*>(b + dos->e_lfanew);
        return pe->Signature == IMAGE_NT_SIGNATURE && pe->FileHeader.Machine == IMAGE_FILE_MACHINE_I386 &&
               pe->OptionalHeader.SizeOfImage >= 0x900000 &&
               (at<uint32_t>(0x401000) == 0x53EC8B55 || at<uint32_t>(0x401000) == 0x16197BE9);
    }

    inline bool vehicleInfo(void* p)
    {
        uintptr_t vt = 0, fn = 0;
        if (!p || !gta::read(uintptr_t(p), vt) || !gta::read(vt + 16, fn) || !qb::readableCode(fn, 1)) {
            return false;
        }
        return reinterpret_cast<uint8_t(__thiscall*)(void*)>(fn)(p) == 6;
    }

    inline void notification(const char* text)
    {
        reinterpret_cast<void(__cdecl*)(const char*, bool, bool, bool)>(0x588BE0)(text, false, false, false);
    }

#ifdef GTA_NATIVE_PREVIEW_TEST
    inline void* (*previewPlayer)(int) = nullptr;
#endif

    inline void* player()
    {
#ifdef GTA_NATIVE_PREVIEW_TEST
        if (previewPlayer) {
            return previewPlayer(-1);
        }
#endif
        return reinterpret_cast<void*(__cdecl*)(int)>(0x56E210)(-1);
    }

    inline void* pad()
    {
        return reinterpret_cast<void*(__cdecl*)(int)>(0x53FB70)(0);
    }

    inline bool mission()
    {
        return reinterpret_cast<bool(__cdecl*)()>(0x464D50)();
    }

    inline V3 position(void* p)
    {
        void* m = field<void*>(p, 0x14);
        return m ? field<V3>(m, 0x30) : field<V3>(p, 4);
    }

    inline bool flag(uintptr_t address)
    {
        return at<uint8_t>(address) != 0;
    }

    inline bool userPaused()
    {
        return flag(0xB7CB49);
    }

    inline bool codePaused()
    {
        return flag(0xB7CB48);
    }

    inline bool externalCamera()
    {
        constexpr uintptr_t cameraController = 0xB6F0D8;
        constexpr uintptr_t gameTimeScale = 0xB7CB64;
        return at<uint32_t>(cameraController) != 0 || at<float>(gameTimeScale) <= 0.f;
    }

    inline void* renderCamera()
    {
        auto** current = at<void**>(0xC97B24);
        return current ? *current : nullptr;
    }

    inline bool menu()
    {
        return readFrontendState().menuActive();
    }

    inline bool loading()
    {
        return at<int>(0xC8D4C0) != 9 || readFrontendState().loadingData();
    }

    struct OpenState : OpenGate
    {
        FrontendState frontend;
    };

    inline OpenState openState(bool focus)
    {
        OpenState g;
        g.gameState = at<int>(0xC8D4C0);
        g.frontend = readFrontendState();
        g.loadingData = g.frontend.loadingData();
        g.menu = g.frontend.menuActive();
        g.userPause = userPaused();
        g.codePause = codePaused();
        g.focus = focus;
        g.cutscene = flag(0xB5F851) || flag(0xB5F852);
        g.enex = at<int>(0x96A7CC);
        if (g.gameState == 9 && !g.loadingData) {
            g.externalCamera = externalCamera();
            void* p = player();
            g.alive = p && field<float>(p, 0x540) > 0;
            g.inVehicle = p && (field<uint32_t>(p, 0x46C) & 0x100) != 0;
        }
        return g;
    }
#ifdef GTA_NATIVE_PREVIEW_TEST
    inline IDirect3DDevice9* (*previewDevice)() = nullptr;

    inline IDirect3DDevice9* device()
    {
        return previewDevice ? previewDevice() : nullptr;
    }
#else
    inline IDirect3DDevice9* device()
    {
        return reinterpret_cast<IDirect3DDevice9*(__cdecl*)()>(0x7F9D50)();
    }
#endif
    inline std::vector<Paint> paints(void* mi)
    {
        const int n = std::min(8, int(field<uint8_t>(mi, 0x2D0)));
        std::vector<Paint> out;
        for (int i = 0; i < std::max(n, 1); ++i) {
            Paint p;
            for (int j = 0; j < 4; ++j) {
                p.ids[j] = n ? field<uint8_t>(mi, 0x2B0 + j * 8 + i) : uint8_t(1);
                gta::vehicleColor(p.ids[j], p.rgb[j]);
            }
            p.name = paintNames.name(p.ids[0], p.rgb[0]);
            if (p.rgb[1] != p.rgb[0]) {
                p.name += " / " + paintNames.name(p.ids[1], p.rgb[1]);
            }
            out.push_back(p);
        }
        return out;
    }

    inline Entry entry(int id, void* mi)
    {
        Entry e;
        e.id = id;
        e.modelKey = field<uint32_t>(mi, 4);
        e.modelName = registeredNames.find(id, e.modelKey);
        if (e.modelName.empty() && vanillaVehicle(id) &&
            e.modelKey == modelNameKey(countryDefaults[size_t(id - 400)].model)) {
            e.modelName = countryDefaults[size_t(id - 400)].model;
        }
        e.kind = field<int>(mi, 0x3C);
        const float frontWheel = field<float>(mi,0x40), rearWheel = field<float>(mi,0x44);
        if (std::isfinite(frontWheel) && std::isfinite(rearWheel) &&
            frontWheel > 0 && rearWheel > 0 && frontWheel < 5 && rearWheel < 5)
            e.framingWheelDiameter = std::min(frontWheel,rearWheel);

        e.classId = field<int8_t>(mi, 0x4D);
        e.category = classLabel(e.classId);
        char key[9]{};
        std::memcpy(key, static_cast<uint8_t*>(mi) + 0x32, 8);
        const char* t = *key ? reinterpret_cast<const char*(__thiscall*)(void*, const char*)>(0x6A0050)(
                                   reinterpret_cast<void*>(0xC1B340), key)
                             : nullptr;
        char buffer[128]{};
        size_t i = 0;
        if (t) {
            for (; i < 100 && t[i]; ++i) {
                buffer[i] = uint8_t(t[i]) < 128 ? t[i] : '?';
            }
        }
        e.displayNameResolved=resolvedGxtDisplay(buffer);
        e.name = *buffer && std::strcmp(buffer, "NULL") ? buffer
                                                        : (*key ? std::string(key) : "Vehicle " + std::to_string(id));
        e.paints = paints(mi);
        const auto h = handling(field<uint16_t>(mi, 0x4A));
        e.topSpeed = h.valid ? h.limit : -1;
        e.price = h.price;
        e.handlingMass = h.mass;
        e.handlingAcceleration=h.acceleration;e.handlingEngine=h.engine;
        e.handlingGears = h.gears;
        e.handlingDrive = h.drive;
        e.handlingValid = h.valid;
        e.information = stats(h);
        return e;
    }

    inline void preserveRemapColors(void* vehicle)
    {
        if (vehicle) {
            field<uint8_t>(vehicle, 0x42F) |= 4;
        }
    }

    inline void writePaint(void* vehicle, const Paint& paint)
    {
        if (vehicle) {
            for (int i = 0; i < 4; ++i) {
                field<uint8_t>(vehicle, 0x434 + size_t(i)) = paint.ids[i];
            }
        }
    }

    // let the plugins finish their first render, then put all four chosen colors back. no surprise respray, please
    template <class Prepare, class Apply>
    bool finalizeVehicleAppearance(void* vehicle, const Entry& entry, size_t choice, Prepare prepare, Apply apply)
    {
        if (!vehicle) {
            return false;
        }
        Paint selected;
        const bool hasPaint = !entry.paints.empty();
        if (hasPaint) {
            const auto& paint = entry.paints[std::min(choice, entry.paints.size() - 1)];
            std::copy(std::begin(paint.ids), std::end(paint.ids), std::begin(selected.ids));
        }
        const bool prepared = prepare(vehicle, entry.id);
        apply(vehicle);
        if (hasPaint) {
            writePaint(vehicle, selected);
        }
        return prepared;
    }

    inline int extrasModel = -1, extrasSeed = -1;
    inline std::array<int8_t, 2> extraComponents{{-2, -2}};

    inline int previewSeed(int id)
    {
        return int((uint32_t(id) * 1664525u + 1013904223u) & 0x7FFFFFFF);
    }

    inline void seedVehicle(void* vehicle, int id)
    {
        if (auto module = GetModuleHandleW(L"VehFuncs.asi")) {
            using Seed = void(__cdecl*)(void*, int);
            if (auto set = reinterpret_cast<Seed>(GetProcAddress(module, "Ext_SetCarSeed"))) {
                set(vehicle, id == extrasModel && extrasSeed >= 0 ? extrasSeed : previewSeed(id));
            }
        }
    }

    inline int extraChoice = -2, extraSecondChoice = -2;

    struct ComponentChoiceScope
    {
        std::array<int8_t, 2> saved;

        explicit ComponentChoiceScope(int model)
            : saved{{at<int8_t>(0x8A6458), at<int8_t>(0x8A6459)}}
        {
            if (model != extrasModel) {
                return;
            }
            const std::array<int, 2> choices{{extraChoice, extraSecondChoice}};
            for (size_t slot = 0; slot < choices.size(); ++slot) {
                if (choices[slot] != -2) {
                    at<int8_t>(0x8A6458 + slot) = int8_t(choices[slot]);
                } else if (extraComponents[slot] != -2) {
                    at<int8_t>(0x8A6458 + slot) = extraComponents[slot];
                }
            }
        }

        ~ComponentChoiceScope()
        {
            at<int8_t>(0x8A6458) = saved[0];
            at<int8_t>(0x8A6459) = saved[1];
        }
    };

    inline void queue(int id)
    {
        reinterpret_cast<void(__cdecl*)(int, int)>(0x4087E0)(id, 0);
    }

    inline void pumpStreaming()
    {
        reinterpret_cast<void(__cdecl*)()>(0x40E3A0)();
    }

    inline void request(int id)
    {
        queue(id);
        reinterpret_cast<void(__cdecl*)(bool)>(0x40EA10)(false);
    }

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
        const std::unordered_map<void*,uint8_t>* lampAlpha=nullptr;
        void (*observeLamp)(const char*,const char*,uint8_t,uint8_t,bool)=nullptr;
    };

    inline void* __cdecl extractAtomic(void* atomic, void* data)
    {
        auto& c = *static_cast<Extract*>(data);
        ++c.out->visitedAtomics;
        if (!(field<uint8_t>(atomic, 2) & 4) || c.count >= 120000) {
            return atomic;
        }
        void *g = field<void*>(atomic, 0x18), *f = field<void*>(atomic, 4);
        if (!g || !f || (c.visible && !c.visible(f))) {
            ++c.out->hiddenAtomics;
            return atomic;
        }
        if (field<uint32_t>(g, 8) & 0x01000000) {
            ++c.out->nativeOnly;
            return atomic;
        }
        const char* node = reinterpret_cast<const char*(__cdecl*)(void*)>(0x72FB30)(f);
        if (!previewHighDetail(node, uintptr_t(field<void*>(atomic, 0x48)))) {
            return atomic;
        }
        auto* mat = static_cast<Matrix*>(reinterpret_cast<void*(__cdecl*)(void*)>(0x7F0990)(f));
        if (!mat) {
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
        if (!pos || !materials || nv < 3 || nv > 500000 || nm < 1 || nm > 1024) {
            return atomic;
        }
        auto capture = [&](void* material, auto enumerate) {
            if (!material || c.count >= 120000) {
                return;
            }
            bool owned = false;
            for (int i = 0; i < nm; ++i) {
                if (materials[i] == material) {
                    owned = true;
                    break;
                }
            }
            if (!owned) {
                return;
            }
            Batch b;
            void* tex = field<void*>(material, 0);
            std::array<char, 33> textureName{};
            if (tex) {
                gta::read(uintptr_t(tex) + 0x10, textureName);
            }
            textureName[32] = 0;
            const bool plate =
                blankPreviewPlate(textureName.data(), node, tex && tex == c.plateTexture, material == c.plateMaterial);
            const uint32_t rgba = field<uint32_t>(material, 4);
            const uint32_t rgb = ((rgba & 255) << 16) | (rgba & 0xFF00) | ((rgba >> 16) & 255);
            b.rgb = previewMaterialColor(rgb);
            b.alpha = float(rgba >> 24) / 255.f;
            if(c.lampAlpha && b.alpha==0.f && _strnicmp(textureName.data(),"vehiclelights",13)==0){
                const auto lamp=c.lampAlpha->find(material);
                if(lamp!=c.lampAlpha->end()){const float restored=capturedLampAlpha(lamp->second,b.alpha,textureName.data(),node);if(c.observeLamp)c.observeLamp(node,textureName.data(),lamp->second,uint8_t(rgba>>24),restored!=b.alpha);if(restored!=b.alpha){b.alpha=restored;b.rgb=0xFFFFFF;}}
            }

            b.component = c.component ? c.component(f, c.componentFrames) : -1;
            constexpr uint32_t markers[] = {0x3CFF00, 0xFF00AF, 0x00FFFF, 0xFF00FF};
            for (int j = 0; j < 4; ++j) {
                if (rgb == markers[j]) {
                    b.paint = j;
                }
            }
            if (c.paintSlots) {
                const auto slot = c.paintSlots->find(material);
                if (slot != c.paintSlots->end()) {
                    b.paint = slot->second;
                }
            }
            if(c.lampAlpha && c.lampAlpha->count(material)){b.paint=-1;b.rgb=0xFFFFFF;}
            if (b.paint >= 0) {
                b.rgb = 0xFFFFFF;
                c.out->paintMask |= uint8_t(1u << b.paint);
            }
            if (plate) {
                b.rgb = 0xE5E4DD;
                b.alpha = 1;
                b.paint = -1;
            }
            if (tex && !plate) {
                const auto address = textureAddresses(field<uint32_t>(tex, 0x50));
                b.addressU = address.first;
                b.addressV = address.second;
            }
            if (!plate) { b.textureName = textureName; }
            b.remap = !plate && _strnicmp(textureName.data(), "remap", 5) == 0;
            const auto bound = plate ? NativeTextureView{} : nativeTexture(tex, at<int>(0xB4E9E0));
            if (bound.declared) {
                ++c.out->declaredTextures;
                if (!bound.texture) {
                    ++c.out->missingTextures;
                }
                if (bound.unsupported) {
                    ++c.out->unsupportedTextures;
                }
            }
            if (bound.texture) {
                std::vector<uint8_t> lockedCopy;
                int lockedStride = 0;
                void* charset = nullptr;
                void* pixels = nullptr;
                void* raster = nullptr;
                if (!c.textures.copies.count(bound.texture) && gta::read(0xC3EF5C, charset) && tex == charset &&
                    gta::read(0xC3EF78, pixels) && pixels && gta::read(uintptr_t(charset), raster) && raster) {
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
                        desc.Height == unsigned(height) && desc.Format == D3DFMT_A8R8G8B8) {
                        lockedCopy.resize(size_t(lockedStride) * size_t(height));
                        if (!gta::reader(uintptr_t(pixels), lockedCopy.data(), lockedCopy.size())) {
                            lockedCopy.clear();
                        }
                    }
                }
                b.texture = c.textures.get(device(), bound.texture,
                                           lockedCopy.empty() ? nullptr : lockedCopy.data(), size_t(lockedStride));
                if (c.observeTexture && b.texture) {
                    c.observeTexture(textureName.data(), tex, b.texture, false);
                }
                c.out->textureCaptureFailed |= b.texture == nullptr;
                if (!b.texture && c.out->failedTexture.empty()) {
                    c.out->failedTexture = textureName.data();
                    D3DSURFACE_DESC desc{};
                    if (SUCCEEDED(bound.texture->GetLevelDesc(0, &desc))) {
                        c.out->failedTextureFormat = unsigned(desc.Format);
                        c.out->failedTextureWidth = desc.Width;
                        c.out->failedTextureHeight = desc.Height;
                    }
                }
                c.out->textureBytes = c.textures.bytes;
                std::array<void*, 16> dirtTextures{};
                if (gta::read(0xC02BD0, dirtTextures) && dirtTextures[0] &&
                    std::find(dirtTextures.begin(), dirtTextures.end(), tex) != dirtTextures.end()) {
                    const auto clean = nativeTexture(dirtTextures[0], at<int>(0xB4E9E0));
                    if (clean.texture && clean.uScale == bound.uScale && clean.vScale == bound.vScale &&
                        clean.uOffset == bound.uOffset && clean.vOffset == bound.vOffset) {
                        b.cleanTexture = c.textures.get(device(), clean.texture);
                        if (c.observeTexture && b.cleanTexture) {
                            c.observeTexture(textureName.data(), dirtTextures[0], b.cleanTexture, true);
                        }
                        c.out->textureCaptureFailed |= b.cleanTexture == nullptr;
                        c.out->textureBytes = c.textures.bytes;
                    }
                }
            }
            enumerate([&](uint16_t ia, uint16_t ib, uint16_t ic) {
                if (c.count >= 120000 || ia >= nv || ib >= nv || ic >= nv || ia == ib || ib == ic || ia == ic) {
                    return;
                }
                const uint16_t ids[] = {ia, ib, ic};
                const V3 pp[] = {point(*mat, pos[ia]), point(*mat, pos[ib]), point(*mat, pos[ic])};
                for (auto p : pp) {
                    if (!std::isfinite(p.x) || !std::isfinite(p.y) || !std::isfinite(p.z)) {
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
                for (int n = 0; n < 3; ++n) {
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
            if (b.vertices.empty()) {
                if (b.texture) {
                    b.texture->Release();
                }
                if (b.cleanTexture) {
                    b.cleanTexture->Release();
                }
            } else {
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
        if (header) {
            if (header->meshes > 4096 || header->total > 2000000 || header->offset > 65536 || header->flags > 1) {
                useHeader = false;
            }
            uint64_t total = 0;
            if (useHeader) {
                auto* meshes = reinterpret_cast<NativeMesh*>(reinterpret_cast<uint8_t*>(header) +
                                                            sizeof(Header) + header->offset);
                for (unsigned i = 0; i < header->meshes; ++i) {
                    total += meshes[i].count;
                    if (total > header->total || !meshes[i].indices) {
                        useHeader = false;
                        break;
                    }
                }
                useHeader = useHeader && total == header->total;
            }
        }
        if (useHeader) {
            auto* meshes = reinterpret_cast<NativeMesh*>(reinterpret_cast<uint8_t*>(header) +
                                                        sizeof(Header) + header->offset);
            for (unsigned i = 0; i < header->meshes && c.count < 120000; ++i) {
                const auto& mesh = meshes[i];
                capture(mesh.material, [&](auto emit) {
                    previewTriangles(mesh.indices, mesh.count, header->flags, size_t(nv), 120000 - c.count, emit);
                });
            }
        } else {
            struct Tri
            {
                uint16_t v[3], m;
            };

            const int nt = field<int>(g, 0x10);
            auto* tris = field<Tri*>(g, 0x2C);
            if (!tris || nt < 1 || nt > 120000) {
                return atomic;
            }
            for (int mi = 0; mi < nm && c.count < 120000; ++mi) {
                capture(materials[mi], [&](auto emit) {
                    for (int ti = 0; ti < nt && c.count < 120000; ++ti) {
                        const auto& t = tris[ti];
                        if (t.m == mi) {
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
        if (!vehicleInfo(mi)) {
            return {};
        }
        if (!gta::modelReady(id)) {
            return {};
        }
        mi = gta::modelInfo(id);
        if (!vehicleInfo(mi)) {
            return {};
        }
        reinterpret_cast<void(__thiscall*)(void*)>(0x4C4BA0)(mi);
        auto** vt = field<void**>(mi, 0);
        const uint8_t comps[2] = {at<uint8_t>(0xB4E478), at<uint8_t>(0xB4E479)};
        ComponentChoiceScope components(id);
        void* clump = reinterpret_cast<void*(__thiscall*)(void*)>(vt[11])(mi);
        std::unique_ptr<Mesh> out = std::make_unique<Mesh>();
        if (clump) {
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

    struct PauseLease : PauseOwnership
    {
        void begin()
        {
            PauseOwnership::begin(userPaused(), [] {
                reinterpret_cast<void(__cdecl*)()>(0x561AF0)();
            });
        }

        void maintain()
        {
            PauseOwnership::maintain(userPaused(), menu(), codePaused(), [] {
                reinterpret_cast<void(__cdecl*)()>(0x561AF0)();
            });
        }

        void end()
        {
            PauseOwnership::end(menu(), [] {
                reinterpret_cast<void(__cdecl*)()>(0x561B00)();
            });
        }
    };

    inline void* spawn(const Entry& e, size_t choice, std::string& error, float clearance = 2.6f,
                       bool claimingReward = false, const V3* fixedPosition = nullptr, float fixedHeading = 0, bool restrictMission = true)
    {
        void* p = player();
        if (!vehicleInfo(gta::modelInfo(e.id))) {
            error = "Vehicle is no longer registered";
            return nullptr;
        }
        if (!p || field<float>(p, 0x540) <= 0 || (field<uint32_t>(p, 0x46C) & 0x100) ||
            flag(0xB5F851) || flag(0xB5F852)) {
            error = "Return to normal gameplay on foot before spawning";
            return nullptr;
        }
        // a reward placement uses the active world area, which can differ from the ped's area tag
        const bool indoors = claimingReward ? at<int>(0xB72914) != 0 : field<uint8_t>(p, 0x2F) != 0;
        if (indoors) {
            error = "Go outdoors before spawning";
            return nullptr;
        }
        if (restrictMission && mission()) {
            error = "Leave the active mission before spawning";
            return nullptr;
        }
        if (e.kind == 6) {
            error = "Rail vehicles require a train placement tool";
            return nullptr;
        }
        if (!gta::modelReady(e.id)) {
            request(e.id);
        }
        if (!gta::modelReady(e.id)) {
            error = "Vehicle streaming failed";
            return nullptr;
        }
        const V3 base = fixedPosition ? *fixedPosition : position(p);
        const float heading = field<float>(p, 0x558);
        V3 pos{};
        bool found = false;
        for (int r = 0; r < (fixedPosition ? 1 : 4) && !found; ++r) {
            for (int a = 0; a < (fixedPosition ? 1 : 8) && !found; ++a) {
                const float angle = heading + a * pi / 4;
                pos = {base.x - std::sin(angle) * (clearance + r * 3),
                       base.y + std::cos(angle) * (clearance + r * 3),
                       base.z + 6};
                if (fixedPosition) pos = base + V3{0,0,6};
                bool hit = false;
                float z = 0;
                if (e.kind == 5) {
                    hit = reinterpret_cast<bool(__cdecl*)(float, float, float, float*, int, int)>(0x6E8580)(
                        pos.x, pos.y, pos.z, &z, 0, 0);
                } else {
                    z = reinterpret_cast<float(__cdecl*)(float, float, float, bool*, void**)>(0x5696C0)(
                        pos.x, pos.y, pos.z, &hit, nullptr);
                }
                if (!hit || std::abs(z - base.z) > 12) {
                    continue;
                }
                pos.z = z + .08f;
                bool blocked = false;
                for (int k = 0; k < 5; ++k) {
                    V3 test = pos + V3{float(k == 1   ? 1
                                             : k == 2 ? -1
                                                      : 0),
                                       float(k == 3   ? 1.6f
                                             : k == 4 ? -1.6f
                                                      : 0),
                                       1.1f};
                    if (reinterpret_cast<void*(__cdecl*)(V3, float, void*, bool, bool, bool, bool, bool, bool)>(
                            0x569E20)(test, .8f, p, true, true, true, true, true, false)) {
                        blocked = true;
                    }
                }
                if (!blocked) {
                    found = true;
                }
            }
        }
        if (!found) {
            error = e.kind == 5 ? "Move near clear water to spawn this boat" : "No clear nearby spawn space";
            return nullptr;
        }

        struct Pool
        {
            void* objects;
            uint8_t* flags;
            int count;
        };

        auto* pool = at<Pool*>(0xB74494);
        bool free = false;
        if (pool && pool->count > 0 && pool->count < 100000) {
            for (int i = 0; i < pool->count; ++i) {
                if (pool->flags[i] & 0x80) {
                    free = true;
                    break;
                }
            }
        }
        if (!free) {
            error = "Vehicle pool is full";
            return nullptr;
        }
        ComponentChoiceScope components(e.id);
        void* v = reinterpret_cast<void*(__cdecl*)(int, V3, bool)>(0x431F80)(e.id, pos, false);
        if (!v) {
            error = "Vehicle pool is full";
            return nullptr;
        }
        seedVehicle(v, e.id);
        reinterpret_cast<void(__thiscall*)(void*, float)>(0x43E0C0)(v, fixedPosition ? fixedHeading : sideOnHeading(base, pos));
        field<uint32_t>(v, 0x4F8) = 1;
        if (!e.paints.empty()) {
            const auto& paint = e.paints[std::min(choice, e.paints.size() - 1)];
            writePaint(v, paint);
        }
        reinterpret_cast<void(__thiscall*)(void*, int)>(0x6D5D70)(v, 1);
        reinterpret_cast<void(__thiscall*)(void*)>(0x446F90)(v);
        reinterpret_cast<void(__thiscall*)(void*)>(0x532B00)(v);
        return v;
    }
}
