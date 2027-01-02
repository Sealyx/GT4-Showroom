#pragma once
#include "../TrackCatalog.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <string>
#include <vector>
#include "../Countries.hpp"
#include "../AudioLevels.hpp"
#include "../StudioPreferences.hpp"
#include "Localization.hpp"
#include "../Cinematic/Cinematic.hpp"
#include "../Cinematic/CinematicStudio/CinematicStudio.hpp"
#include "../TransFender/CustomizationState.hpp"
#include "InputState.hpp"

namespace gt4
{
    struct UIRect
    {
        float x = 0, y = 0, w = 0, h = 0;

        bool contains(float a, float b) const
        {
            return a >= x && b >= y && a < x + w && b < y + h;
        }
    };
    inline UIRect stepArrowBounds(UIRect field, float scale, int direction)
    {
        const float edge = std::max(.6f, scale);
        const float height = field.h - 2 * edge;
        const float width = height * 1.27f;
        return {direction < 0 ? field.x + edge : field.x + field.w - edge - width, field.y + edge, width, height};
    }
    inline uint64_t enabledCategories(uint64_t mask, int legacy, unsigned count)
    {
        const uint64_t all = (uint64_t(1) << count) - 1;
        return mask ? mask & all : legacy == -1 ? all : legacy >= 0 ? (uint64_t(1) << legacy) : 0;
    }
    inline void chooseCategory(uint64_t& mask, int& legacy, unsigned count, int choice)
    {
        if (choice < 0)
        {
            mask = 0;
            legacy = -1;
            return;
        }
        mask = enabledCategories(mask, legacy, count);
        if (unsigned(choice) < count)
            mask ^= uint64_t(1) << choice;
        legacy = mask ? -1 : -2;
        if (mask == ((uint64_t(1) << count) - 1))
        {
            mask = 0;
            legacy = -1;
        }
    }
    inline std::string categorySummary(uint64_t mask, int legacy, unsigned count, const char* allLabel,
                                       uint64_t visible = ~uint64_t(0))
    {
        visible &= (uint64_t(1) << count) - 1;
        auto bits = enabledCategories(mask, legacy, count) & visible;
        unsigned total = 0;
        for (auto v = visible; v; v &= v - 1)
            ++total;
        unsigned enabled = 0;
        for (; bits; bits &= bits - 1)
            ++enabled;
        return total && enabled == total ? allLabel : std::to_string(enabled) + " Enabled";
    }
    enum class StudioAction
    {
        None,
        SortAscending,
        SortDescending,
        SortClass,
        SortSpeed,
        SortCountry,
        SortModelId,
        Favorites,
        AllCars,
        RefreshFavorites,
        Cinematic,
        FilterCountry,
        FilterClass,
        Shadows,
        CarLogo,
        BrandLogo,
        DealershipLogo,
        CollectionLogo,
        Extra1,
        Extra2,
        VehFuncsExtra,
        DisplayModelId,
        DisplayModelName,
        Hotspots,
        StudioViewAnimate,
        StudioViewScene,
        StudioViewType,
        StudioViewColor,
        StudioViewFloor,
        StudioViewPalette,
        StudioViewReflections,
        StudioViewFloorReflections,
        StudioViewVehicleReflections,
        StudioViewShadows,
        StudioViewPause,
        EnterTransFender,
        EnterPhoto,
        UnitFormat,
        CinematicAnimation,
        CinematicRotation,
        Volume,
        Background,
        ShowroomStyle,
        Antialiasing,
        AmbientOcclusion,
        FloorReflections,
        VehicleReflections,
        Reflections,
        Language,
        Categories,
        Music
    };

    inline int extraActionGroup(StudioAction action)
    {
        switch (action)
        {
            case StudioAction::Extra1:
                return 0;
            case StudioAction::Extra2:
                return 1;
            case StudioAction::VehFuncsExtra:
                return 2;
            default:
                return -1;
        }
    }

    inline StudioAction extraGroupAction(size_t group)
    {
        static constexpr std::array<StudioAction, 3> actions{
            {StudioAction::Extra1, StudioAction::Extra2, StudioAction::VehFuncsExtra}};
        return group < actions.size() ? actions[group] : StudioAction::None;
    }

    struct ViewTransition
    {
        StudioAction action = StudioAction::None;
        int phase = 0;
        double began = 0;
        bool black = false;

        bool active() const
        {
            return phase != 0;
        }

        bool request(StudioAction a, double now)
        {
            if (active())
            {
                return false;
            }
            action = a;
            phase = 1;
            began = now;
            black = false;
            return true;
        }

        double fadeDuration() const
        {
            return .16;
        }

        float alpha(double now) const
        {
            const float t = float((now - began) / fadeDuration());
            const float x = std::clamp(t, 0.f, 1.f), v = x * x * (3 - 2 * x);
            return phase == 1 ? v : phase == 2 ? 1.f : phase == 3 ? 1 - v : 0;
        }

        void step(double now)
        {
            if (phase == 1 && now - began >= fadeDuration())
            {
                phase = 2;
            }
            else if (phase == 3 && now - began >= fadeDuration())
            {
                phase = 0;
                action = StudioAction::None;
                black = false;
            }
        }

        void presented(double now)
        {
            if (phase == 2 || (phase == 1 && now - began >= fadeDuration()))
            {
                black = true;
            }
        }

        bool ready(double) const
        {
            return phase == 2 && black;
        }

        void applied(double now)
        {
            phase = 3;
            began = now;
        }
    };
    enum class MenuBranch
    {
        None,
        Sort,
        SortId,
        SortName,
        SortTopSpeed,
        SortPrice,
        Countries,
        Classes,
        Shadows,
        Logos,
        BrandLogo,
        DealershipLogo,
        CollectionLogo,
        CarLogo,
        Extras,
        Extra1,
        Extra2,
        VehFuncsExtra,
        Display,
        DisplayModelId,
        DisplayModelName,
        Hotspots,
        StudioViewAnimate,
        StudioViewScene,
        StudioViewColor,
        StudioViewFloor,
        StudioViewPalette,
        StudioViewReflections,
        StudioViewFloorReflections,
        StudioViewVehicleReflections,
        StudioViewShadows,
        StudioViewPause,
        UnitFormat,
        CinematicAnimation,
        CinematicRotation,
        Framing,
        Volume,
        Background,
        ShowroomStyle,
        Antialiasing,
        AmbientOcclusion,
        FloorReflections,
        VehicleReflections,
        Reflections,
        Language,
        Categories,
        Music
    };

    inline int extraBranchGroup(MenuBranch branch)
    {
        switch (branch)
        {
            case MenuBranch::Extra1:
                return 0;
            case MenuBranch::Extra2:
                return 1;
            case MenuBranch::VehFuncsExtra:
                return 2;
            default:
                return -1;
        }
    }

    struct MenuItem
    {
        std::string label;
        StudioAction action = StudioAction::None;
        int value = -1;
        MenuBranch child = MenuBranch::None;
        bool checked = false;
    };

    struct CustomizationMenuRow
    {
        std::string label;
        std::vector<std::string> options;
        std::vector<int> partModels;
        int choice = 0, slot = -1;
    };

    inline constexpr size_t classCount = 13;
    inline constexpr const char* classNames[] = {"Normal",    "Poor",    "Rich",   "Executive", "Worker",
                                                 "Heavy",     "Taxi",    "Moped",  "Motorbike", "Leisure Boat",
                                                 "Work Boat", "Bicycle", "Special"};

