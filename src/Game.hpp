#pragma once
#include "Rendering/Renderer.hpp"
#include "RuntimeModels.hpp"
#include "RegisteredNames.hpp"
#include "RuntimeColors.hpp"
#include "UserInterface/PaintNames.hpp"
#include "UserInterface/InputState.hpp"
#include "UserInterface/KeyboardInput.hpp"
#include "FrontendState.hpp"
#include "DriverSeat.hpp"
#include "Handling.hpp"
#include "Rendering/NativeTexture.hpp"
#include "Rendering/PreviewPlate.hpp"
#include "HookEntry.hpp"
#include "Rendering/TextureSnapshot.hpp"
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
        if (!plateHasSymbols(value))
        {
            return true;
        }
        std::array<uint8_t, 64 * 16> mask{};
        if (!plateSymbolMask(value, mask))
        {
            return false;
        }
        void* raster = nullptr;
        void* charset = nullptr;
        void* charsetRaster = nullptr;
        const uint8_t* charsetPixels = nullptr;
        int charsetStride = 0;
        if (!gta::read(uintptr_t(texture), raster) || !raster || field<int>(raster, 12) != 64 ||
            field<int>(raster, 16) != 16 || field<int>(raster, 20) != 32 || !gta::read(0xC3EF5C, charset) || !charset ||
            !gta::read(uintptr_t(charset), charsetRaster) || !charsetRaster || !gta::read(0xC3EF78, charsetPixels) ||
            !charsetPixels || !gta::read(uintptr_t(charsetRaster) + 24, charsetStride) || charsetStride < 32 * 4 ||
            charsetStride > 16384)
        {
            return false;
        }
        DWORD ink = 0;
        unsigned darkest = 766;
        for (unsigned y = 0; y < 16; ++y)
        {
            std::array<DWORD, 8> row{};
            if (!gta::reader(uintptr_t(charsetPixels) + size_t(y) * size_t(charsetStride), row.data(), sizeof(row)))
            {
                return false;
            }
            for (DWORD color : row)
            {
                const unsigned light = (color & 255) + ((color >> 8) & 255) + ((color >> 16) & 255);
                if (light < darkest)
                {
                    darkest = light;
                    ink = color;
                }
            }
        }
        auto* pixels = reinterpret_cast<uint8_t*(__cdecl*)(void*, uint8_t, int)>(0x7FB2D0)(raster, 0, 3);
        if (!pixels)
        {
            return false;
        }
        const int stride = field<int>(raster, 24);
        const bool valid = stride >= 64 * 4 && stride <= 16384;
        if (valid)
        {
            for (unsigned y = 0; y < 16; ++y)
            {
                for (unsigned x = 0; x < 64; ++x)
                {
                    const unsigned alpha = mask[size_t(y) * 64 + x];
                    if (!alpha)
                    {
                        continue;
                    }
                    auto& pixel = reinterpret_cast<DWORD*>(pixels + size_t(y) * stride)[x];
                    DWORD blended = pixel & 0xFF000000;
                    for (unsigned channel : {0u, 8u, 16u})
                    {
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
        if (text.empty())
        {
            return true;
        }
        void* original = nullptr;
        if (!vehicle || !gta::read(uintptr_t(vehicle) + 0x588, original))
        {
            return false;
        }
        if (!original)
        {
            return true;
        }
        constexpr std::array<uint8_t, 8> createPrefix{{0x53, 0x8A, 0x5C, 0x24, 0x0C, 0x80, 0xFB, 0xFF}};
        constexpr std::array<uint8_t, 8> destroyPrefix{{0x56, 0x8B, 0x74, 0x24, 0x08, 0x8B, 0x56, 0x54}};
        std::array<uint8_t, 8> create{}, destroy{};
        void* charset = nullptr;
        void* pixels = nullptr;
        if (!gta::read(0x6FDEA0, create) || create != createPrefix || !gta::read(0x7F3820, destroy) ||
            destroy != destroyPrefix || !gta::read(0xC3EF5C, charset) || !charset || !gta::read(0xC3EF78, pixels) ||
            !pixels)
        {
            return false;
        }
        return replacePlateTexture(
            field<void*>(vehicle, 0x588), text,
            [](const char* nativeText)
            {
                void* texture = reinterpret_cast<void*(__cdecl*)(const char*, uint8_t)>(0x6FDEA0)(nativeText, 255);
                if (texture && !applyPlateSymbols(texture, nativeText))
                {
                    reinterpret_cast<bool(__cdecl*)(void*)>(0x7F3820)(texture);
                    return static_cast<void*>(nullptr);
                }
                return texture;
            },
            [](void* texture)
            {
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
        if (uintptr_t(b) != 0x400000)
        {
            return false;
        }
        auto* dos = reinterpret_cast<IMAGE_DOS_HEADER*>(b);
        if (dos->e_magic != IMAGE_DOS_SIGNATURE)
        {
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
        if (!p || !gta::read(uintptr_t(p), vt) || !gta::read(vt + 16, fn) || !qb::readableCode(fn, 1))
        {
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
        if (previewPlayer)
        {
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
        if (g.gameState == 9 && !g.loadingData)
        {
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
        for (int i = 0; i < std::max(n, 1); ++i)
        {
            Paint p;
            for (int j = 0; j < 4; ++j)
            {
                p.ids[j] = n ? field<uint8_t>(mi, 0x2B0 + j * 8 + i) : uint8_t(1);
                gta::vehicleColor(p.ids[j], p.rgb[j]);
            }
            p.name = paintNames.name(p.ids[0], p.rgb[0]);
            if (p.rgb[1] != p.rgb[0])
            {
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
            e.modelKey == modelNameKey(countryDefaults[size_t(id - 400)].model))
        {
            e.modelName = countryDefaults[size_t(id - 400)].model;
        }
        e.kind = field<int>(mi, 0x3C);
        const float frontWheel = field<float>(mi, 0x40), rearWheel = field<float>(mi, 0x44);
        if (std::isfinite(frontWheel) && std::isfinite(rearWheel) && frontWheel > 0 && rearWheel > 0 &&
            frontWheel < 5 && rearWheel < 5)
            e.framingWheelDiameter = std::min(frontWheel, rearWheel);

        e.classId = field<int8_t>(mi, 0x4D);
        e.category = classLabel(e.classId);
        char key[9]{};
        std::memcpy(key, static_cast<uint8_t*>(mi) + 0x32, 8);
        const char* t = *key ? reinterpret_cast<const char*(__thiscall*)(void*, const char*)>(0x6A0050)(
                                   reinterpret_cast<void*>(0xC1B340), key)
                             : nullptr;
        char buffer[128]{};
        size_t i = 0;
        if (t)
        {
            for (; i < 100 && t[i]; ++i)
            {
                buffer[i] = uint8_t(t[i]) < 128 ? t[i] : '?';
            }
        }
        e.displayNameResolved = resolvedGxtDisplay(buffer);
        e.name = *buffer && std::strcmp(buffer, "NULL") ? buffer
                                                        : (*key ? std::string(key) : "Vehicle " + std::to_string(id));
        e.paints = paints(mi);
        const auto h = handling(field<uint16_t>(mi, 0x4A));
        e.topSpeed = h.valid ? h.limit : -1;
        e.price = h.price;
        e.handlingMass = h.mass;
        e.handlingAcceleration = h.acceleration;
        e.handlingEngine = h.engine;
        e.handlingGears = h.gears;
        e.handlingDrive = h.drive;
        e.handlingValid = h.valid;
        e.information = stats(h);
        return e;
    }

    inline void preserveRemapColors(void* vehicle)
    {
        if (vehicle)
        {
            field<uint8_t>(vehicle, 0x42F) |= 4;
        }
    }

    inline void writePaint(void* vehicle, const Paint& paint)
    {
        if (vehicle)
        {
            for (int i = 0; i < 4; ++i)
            {
                field<uint8_t>(vehicle, 0x434 + size_t(i)) = paint.ids[i];
            }
        }
    }

    // let the plugins finish their first render, then put all four chosen colors back. no surprise respray, please
    template <class Prepare, class Apply>
    bool finalizeVehicleAppearance(void* vehicle, const Entry& entry, size_t choice, Prepare prepare, Apply apply)
    {
        if (!vehicle)
        {
            return false;
        }
        Paint selected;
        const bool hasPaint = !entry.paints.empty();
        if (hasPaint)
        {
            const auto& paint = entry.paints[std::min(choice, entry.paints.size() - 1)];
            std::copy(std::begin(paint.ids), std::end(paint.ids), std::begin(selected.ids));
        }
        const bool prepared = prepare(vehicle, entry.id);
        apply(vehicle);
        if (hasPaint)
        {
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
        if (auto module = GetModuleHandleW(L"VehFuncs.asi"))
        {
            using Seed = void(__cdecl*)(void*, int);
            if (auto set = reinterpret_cast<Seed>(GetProcAddress(module, "Ext_SetCarSeed")))
            {
                set(vehicle, id == extrasModel && extrasSeed >= 0 ? extrasSeed : previewSeed(id));
            }
        }
    }

    inline int extraChoice = -2, extraSecondChoice = -2;

    struct ComponentChoiceScope
    {
        std::array<int8_t, 2> saved;

        explicit ComponentChoiceScope(int model) : saved{{at<int8_t>(0x8A6458), at<int8_t>(0x8A6459)}}
        {
            if (model != extrasModel)
            {
                return;
            }
            const std::array<int, 2> choices{{extraChoice, extraSecondChoice}};
            for (size_t slot = 0; slot < choices.size(); ++slot)
            {
                if (choices[slot] != -2)
                {
                    at<int8_t>(0x8A6458 + slot) = int8_t(choices[slot]);
                }
                else if (extraComponents[slot] != -2)
                {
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

#include "Rendering/VehicleSnapshot.inl"

    struct PauseLease : PauseOwnership
    {
        void begin()
        {
            PauseOwnership::begin(userPaused(),
                                  []
                                  {
                                      reinterpret_cast<void(__cdecl*)()>(0x561AF0)();
                                  });
        }

        void maintain()
        {
            PauseOwnership::maintain(userPaused(), menu(), codePaused(),
                                     []
                                     {
                                         reinterpret_cast<void(__cdecl*)()>(0x561AF0)();
                                     });
        }

        void end()
        {
            PauseOwnership::end(menu(),
                                []
                                {
                                    reinterpret_cast<void(__cdecl*)()>(0x561B00)();
                                });
        }
    };

    inline void* spawn(const Entry& e, size_t choice, std::string& error, float clearance = 2.6f,
                       bool claimingReward = false, const V3* fixedPosition = nullptr, float fixedHeading = 0,
                       bool restrictMission = true)
    {
        void* p = player();
        if (!vehicleInfo(gta::modelInfo(e.id)))
        {
            error = "Vehicle is no longer registered";
            return nullptr;
        }
        if (!p || field<float>(p, 0x540) <= 0 || (field<uint32_t>(p, 0x46C) & 0x100) || flag(0xB5F851) ||
            flag(0xB5F852))
        {
            error = "Return to normal gameplay on foot before spawning";
            return nullptr;
        }
        // a reward placement uses the active world area, which can differ from the ped's area tag
        const bool indoors = claimingReward ? at<int>(0xB72914) != 0 : field<uint8_t>(p, 0x2F) != 0;
        if (indoors)
        {
            error = "Go outdoors before spawning";
            return nullptr;
        }
        if (restrictMission && mission())
        {
            error = "Leave the active mission before spawning";
            return nullptr;
        }
        if (e.kind == 6)
        {
            error = "Rail vehicles require a train placement tool";
            return nullptr;
        }
        if (!gta::modelReady(e.id))
        {
            request(e.id);
        }
        if (!gta::modelReady(e.id))
        {
            error = "Vehicle streaming failed";
            return nullptr;
        }
        const V3 base = fixedPosition ? *fixedPosition : position(p);
        const float heading = field<float>(p, 0x558);
        V3 pos{};
        bool found = false;
        for (int r = 0; r < (fixedPosition ? 1 : 4) && !found; ++r)
        {
            for (int a = 0; a < (fixedPosition ? 1 : 8) && !found; ++a)
            {
                const float angle = heading + a * pi / 4;
                pos = {base.x - std::sin(angle) * (clearance + r * 3), base.y + std::cos(angle) * (clearance + r * 3),
                       base.z + 6};
                if (fixedPosition)
                    pos = base + V3{0, 0, 6};
                bool hit = false;
                float z = 0;
                if (e.kind == 5)
                {
                    hit = reinterpret_cast<bool(__cdecl*)(float, float, float, float*, int, int)>(0x6E8580)(
                        pos.x, pos.y, pos.z, &z, 0, 0);
                }
                else
                {
                    z = reinterpret_cast<float(__cdecl*)(float, float, float, bool*, void**)>(0x5696C0)(
                        pos.x, pos.y, pos.z, &hit, nullptr);
                }
                if (!hit || std::abs(z - base.z) > 12)
                {
                    continue;
                }
                pos.z = z + .08f;
                bool blocked = false;
                for (int k = 0; k < 5; ++k)
                {
                    V3 test = pos + V3{float(k == 1   ? 1
                                             : k == 2 ? -1
                                                      : 0),
                                       float(k == 3   ? 1.6f
                                             : k == 4 ? -1.6f
                                                      : 0),
                                       1.1f};
                    if (reinterpret_cast<void*(__cdecl*)(V3, float, void*, bool, bool, bool, bool, bool, bool)>(
                            0x569E20)(test, .8f, p, true, true, true, true, true, false))
                    {
                        blocked = true;
                    }
                }
                if (!blocked)
                {
                    found = true;
                }
            }
        }
        if (!found)
        {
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
        if (pool && pool->count > 0 && pool->count < 100000)
        {
            for (int i = 0; i < pool->count; ++i)
            {
                if (pool->flags[i] & 0x80)
                {
                    free = true;
                    break;
                }
            }
        }
        if (!free)
        {
            error = "Vehicle pool is full";
            return nullptr;
        }
        ComponentChoiceScope components(e.id);
        void* v = reinterpret_cast<void*(__cdecl*)(int, V3, bool)>(0x431F80)(e.id, pos, false);
        if (!v)
        {
            error = "Vehicle pool is full";
            return nullptr;
        }
        seedVehicle(v, e.id);
        reinterpret_cast<void(__thiscall*)(void*, float)>(0x43E0C0)(v, fixedPosition ? fixedHeading
                                                                                     : sideOnHeading(base, pos));
        field<uint32_t>(v, 0x4F8) = 1;
        if (!e.paints.empty())
        {
            const auto& paint = e.paints[std::min(choice, e.paints.size() - 1)];
            writePaint(v, paint);
        }
        reinterpret_cast<void(__thiscall*)(void*, int)>(0x6D5D70)(v, 1);
        reinterpret_cast<void(__thiscall*)(void*)>(0x446F90)(v);
        reinterpret_cast<void(__thiscall*)(void*)>(0x532B00)(v);
        return v;
    }
}