    inline int classIndex(int value)
    {
        return value >= 0 && value < 12 ? value : 12;
    }

    enum class SettingsView
    {
        Showroom,
        Cinematic
    };

    struct ContextMenu
    {
        bool monitorCancelled = false;
        bool monitorPicker = false, monitorHover = false, monitorHeaderHover = false, monitorKeyboard = false;
        int monitorDragLevel = -1, monitorHelpLevel = -1, monitorHelpIndex = -1, monitorHoverLevel = -1,
            monitorHoverIndex = -1, monitorFooter = -1, monitorFooterLevel = 0;
        float monitorDragX = 0, monitorDragY = 0;
        std::array<float, 3> monitorX{}, monitorY{};
        std::array<bool, 3> monitorPlaced{};
        double monitorChanged = 0;
        int closeResult = 0, sliderDrag = -1;
        bool dealershipContext = false, dealershipLogo = false;
        bool sliderChanged = false, typeChanged = false;
        int typeSide = 1;
        int framingOffset = 50;
        std::array<int, 2> volume{{64, 64}};
        bool hotspots = true;
        bool allowHotspots = true;

        StudioViewSettings studioViewSettings;
        SettingsView settingsView = SettingsView::Showroom;
        bool studioViewPaused = false, cinematicPaused = false, cinematicAnimated = true;
        bool categoriesEnabled = true;
        bool customizationEnabled = false;
        int customizationModel = -1;
        uint64_t customizationGeneration = 0, customizationRevision = 0;
        std::vector<CustomizationMenuRow> customizations;
        bool open = false, sub = false, countries = false, countryFocus = false;
        int row = 0, sortRow = 0, countryRow = 0, choice = -1, focusLevel = 0;
        float x = .5f, y = .5f;
        double began = 0;
        mutable std::array<int, 3> monitorFirst{};
        std::vector<int> available, classes;
        uint64_t categoryOptionBits(bool countries) const
        {
            uint64_t bits = 0;
            for (int id : countries ? available : classes)
                bits |= uint64_t(1) << id;
            return bits;
        }
        std::array<int, countryCount> counts{};
        std::array<int, classCount> classCounts{};
        std::array<std::vector<std::string>, 3> extras;
        bool selectionExtras = false;
        std::array<int, 3> extraChoice{{0, 0, 0}};
        bool collectionLogo = true;
        bool hotPursuitUnlocked = false, pearlLavenderUnlocked = false;

        bool shadows = true, carLogo = false, brandLogo = false, displayModelId = false, displayModelName = false;
        int order = 5, countryFilter = -1, classFilter = -1;
        uint64_t countryMask = 0, classMask = 0;
        int musicChoice = 2, musicAtOpen = 2;
        int unitFormat = 0, backgroundChoice = 0, styleChoice = 0;
        bool japaneseCategory = false, bikeCategory = false;
        int antialiasing = 2, ambientOcclusion = 2;
        int floorReflections = 0, vehicleReflections = 3;
        int language = 0;

        // availability follows the selected vehicle without changing the saved car preference
        void setVehicleKind(int kind, int category)
        {
            allowHotspots = kind != 9 && kind != 10 && category != 7 && category != 8 && category != 11;
        }

        // contextual rows can move; keep the active branch rather than its old numeric row
        void setCategories(bool japanese, bool bike)
        {
            if (japaneseCategory == japanese && bikeCategory == bike)
            {
                return;
            }
            const auto before = rootItems();
            const bool valid = row >= 0 && size_t(row) < before.size();
            const auto branch = valid ? before[size_t(row)].child : MenuBranch::None;
            const auto action = valid ? before[size_t(row)].action : StudioAction::None;
            japaneseCategory = japanese;
            bikeCategory = bike;
            const auto after = rootItems();
            const auto selected = std::find_if(after.begin(), after.end(),
                                               [&](const MenuItem& item)
                                               {
                                                   return item.child == branch && item.action == action;
                                               });
            if (valid && selected != after.end())
            {
                row = int(selected - after.begin());
            }
            else
            {
                row = 0;
                sub = countries = countryFocus = monitorPicker = false;
                focusLevel = sortRow = countryRow = 0;
            }
        }

        void sync(int o, int country, int cls, bool shadow, bool car, bool brand, bool showId = false,
                  bool showName = false)
        {
            order = o;
            countryFilter = country;
            classFilter = cls;
            shadows = shadow;
            carLogo = car;
            brandLogo = brand;
            displayModelId = showId;
            displayModelName = showName;
        }

        void setCountries(const std::array<int, countryCount>& c)
        {
            const int focused =
                thirdBranch() == MenuBranch::Countries
                    ? (countryRow > 0 && size_t(countryRow - 1) < available.size() ? available[size_t(countryRow - 1)]
                                                                                   : -1)
                    : countryFilter;
            counts = c;
            available = {};
            for (size_t i = 0; i < countryCount; ++i)
            {
                if (c[i] > 0 && countryRegistered[i])
                {
                    available.push_back(int(i));
                }
            }
            std::sort(available.begin(), available.end(),
                      [&](int a, int b)
                      {
                          if (c[size_t(a)] != c[size_t(b)])
                          {
                              return c[size_t(a)] > c[size_t(b)];
                          }
                          const std::string an = a ? countryLabel(Country(a)) : "Unassigned",
                                            bn = b ? countryLabel(Country(b)) : "Unassigned";
                          return an < bn;
                      });
            if (thirdBranch() == MenuBranch::Countries)
            {
                const auto i = std::find(available.begin(), available.end(), focused);
                countryRow = i == available.end() ? 0 : int(i - available.begin()) + 1;
            }
        }

        void setClasses(const std::array<int, classCount>& c)
        {
            if (classCounts == c)
            {
                return;
            }
            const int focused =
                thirdBranch() == MenuBranch::Classes
                    ? (countryRow > 0 && size_t(countryRow - 1) < classes.size() ? classes[size_t(countryRow - 1)] : -1)
                    : classFilter;
            classCounts = c;
            classes = {};
            for (size_t i = 0; i < classCount; ++i)
            {
                if (c[i] > 0)
                {
                    classes.push_back(int(i));
                }
            }
            std::sort(classes.begin(), classes.end(),
                      [&](int a, int b)
                      {
                          return c[size_t(a)] != c[size_t(b)]
                                     ? c[size_t(a)] > c[size_t(b)]
                                     : std::string(classNames[size_t(a)]) < classNames[size_t(b)];
                      });
            if (thirdBranch() == MenuBranch::Classes)
            {
                const auto i = std::find(classes.begin(), classes.end(), focused);
                countryRow = i == classes.end() ? 0 : int(i - classes.begin()) + 1;
            }
        }

        void setExtras(const std::vector<std::string>& first, const std::vector<std::string>& second,
                       const std::vector<std::string>& vehfuncs)
        {
            if (extras[0] == first && extras[1] == second && extras[2] == vehfuncs)
            {
                return;
            }
            extras[0] = first;
            extras[1] = second;
            extras[2] = vehfuncs;
            row = std::min(row, int(rootItems().size()) - 1);
        }

        void setCustomization(const CustomizationState& source, bool enabled)
        {
            customizationEnabled = enabled && source.model >= 0 && source.groups.size() <= 32;
            if (source.model != customizationModel || source.generation != customizationGeneration)
            {
                customizations.clear();
                if (source.groups.size() <= 32)
                {
                    customizations.reserve(source.groups.size());
                    for (const auto& group : source.groups)
                    {
                        CustomizationMenuRow menu;
                        menu.label = group.label;
                        menu.choice = group.choice;
                        menu.slot = group.slot;
                        menu.options.reserve(group.options.size());
                        for (const auto& option : group.options)
                        {
                            menu.options.push_back(option.label);
                            menu.partModels.push_back(option.parts.empty() ? -1 : option.parts.front());
                        }
                        customizations.push_back(std::move(menu));
                    }
                }
                customizationModel = source.model;
                customizationGeneration = source.generation;
                customizationRevision = source.revision;
            }
            else if (source.revision != customizationRevision && source.groups.size() == customizations.size())
            {
                for (size_t i = 0; i < customizations.size(); ++i)
                {
                    customizations[i].choice = source.groups[i].choice;
                }
                customizationRevision = source.revision;
            }
        }

        std::vector<MenuItem> rootItems() const
        {
            if (settingsView == SettingsView::Cinematic)
            {
                const int code = studioBackdropCode(studioViewSettings, styleChoice, backgroundChoice);
                std::vector<MenuItem> rows{{"Type", StudioAction::StudioViewType},
                                           {"Background", StudioAction::None, -1, MenuBranch::StudioViewScene}};
                if (customizableStudioBackdrop(code))
                {
                    rows.push_back({"Color", StudioAction::None, -1, MenuBranch::StudioViewColor});
                    rows.push_back({"Floor", StudioAction::None, -1, MenuBranch::StudioViewFloor});
                    if (studioViewSettings.scene != StudioViewScene::Softbox)
                    {
                        rows.push_back({"Lighting", StudioAction::None, -1, MenuBranch::StudioViewPalette});
                    }
                }
                rows.push_back({"Anti-Aliasing", StudioAction::None, -1, MenuBranch::Antialiasing});
                rows.push_back({"Ambient Occlusion", StudioAction::None, -1, MenuBranch::AmbientOcclusion});
                rows.push_back({"Reflections", StudioAction::None, -1, MenuBranch::StudioViewReflections});
                rows.push_back({"Shadows", StudioAction::None, -1, MenuBranch::StudioViewShadows});
                if (animatedStudioBackdrop(code))
                {
                    rows.push_back({"Animation", StudioAction::None, -1, MenuBranch::StudioViewAnimate});
                }
                rows.push_back({"Rotation", StudioAction::None, -1, MenuBranch::StudioViewPause});
                if (allowHotspots)
                {
                    rows.push_back({"Hotspots", StudioAction::None, -1, MenuBranch::Hotspots});
                }
                if (customizationEnabled)
                {
                    rows.push_back({"Customization", StudioAction::EnterTransFender});
                }
                rows.push_back({"Photo Lab", StudioAction::EnterPhoto});
                return rows;
            }
            std::vector<MenuItem> rows{{"Sort By", StudioAction::None, -1, MenuBranch::Sort},
                                       {"Category", StudioAction::None, -1, MenuBranch::Categories},
                                       {"Format", StudioAction::None, -1, MenuBranch::UnitFormat},
                                       {"Language", StudioAction::None, -1, MenuBranch::Language},
                                       {"Display", StudioAction::None, -1, MenuBranch::Display},
                                       {"Logos", StudioAction::None, -1, MenuBranch::Logos},
                                       {"Shadows", StudioAction::None, -1, MenuBranch::Shadows},
                                       {"Anti-Aliasing", StudioAction::None, -1, MenuBranch::Antialiasing},
                                       {"Ambient Occlusion", StudioAction::None, -1, MenuBranch::AmbientOcclusion},
                                       {"Reflections", StudioAction::None, -1, MenuBranch::Reflections}};
            {
                rows.insert(rows.begin(), {"Music", StudioAction::None, -1, MenuBranch::Music});
                if (styleChoice == 0)
                {
                    rows.insert(rows.begin(), {"Background", StudioAction::None, -1, MenuBranch::Background});
                }
                rows.insert(rows.begin(), {"Style", StudioAction::None, -1, MenuBranch::ShowroomStyle});
                rows.insert(rows.begin(), {"Vehicle Framing", StudioAction::None, -1, MenuBranch::Framing});
            }
            if (!categoriesEnabled)
                rows.erase(std::remove_if(rows.begin(), rows.end(),
                                          [](const MenuItem& row)
                                          {
                                              return row.child == MenuBranch::Categories;
                                          }),
                           rows.end());
            rows.push_back({"Cinematic", StudioAction::Cinematic});
            rows.push_back({"Volume", StudioAction::None, -1, MenuBranch::Volume});
            return rows;
        }

        std::vector<MenuItem> branchItems(MenuBranch branch) const
        {
            switch (branch)
            {
                case MenuBranch::CinematicAnimation:
                    return {{"On", StudioAction::CinematicAnimation, 1, MenuBranch::None, cinematicAnimated},
                            {"Off", StudioAction::CinematicAnimation, 0, MenuBranch::None, !cinematicAnimated}};
                case MenuBranch::CinematicRotation:
                    return {{"On", StudioAction::CinematicRotation, 1, MenuBranch::None, !cinematicPaused},
                            {"Off", StudioAction::CinematicRotation, 0, MenuBranch::None, cinematicPaused}};
                case MenuBranch::Language:
                {
                    std::vector<MenuItem> rows;
                    for (int i = 0; i < int(Localization::names.size()); ++i)
                    {
                        if (localization.ready[size_t(i)])
                        {
                            rows.push_back({Localization::names[size_t(i)], StudioAction::Language, i, MenuBranch::None,
                                            language == i});
                        }
                    }
                    return rows;
                }
                case MenuBranch::Reflections:
                    return {{"Floor", StudioAction::None, -1, MenuBranch::FloorReflections},
                            {"Vehicle", StudioAction::None, -1, MenuBranch::VehicleReflections}};
                case MenuBranch::FloorReflections:
                case MenuBranch::VehicleReflections:
                {
                    constexpr const char* names[]{"Off", "Low", "Medium", "High", "Ultra"};
                    const bool floor = branch == MenuBranch::FloorReflections;
                    std::vector<MenuItem> rows;
                    for (int i = 0; i < 5; ++i)
                    {
                        rows.push_back({names[i],
                                        floor ? StudioAction::FloorReflections : StudioAction::VehicleReflections, i,
                                        MenuBranch::None, (floor ? floorReflections : vehicleReflections) == i});
                    }
                    return rows;
                }
                case MenuBranch::AmbientOcclusion:
                case MenuBranch::Antialiasing:
                {
                    constexpr const char* names[]{"Off", "Standard", "High", "Ultra"};
                    std::vector<MenuItem> rows;
                    for (int i = 0; i < 4; ++i)
                    {
                        const bool ao = branch == MenuBranch::AmbientOcclusion;
                        rows.push_back({names[i], ao ? StudioAction::AmbientOcclusion : StudioAction::Antialiasing, i,
                                        MenuBranch::None, (ao ? ambientOcclusion : antialiasing) == i});
                    }
                    return rows;
                }
                case MenuBranch::ShowroomStyle:
                {
                    std::vector<MenuItem> rows{
                        {"Default", StudioAction::ShowroomStyle, 0, MenuBranch::None, styleChoice == 0},
                        {"Prologue", StudioAction::ShowroomStyle, 1, MenuBranch::None, styleChoice == 1}};
                    if (hotPursuitUnlocked)
                        rows.push_back(
                            {"Hot Pursuit", StudioAction::ShowroomStyle, 2, MenuBranch::None, styleChoice == 2});
                    return rows;
                }
                case MenuBranch::Music:
                {
                    std::vector<MenuItem> tracks;
                    for (int track = 1; track <= maximumMusicTrack; ++track)
                    {
                        if (track == 1 || musicTrackAvailable(track))
                            tracks.push_back({"Track " + std::to_string(track), StudioAction::Music, track,
                                              MenuBranch::None, musicChoice == track});
                    }
                    if ((pearlLavenderUnlocked || backgroundChoice == PearlLavenderBackground) &&
                        validatedMusicTrack(lavenderTrack) == lavenderTrack)
                        tracks.push_back({"Pearl Lavender", StudioAction::Music, lavenderTrack,
                                          MenuBranch::None, musicChoice == lavenderTrack});
                    if (hotPursuitUnlocked || styleChoice == 2)
                        tracks.push_back({"User Track Player", StudioAction::Music, pursuitTrack,
                                          MenuBranch::None, musicChoice == pursuitTrack});
                    return tracks;
                }
                case MenuBranch::Background:
                    if (styleChoice != 0)
                    {
                        return {};
                    }
                    {
                        std::vector<MenuItem> rows;
                        for (int index : {DefaultBackground, StaticBackground, RedBackground, DarkGrayBackground,
                                          BrushedSteelBackground, DarkGraphiteBackground, WarmBackground,
                                          AgedConcreteBackground, WeatheredSlateBackground, HorizontalBrushedBackground,
                                          CrackedPlasterBackground, VerticalBrushedBackground, MidnightSlateBackground,
                                          SmokySteelBackground, BlueMistBackground, PearlLavenderBackground})
                        {
                            if (index == PearlLavenderBackground && !pearlLavenderUnlocked)
                                continue;
                            rows.push_back({studioBackgroundNames[size_t(index)], StudioAction::Background, index,
                                            MenuBranch::None, backgroundChoice == index});
                        }
                        return rows;
                    }
                case MenuBranch::Framing:
                    return {{"Zoom", StudioAction::None, 0}};
                case MenuBranch::Volume:
                    return {{"Music", StudioAction::Volume, 0}, {"SFX", StudioAction::Volume, 1}};
                case MenuBranch::UnitFormat:
                    return {{"Auto", StudioAction::UnitFormat, 0, MenuBranch::None, unitFormat == 0},
                            {"Metric", StudioAction::UnitFormat, 1, MenuBranch::None, unitFormat == 1},
                            {"Imperial", StudioAction::UnitFormat, 2, MenuBranch::None, unitFormat == 2}};
                case MenuBranch::Sort:
                {
                    std::vector<MenuItem> rows{{"Model ID", StudioAction::None, -1, MenuBranch::SortId},
                                               {"Model Name", StudioAction::None, -1, MenuBranch::SortName},
                                               {"Top Speed", StudioAction::None, -1, MenuBranch::SortTopSpeed}};
                    if (dealershipContext)
                        rows.push_back({"Price", StudioAction::None, -1, MenuBranch::SortPrice});
                    return rows;
                }
                case MenuBranch::SortPrice:
                    return {{"Ascending", StudioAction::SortModelId, 8, MenuBranch::None, order == 8},
                            {"Descending", StudioAction::SortModelId, 9, MenuBranch::None, order == 9}};
                case MenuBranch::SortId:
                    return {{"Ascending", StudioAction::SortModelId, 5, MenuBranch::None, order == 5},
                            {"Descending", StudioAction::SortModelId, 6, MenuBranch::None, order == 6}};
                case MenuBranch::SortName:
                    return {{"Ascending", StudioAction::SortAscending, 0, MenuBranch::None, order == 0 || order == 2},
                            {"Descending", StudioAction::SortDescending, 1, MenuBranch::None, order == 1}};
                case MenuBranch::SortTopSpeed:
                    return {{"Ascending", StudioAction::SortSpeed, 7, MenuBranch::None, order == 7},
                            {"Descending", StudioAction::SortSpeed, 3, MenuBranch::None, order == 3}};
                case MenuBranch::Categories:
                    return {{"Class", StudioAction::None, -1, MenuBranch::Classes, classFilter >= 0 || classMask != 0},
                            {"Countries", StudioAction::None, -1, MenuBranch::Countries,
                             countryFilter >= 0 || countryMask != 0}};
                case MenuBranch::Countries:
                {
                    const auto visible = categoryOptionBits(true);
                    std::vector<MenuItem> r{
                        {"All Countries", StudioAction::FilterCountry, -1, MenuBranch::None,
                         (enabledCategories(countryMask, countryFilter, unsigned(countryCount)) & visible) == visible}};
                    for (int c : available)
                    {
                        std::string label = c < 0 ? "All Countries" : c == 0 ? "Unassigned" : countryLabel(Country(c));
                        if (c >= 0)
                        {
                            label += "  (" + std::to_string(counts[size_t(c)]) + ")";
                        }
                        r.push_back({label, StudioAction::FilterCountry, c, MenuBranch::None,
                                     ((enabledCategories(countryMask, countryFilter, unsigned(countryCount)) &
                                       (uint64_t(1) << c)) != 0)});
                    }
                    return r;
                }
                case MenuBranch::Classes:
                {
                    const auto visible = categoryOptionBits(false);
                    std::vector<MenuItem> r{
                        {"All Classes", StudioAction::FilterClass, -1, MenuBranch::None,
                         (enabledCategories(classMask, classFilter, unsigned(classCount)) & visible) == visible}};
                    for (int c : classes)
                    {
                        std::string label = c < 0 ? "All Classes" : classNames[size_t(c)];
                        if (c >= 0)
                        {
                            label += "  (" + std::to_string(classCounts[size_t(c)]) + ")";
                        }
                        r.push_back({label, StudioAction::FilterClass, c, MenuBranch::None,
                                     ((enabledCategories(classMask, classFilter, unsigned(classCount)) &
                                       (uint64_t(1) << c)) != 0)});
                    }
                    return r;
                }
                case MenuBranch::Hotspots:
                    return {{"On", StudioAction::Hotspots, 1, MenuBranch::None, hotspots},
                            {"Off", StudioAction::Hotspots, 0, MenuBranch::None, !hotspots}};
                case MenuBranch::StudioViewAnimate:
                    return {{"On", StudioAction::StudioViewAnimate, 1, MenuBranch::None, studioViewSettings.animate},
                            {"Off", StudioAction::StudioViewAnimate, 0, MenuBranch::None, !studioViewSettings.animate}};
                case MenuBranch::StudioViewScene:
                {
                    const int code = studioBackdropCode(studioViewSettings, styleChoice, backgroundChoice);
                    std::vector<MenuItem> rows;
                    for (int value :
                         studioBackdropChoices(animatedStudioBackdrop(code), hotPursuitUnlocked, pearlLavenderUnlocked))
                        rows.push_back({studioBackdropName(value), StudioAction::StudioViewScene, value,
                                        MenuBranch::None, value == code});
                    return rows;
                }
                case MenuBranch::StudioViewColor:
                case MenuBranch::StudioViewFloor:
                {
                    const bool wall = branch == MenuBranch::StudioViewColor;
                    const auto action = wall ? StudioAction::StudioViewColor : StudioAction::StudioViewFloor;
                    const int selection = wall ? studioViewSettings.wallColor : studioViewSettings.floorColor;
                    std::vector<MenuItem> rows;
                    rows.reserve(size_t(studioViewWhite + 2));
                    const auto addColor = [&](int id)
                    {
                        rows.push_back({studioViewSurfaceName(id), action, id, MenuBranch::None, selection == id});
                    };
                    addColor(-1);
                    addColor(studioViewBlack);
                    for (int i = 0; i < studioViewBlack; ++i)
                    {
                        addColor(i);
                        if (std::string_view(studioViewPalettes[size_t(i)].name) == "White")
                        {
                            addColor(studioViewWhite);
                        }
                    }
                    return rows;
                }
                case MenuBranch::StudioViewPalette:
                {
                    std::vector<MenuItem> rows;
                    for (size_t i = 0; i < studioViewPalettes.size(); ++i)
                    {
                        rows.push_back({studioViewPalettes[i].name, StudioAction::StudioViewPalette, int(i),
                                        MenuBranch::None, studioViewSettings.palette == int(i)});
                    }
                    return rows;
                }
                case MenuBranch::StudioViewReflections:
                    return {{"Floor", StudioAction::None, -1, MenuBranch::StudioViewFloorReflections},
                            {"Vehicle", StudioAction::None, -1, MenuBranch::StudioViewVehicleReflections}};
                case MenuBranch::StudioViewFloorReflections:
                case MenuBranch::StudioViewVehicleReflections:
                {
                    constexpr const char* names[]{"Off", "Low", "Medium", "High", "Ultra"};
                    const bool floor = branch == MenuBranch::StudioViewFloorReflections;
                    const int quality = floor ? studioViewSettings.floorReflectionQuality()
                                              : studioViewSettings.vehicleReflectionQuality();
                    std::vector<MenuItem> rows;
                    for (int i = 0; i < 5; ++i)
                        rows.push_back({names[i],
                                        floor ? StudioAction::StudioViewFloorReflections
                                              : StudioAction::StudioViewVehicleReflections,
                                        i, MenuBranch::None, quality == i});
                    return rows;
                }
                case MenuBranch::StudioViewShadows:
                    return {{"On", StudioAction::StudioViewShadows, 1, MenuBranch::None, studioViewSettings.shadows},
                            {"Off", StudioAction::StudioViewShadows, 0, MenuBranch::None, !studioViewSettings.shadows}};
                case MenuBranch::StudioViewPause:
                    return {{"Playing", StudioAction::StudioViewPause, 0, MenuBranch::None, !studioViewPaused},
                            {"Paused", StudioAction::StudioViewPause, 1, MenuBranch::None, studioViewPaused}};
                case MenuBranch::Shadows:
                    return {{"On", StudioAction::Shadows, 1, MenuBranch::None, shadows},
                            {"Off", StudioAction::Shadows, 0, MenuBranch::None, !shadows}};
                case MenuBranch::Logos:
                {
                    std::vector<MenuItem> rows{
                        {"Manufacturer", StudioAction::None, -1, MenuBranch::BrandLogo, brandLogo},
                        {"Name", StudioAction::None, -1, MenuBranch::CarLogo, carLogo}};
                    if (!dealershipContext)
                        rows.push_back(
                            {"Collection", StudioAction::None, -1, MenuBranch::CollectionLogo, collectionLogo});
                    if (dealershipContext)
                        rows.push_back(
                            {"Dealership", StudioAction::None, -1, MenuBranch::DealershipLogo, dealershipLogo});
                    return rows;
                }
                case MenuBranch::CollectionLogo:
                    return {{"On", StudioAction::CollectionLogo, 1, MenuBranch::None, collectionLogo},
                            {"Off", StudioAction::CollectionLogo, 0, MenuBranch::None, !collectionLogo}};
                case MenuBranch::DealershipLogo:
                    return {{"On", StudioAction::DealershipLogo, 1, MenuBranch::None, dealershipLogo},
                            {"Off", StudioAction::DealershipLogo, 0, MenuBranch::None, !dealershipLogo}};
                case MenuBranch::BrandLogo:
                    return {{"On", StudioAction::BrandLogo, 1, MenuBranch::None, brandLogo},
                            {"Off", StudioAction::BrandLogo, 0, MenuBranch::None, !brandLogo}};
                case MenuBranch::CarLogo:
                    return {{"On", StudioAction::CarLogo, 1, MenuBranch::None, carLogo},
                            {"Off", StudioAction::CarLogo, 0, MenuBranch::None, !carLogo}};
                case MenuBranch::Display:
                    return {{"Model ID", StudioAction::None, -1, MenuBranch::DisplayModelId, displayModelId},
                            {"Model Name", StudioAction::None, -1, MenuBranch::DisplayModelName, displayModelName}};
                case MenuBranch::DisplayModelId:
                    return {{"On", StudioAction::DisplayModelId, 1, MenuBranch::None, displayModelId},
                            {"Off", StudioAction::DisplayModelId, 0, MenuBranch::None, !displayModelId}};
                case MenuBranch::DisplayModelName:
                    return {{"On", StudioAction::DisplayModelName, 1, MenuBranch::None, displayModelName},
                            {"Off", StudioAction::DisplayModelName, 0, MenuBranch::None, !displayModelName}};
                case MenuBranch::Extras:
                {
                    std::vector<MenuItem> r;
                    if (!extras[0].empty())
                    {
                        r.push_back({"Extras 1", StudioAction::Extra1, extraChoice[0]});
                    }
                    if (!extras[1].empty())
                    {
                        r.push_back({"Extras 2", StudioAction::Extra2, extraChoice[1]});
                    }
                    if (!extras[2].empty())
                    {
                        r.push_back({"VehFuncs", StudioAction::VehFuncsExtra, extraChoice[2]});
                    }
                    return r;
                }
                case MenuBranch::Extra1:
                case MenuBranch::Extra2:
                case MenuBranch::VehFuncsExtra:
                {
                    const int group = extraBranchGroup(branch);
                    std::vector<MenuItem> r;
                    for (size_t i = 0; i < extras[size_t(group)].size(); ++i)
                    {
                        r.push_back({extras[size_t(group)][i], extraGroupAction(size_t(group)), int(i),
                                     MenuBranch::None, extraChoice[size_t(group)] == int(i)});
                    }
                    return r;
                }
                default:
                    return {};
            }
        }

        MenuBranch childBranch() const
        {
            if (selectionExtras)
            {
                return MenuBranch::Extras;
            }
            const auto r = rootItems();
            return row >= 0 && size_t(row) < r.size() ? r[size_t(row)].child : MenuBranch::None;
        }

        MenuBranch thirdBranch() const
        {
            if (!sub)
            {
                return MenuBranch::None;
            }
            const auto branch = childBranch();
            if ((branch == MenuBranch::Logos || branch == MenuBranch::Extras || branch == MenuBranch::Display ||
                 branch == MenuBranch::Reflections || branch == MenuBranch::StudioViewReflections ||
                 branch == MenuBranch::Categories) &&
                focus() == 0)
            {
                return MenuBranch::None;
            }
            const auto r = branchItems(branch);
            return sortRow >= 0 && size_t(sortRow) < r.size() ? r[size_t(sortRow)].child : MenuBranch::None;
        }

        std::vector<MenuItem> items(int level) const
        {
            return level == 0 ? rootItems() : branchItems(level == 1 ? childBranch() : thirdBranch());
        }

        int previewChoice(MenuBranch branch, StudioAction action, int fallback = -1) const
        {
            if (!open || !sub || monitorFooter >= 0 || monitorDragLevel >= 0 || childBranch() != branch)
            {
                return fallback;
            }
            const int index = monitorKeyboard && focus() == 1 ? sortRow
                              : monitorHoverLevel == 1        ? monitorHoverIndex
                                                              : -1;
            if (index < 0)
            {
                return fallback;
            }
            const auto options = branchItems(branch);
            return size_t(index) < options.size() && options[size_t(index)].action == action
                       ? options[size_t(index)].value
                       : fallback;
        }

        int current(int level) const
        {
            return level == 0 ? row : level == 1 ? sortRow : countryRow;
        }

        int depth() const
        {
            return !open ? 0 : !sub ? 1 : thirdBranch() == MenuBranch::None ? 2 : 3;
        }

        int focus() const
        {
            if (selectionExtras)
            {
                return 1;
            }
            return countryFocus ? 2 : focusLevel;
        }

        void path()
        {
            sub = childBranch() != MenuBranch::None;
            const auto r = items(1);
            sortRow = r.empty() ? 0 : std::clamp(sortRow, 0, int(r.size()) - 1);
            countries = thirdBranch() == MenuBranch::Countries;
            const auto t = items(2);
            countryRow = t.empty() ? 0 : std::clamp(countryRow, 0, int(t.size()) - 1);
            if (t.empty())
            {
                countryFocus = false;
            }
        }

        void toggle(float px, float py, double now)
        {
            monitorToggle(px, py, now);
        }

        int windowStart(int level, float h) const
        {
            return monitorStart(level, h);
        }

        std::array<UIRect, 3> panels(float w, float h) const
        {
            return monitorPanels(w, h);
        }

        UIRect panel(int level, float w, float h) const
        {
            return monitorPanels(w, h)[size_t(level)];
        }

        UIRect root(float w, float h) const
        {
            return panel(0, w, h);
        }

        UIRect child(float w, float h) const
        {
            return panel(1, w, h);
        }

        UIRect grandchild(float w, float h) const
        {
            return panel(2, w, h);
        }

        void hover(float px, float py, float w, float h)
        {
            monitorPoint(px, py, w, h);
        }

        void move(int dx, int dy)
        {
            monitorMove(dx, dy);
        }

        StudioAction activate(bool)
        {
            return monitorActivate();
        }

        StudioAction click(float px, float py, float w, float h, bool)
        {
            return monitorClick(px, py, w, h);
        }

        bool monitorSubWindow() const
        {
            const auto b = childBranch();
            return b == MenuBranch::Framing || b == MenuBranch::Logos || b == MenuBranch::Extras ||
                   b == MenuBranch::Display || b == MenuBranch::Volume || b == MenuBranch::Reflections ||
                   b == MenuBranch::StudioViewReflections || b == MenuBranch::Categories || b == MenuBranch::Sort;
        }

        bool monitorSelectorWindow() const
        {
            return sub && focus() == 2 && !monitorSubWindow();
        }

        void monitorToggle(float px, float py, double now);
        int monitorStart(int level, float h, float listHeight = 0) const;
        std::array<UIRect, 3> monitorPanels(float w, float h) const;
        UIRect monitorField(int level, int index, float w, float h) const;
        UIRect monitorDropdown(float w, float h) const;
        UIRect monitorButton(int level, int which, float w, float h) const;
        UIRect monitorListRow(UIRect list, int level, int index, float h) const;
        UIRect monitorSlider(int index, float w, float h) const;
        bool monitorSlide(float px, float py, float w, float h, bool down, bool pressed);

        int monitorRowOffset(int level) const
        {
            // The model name sits above the interactive rows
            return level == 1 && childBranch() == MenuBranch::Framing ? 1 : 0;
        }

        bool sliderWindow() const
        {
            return childBranch() == MenuBranch::Framing || childBranch() == MenuBranch::Extras ||
                   childBranch() == MenuBranch::Volume;
        }

        int extraGroup(int index) const
        {
            const auto rows = items(1);
            return index >= 0 && size_t(index) < rows.size() ? extraActionGroup(rows[size_t(index)].action) : -1;
        }

        int sliderMaximum(int index) const
        {
            if (childBranch() == MenuBranch::Framing)
                return 100;
            if (childBranch() == MenuBranch::Volume)
            {
                return index >= 0 && index < 2 ? 64 : 0;
            }
            const int group = extraGroup(index);
            return group >= 0 ? std::max(0, int(extras[size_t(group)].size()) - 1) : 0;
        }

        int sliderValue(int index) const
        {
            if (childBranch() == MenuBranch::Framing)
                return framingOffset;
            if (childBranch() == MenuBranch::Volume)
            {
                return index >= 0 && index < 2 ? volume[size_t(index)] : 0;
            }
            const int group = extraGroup(index);
            return group >= 0 ? extraChoice[size_t(group)] : 0;
        }

        bool setSliderValue(int index, int value)
        {
            value = std::clamp(value, 0, sliderMaximum(index));
            const int group = extraGroup(index);
            int* target = childBranch() == MenuBranch::Framing                             ? &framingOffset
                          : childBranch() == MenuBranch::Volume && index >= 0 && index < 2 ? &volume[size_t(index)]
                          : group >= 0                                                     ? &extraChoice[size_t(group)]
                                                                                           : nullptr;
            if (!target || *target == value)
            {
                return false;
            }
            *target = value;
            sliderChanged = true;
            return true;
        }

        bool fieldOpensWindow(int level, int index) const;
        int audibleTarget() const;

        void finish(int result)
        {
            closeResult = result;
            open = sub = countries = countryFocus = monitorPicker = false;
            sliderDrag = -1;
        }

        bool monitorFieldSelected(int level, int index, bool single = false) const;
        bool monitorButtonSelected(int level, int which) const;
        UIRect pointerTarget(float w, float h) const;
        std::string monitorValue(int level, int index) const;
        std::string monitorTitle(int level) const;
        std::string help() const;
        void monitorPoint(float px, float py, float w, float h);
        void monitorMove(int dx, int dy);
        void monitorBack();
        StudioAction monitorActivate();
        StudioAction monitorClick(float px, float py, float w, float h);
        bool monitorDrag(float px, float py, float w, float h, bool down, bool pressed);

        void selectedAction()
        {
            monitorPicker = false;
            monitorFooter = -1;
            if (!sub)
            {
                countryFocus = false;
                focusLevel = 0;
                return;
            }
            if (focus() == 2)
            {
                countryFocus = false;
                focusLevel = monitorSubWindow() ? 1 : 0;
                sub = monitorSubWindow();
            }
        }
    };

#include "MonitorSettings.inl"

    struct CinematicView
    {
        bool active = false, paused = false, grabbed = false, dragged = false, animate = true;
        float mix = 0, yaw = 0, pitch = .23f, zoom = 1, zoomTarget = 1;
        double began = 0, lightHeld = 0, lightBegan = 0;
        float grabX = 0, grabY = 0;

        float angle(double now) const
        {
            return yaw + (!paused ? float(now - began) * .314159265f : 0.f);
        }

        double lightTime(double now) const
        {
            return lightHeld + (animate ? now - lightBegan : 0.);
        }

        void enter(double now, float angle)
        {
            active = true;
            paused = grabbed = dragged = false;
            animate = true;
            yaw = angle;
            began = lightBegan = now;
            lightHeld = now;
            pitch = .23f;
            zoomTarget = 1.10f;
        }

        void setAnimation(bool enabled, double now)
        {
            lightHeld = lightTime(now);
            lightBegan = now;
            animate = enabled;
        }

        void leave()
        {
            animate = true;
            active = grabbed = false;
            zoomTarget = 1;
        }

        void toggle(double now)
        {
            yaw = angle(now);
            lightHeld = lightTime(now);
            began = lightBegan = now;
            paused = !paused;
        }

        void orbit(float dx, float dy, double now)
        {
            if (std::abs(dx) + std::abs(dy) < .0001f)
            {
                return;
            }
            yaw = angle(now) + dx;
            lightHeld = lightTime(now);
            began = lightBegan = now;
            paused = true;
            pitch = std::clamp(pitch + dy, .03f, 1.15f);
        }

        void wheel(float v)
        {
            zoomTarget = std::clamp(zoomTarget * std::exp(v * .10f), .55f, 2.4f);
        }

        void step(double dt)
        {
            const float t = float(1 - std::exp(-dt * 12));
            mix += ((active ? 1.f : 0.f) - mix) * t;
            zoom += (zoomTarget - zoom) * t;
        }
    };

    struct ControllerKeyboard
    {
        bool open = false;
        int selected = 0;
        int characterSet = 0;
        Key characterSetKey;

        std::string key(int i) const
        {
            static const std::array<std::string, 3> sets{"ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789",
                                                         "abcdefghijklmnopqrstuvwxyz0123456789",
                                                         "!\"#$%&'()*+,-./:;<=>?@[\\]^_`{|}~0123"};
            const auto& chars = sets[size_t(characterSet)];
            return i < 36    ? chars.substr(size_t(i), 1)
                   : i == 36 ? "SPACE"
                   : i == 37 ? "DEL"
                   : i == 38 ? "FIND"
                             : "CLOSE";
        }

        bool changeCharacters(bool previous, bool next, uint64_t tick)
        {
            if (!characterSetKey.poll(previous || next, tick))
            {
                return false;
            }
            characterSet = (characterSet + (previous ? 2 : 1)) % 3;
            return true;
        }

        void move(int dx, int dy)
        {
            selected = ((selected / 10 + dy + 4) % 4) * 10 + (selected % 10 + dx + 10) % 10;
        }

        UIRect box(float w, float h, int i) const
        {
            const float s = h / 720.f, cw = 48 * s, ch = 37 * s;
            return {(w - 10 * cw) * .5f + (i % 10) * cw, h * .68f + (i / 10) * ch, cw - 3 * s, ch - 3 * s};
        }

        int type(std::string& query, size_t limit = 48)
        {
            if (selected == 38)
            {
                return 1;
            }
            if (selected == 39)
            {
                return -1;
            }
            if (selected == 37)
            {
                if (!query.empty())
                {
                    query.pop_back();
                }
            }
            else if (query.size() < limit)
            {
                query += selected == 36 ? " " : key(selected);
            }
            return 0;
        }
    };

    struct StudioUI
    {
        ContextMenu menu;
        CinematicView cinematic, menuCinematic;
        CinematicVehicleState vehicle, menuVehicle;
        AudioLevels audioLevels;
        StudioPreferences menuPreferences;
        std::array<int, 2> menuVolume{{64, 64}};
        bool menuSnapshot = false;
        ControllerKeyboard keyboard;
        ViewTransition transition;
        bool favoritesOnly = false, controllerUsed = false, footerHidden = false;
        int dealershipSortMode = -1;
        int sortMode = 5, countryFilter = -1, classFilter = -1;
        uint64_t countryMask = 0, classMask = 0;
        std::wstring menuDealerRaw;
        bool dealershipLogo = false, menuDealershipLogo = false;
        bool dealerBackgroundWritten = false, menuStyleEdited = false;
        int mainDefaultBackground = DefaultBackground;
        int dealerBackground = -1, menuDealerBackground = -1;
        int backgroundSelection = 0, showroomStyle = 0;
        int unitFormat = 0, antialiasing = 2, ambientOcclusion = 2;
        int vehicleReflections = 3;
        bool backgroundOverridden = false;
        std::array<PresentationPreset, reflectionPresetCount> presets{};
        std::map<uint64_t, PresentationContext> contexts;
        bool countryPresentationPriority = false;

        uint64_t visiblePresentationMask(bool countries) const
        {
            const auto mask = countries ? countryMask : classMask;
            const int filter = countries ? countryFilter : classFilter;
            const unsigned count = countries ? unsigned(countryCount) : unsigned(classCount);
            const auto all = (uint64_t(1) << count) - 1;
            if (!mask)
                return filter >= 0 ? uint64_t(1) << filter : filter == -1 ? 0 : all;
            const auto visible = menu.categoryOptionBits(countries);
            const auto selected = mask & (visible ? visible : all);
            return selected == (visible ? visible : all) ? 0 : selected ? selected : all;
        }

        int singleCountryHeading() const
        {
            if (dealerBackground >= 0 || favoritesOnly)
                return -1;
            const auto mask = visiblePresentationMask(true);
            if (!mask || (mask & (mask - 1)))
                return -1;
            for (int i = 1; i < int(countryCount); ++i)
                if (mask == (uint64_t(1) << i) && countryRegistered[size_t(i)])
                    return i;
            return -1;
        }

        uint64_t presentationContext() const
        {
            return favoritesOnly ? favoritesPresentationContext
                   : dealerBackground >= 0
                       ? 0
                       : presentationContextKey(visiblePresentationMask(true), -1, visiblePresentationMask(false), -1);
        }

        uint64_t fallbackPresentationContext() const
        {
            return preferredPresentationContext(presentationContext(), countryPresentationPriority);
        }

        PresentationContext& editPresentationContext()
        {
            const auto key = presentationContext();
            auto inserted = contexts.try_emplace(key);
            if (inserted.second)
            {
                const auto fallback = contexts.find(fallbackPresentationContext());
                if (fallback != contexts.end() && fallback->first != key)
                {
                    inserted.first->second.presets = fallback->second.presets;
                }
            }
            return inserted.first->second;
        }

        const PresentationPreset& presetFor(int style, int background) const
        {
            const auto key = presentationContext();
            const auto slot = reflectionPreset(style, background);
            if (!key)
            {
                return presets[slot];
            }
            auto found = contexts.find(key);
            if (found == contexts.end())
            {
                found = contexts.find(fallbackPresentationContext());
            }
            static const PresentationPreset initial;
            return found == contexts.end() ? initial : found->second.presets[slot];
        }

        const PresentationPreset& activePreset() const
        {
            return presetFor(showroomStyle, backgroundStyle());
        }
        int floorFor(int style, int background) const
        {
            const auto& preset = presetFor(style, background);
            return preset.floorQuality == inheritedFloorQuality
                       ? (defaultFloorQuality(style, background) ? preset.reflectionQuality : 0)
                       : preset.floorQuality;
        }
        PresentationPreset& editActivePreset()
        {
            const auto key = presentationContext();
            const auto slot = reflectionPreset(showroomStyle, backgroundStyle());
            return key ? editPresentationContext().presets[slot] : presets[slot];
        }

        int floorReflections() const
        {
            const int background = backgroundStyle();
            const uint8_t saved = activePreset().floorQuality;
            return saved == inheritedFloorQuality
                       ? (defaultFloorQuality(showroomStyle, background) ? activePreset().reflectionQuality : 0)
                       : saved;
        }

        void syncMenuPresentation()
        {
            menu.order = sortMode;
            menu.countryMask = countryMask;
            menu.classMask = classMask;
            menu.countryFilter = countryFilter;
            menu.classFilter = classFilter;
            menu.hotPursuitUnlocked = hotPursuitUnlocked;
            menu.pearlLavenderUnlocked = pearlLavenderUnlocked;
            menu.collectionLogo = collectionLogo;
            menu.dealershipLogo = dealershipLogo;
            menu.backgroundChoice = backgroundStyle();
            menu.styleChoice = showroomStyle;
            menu.floorReflections = floorReflections();
            menu.shadows = shadows();
        }

        void chooseBackground(int selection)
        {
            const int chosen = std::clamp(selection, 0, studioBackgroundCount - 1);
            if (!favoritesOnly && dealerBackground >= 0)
            {
                if (chosen != IndustrialGarageBackground)
                    dealerBackground = chosen;
                return;
            }
            const auto key = presentationContext();
            if (key)
            {
                auto& context = editPresentationContext();
                context.backgroundSelection = chosen;
                context.backgroundOverridden = true;
            }
            else
            {
                backgroundSelection = chosen;
                backgroundOverridden = true;
            }
        }

        void chooseFloorReflections(int quality)
        {
            auto& preset = editActivePreset();
            preset.floorQuality = uint8_t(std::clamp(quality, 0, 4));
            if (preset.floorQuality)
            {
                preset.reflectionQuality = preset.floorQuality;
            }
        }

        bool shadows() const
        {
            return activePreset().shadows;
        }

        void chooseShadows(bool enabled)
        {
            editActivePreset().shadows = enabled;
        }

        int language = 0;

        bool singleCountry(Country country) const
        {
            return studioCountrySelected(countryMask, countryFilter, country);
        }

        bool japaneseCategory() const
        {
            return singleCountry(Country::Japan);
        }

        bool bikeCategory() const
        {
            return studioBikeSelected(classMask, classFilter);
        }

        int backgroundStyle() const
        {
            if (dealerBackground >= 0 && !favoritesOnly)
                return dealerBackground == PearlLavenderBackground && !pearlLavenderUnlocked ? DefaultBackground
                                                                                             : dealerBackground;
            if (!presentationContext() && !backgroundOverridden)
                return mainDefaultBackground;
            const int selected = presentationBackground(*this, presentationContext());
            return selected == PearlLavenderBackground && !pearlLavenderUnlocked ? DefaultBackground : selected;
        }

        bool accepts(Country country, int category) const
        {
            const int index = classIndex(category);
            const bool hasCountry = countryMask ? (countryMask & (uint64_t(1) << unsigned(country))) != 0
                                                : countryFilter == -1 || countryFilter == int(country);
            const bool hasClass =
                classMask ? (classMask & (uint64_t(1) << index)) != 0 : classFilter == -1 || classFilter == index;
            return hasCountry && hasClass;
        }
        bool collectionLogo = true;
        bool hotPursuitUnlocked = false, pearlLavenderUnlocked = false;
        int hotPursuitWall = -1, hotPursuitFloor = -1, hotPursuitLighting = 0;
        bool carLogo = false, brandLogo = false, displayModelId = false, displayModelName = false;
        double pointerMoved = 0;
        bool countryShortcut = false, shortcutPresentationPriority = false;
        int shortcutCountry = -1, shortcutOrder = 5, shortcutModel = -1;
        uint64_t shortcutMask = 0;

        void beginCountryShortcut(Country country, int model)
        {
            if (!countryShortcut)
            {
                shortcutPresentationPriority = countryPresentationPriority;
                shortcutCountry = countryFilter;
                shortcutMask = countryMask;
                shortcutOrder = sortMode;
                shortcutModel = model;
            }
            countryShortcut = true;
            countryPresentationPriority = true;
            countryFilter = int(country);
            countryMask = 0;
        }

        int endCountryShortcut(int currentModel = -1)
        {
            if (!countryShortcut)
            {
                return -1;
            }
            countryFilter = shortcutCountry;
            countryMask = shortcutMask;
            countryPresentationPriority = shortcutPresentationPriority;
            sortMode = shortcutOrder;
            countryShortcut = false;
            return currentModel >= 0 ? currentModel : shortcutModel;
        }
        bool dock = false;

        StudioPreferences preferences() const
        {
            StudioPreferences result;
            result.countryMask = countryMask;
            result.classMask = classMask;
            result.antialiasing = antialiasing;
            result.ambientOcclusion = ambientOcclusion;
            result.presets = presets;
            result.contexts = contexts;
            result.countryPresentationPriority = countryPresentationPriority;
            result.vehicleReflections = vehicleReflections;
            result.language = language;
            result.unitFormat = unitFormat;
            result.backgroundSelection = backgroundSelection;
            result.backgroundOverridden = backgroundOverridden;
            result.showroomStyle = showroomStyle;
            result.dealershipSortMode = dealershipSortMode;
            result.sortMode = sortMode;
            result.countryFilter = countryFilter;
            result.classFilter = classFilter;
            result.hotPursuitUnlocked = hotPursuitUnlocked;
            result.pearlLavenderUnlocked = pearlLavenderUnlocked;
            result.collectionLogo = collectionLogo;
            result.hotPursuitWall = hotPursuitWall;
            result.hotPursuitFloor = hotPursuitFloor;
            result.hotPursuitLighting = hotPursuitLighting;
            result.carLogo = carLogo;
            result.brandLogo = brandLogo;
            result.displayModelId = displayModelId;
            result.displayModelName = displayModelName;
            result.audio = audioLevels;
            return result;
        }

        void applyPreferences(const StudioPreferences& preferences)
        {
            countryMask = preferences.countryMask;
            classMask = preferences.classMask;
            antialiasing = preferences.antialiasing;
            ambientOcclusion = preferences.ambientOcclusion;
            presets = preferences.presets;
            contexts = preferences.contexts;
            countryPresentationPriority = preferences.countryPresentationPriority;
            vehicleReflections = preferences.vehicleReflections;
            language = preferences.language;
            unitFormat = preferences.unitFormat;
            backgroundSelection = preferences.backgroundSelection;
            backgroundOverridden = preferences.backgroundOverridden;
            showroomStyle =
                preferences.showroomStyle == 2 && !preferences.hotPursuitUnlocked ? 0 : preferences.showroomStyle;
            dealershipSortMode = preferences.dealershipSortMode;
            sortMode = preferences.sortMode == 4 ? 5 : preferences.sortMode == 2 ? 0 : preferences.sortMode;
            countryFilter = preferences.countryFilter;
            classFilter = preferences.classFilter;
            hotPursuitUnlocked = preferences.hotPursuitUnlocked;
            pearlLavenderUnlocked = preferences.pearlLavenderUnlocked;
            collectionLogo = preferences.collectionLogo;
            hotPursuitWall = preferences.hotPursuitWall;
            hotPursuitFloor = preferences.hotPursuitFloor;
            hotPursuitLighting = preferences.hotPursuitLighting;
            carLogo = preferences.carLogo;
            brandLogo = preferences.brandLogo;
            displayModelId = preferences.displayModelId;
            displayModelName = preferences.displayModelName;
            audioLevels = preferences.audio;
        }

        bool countryNotice(Country country, bool searching, bool searchResult) const
        {
            return country == Country::Unknown && !cinematic.active && !searching && !searchResult;
        }

        bool modal() const
        {
            return menu.open || keyboard.open;
        }

        void mouse(double now, float dx, float dy)
        {
            if (std::abs(dx) + std::abs(dy) > .03f)
            {
                pointerMoved = now;
                dock = false;
                controllerUsed = false;
            }
        }

        void resetTransient()
        {
            menu.open = false;
            keyboard.open = false;
            footerHidden = false;
            cinematic.leave();
            vehicle.reset();
            menuSnapshot = false;
            transition = {};
            dock = false;
        }
    };
}
