    inline void ContextMenu::monitorToggle(float px, float py, double now)
    {
        if (open)
        {
            finish(-1);
            return;
        }
        open = true;
        closeResult = 0;
        sliderDrag = -1;
        sliderChanged = false;
        typeChanged = false;
        typeSide = 1;
        sub = countries = countryFocus = false;
        row = sortRow = countryRow = focusLevel = 0;
        monitorPicker = monitorHover = monitorHeaderHover = monitorKeyboard = false;
        monitorDragLevel = monitorHelpLevel = monitorHelpIndex = monitorHoverLevel = monitorHoverIndex = monitorFooter =
            -1;
        monitorPlaced = {};
        monitorFirst = {};
        x = px;
        y = py;
        began = monitorChanged = now;
    }

    inline int ContextMenu::monitorStart(int level, float h, float listHeight) const
    {
        const int rows = std::max(1, int(items(level).size()));
        const float scale = h / 720.f, edge = std::max(.6f, scale);
        const int visible =
            std::max(1, int(((listHeight > 0 ? listHeight : h * .76f) - 2 * edge) / (26 * scale) + .001f));
        auto& first = monitorFirst[size_t(level)];
        first = std::clamp(first, 0, std::max(0, rows - visible));
        const int selected = std::clamp(current(level), 0, rows - 1);
        if (selected < first)
        {
            first = selected;
        }
        else if (selected >= first + visible)
        {
            first = selected - visible + 1;
        }
        return first;
    }

    inline std::array<UIRect, 3> ContextMenu::monitorPanels(float w, float h) const
    {
        const float s = h / 720.f, margin = 8 * s;
        auto bound = [&](UIRect r)
        {
            r.w = std::min(r.w, w - margin * 2);
            r.h = std::min(r.h, h * .86f);
            r.x = std::clamp(r.x, margin, std::max(margin, w - r.w - margin));
            r.y = std::clamp(r.y, margin, std::max(margin, h * .9f - r.h - margin));
            return r;
        };
        std::array<UIRect, 3> out{};
        if (selectionExtras)
        {
            const float width = std::min(360 * s, w - margin * 2);
            const float height = (22 + 28 * std::max(size_t(1), items(1).size()) + 35) * s;
            out[1] = {(w - width) * .5f, h * .85f - height, width, height};
            return out;
        }
        out[0] = bound({x * w, y * h, 480 * s, (22 + 28 * rootItems().size() + 35) * s});
        const auto parent = out[0];
        const float childX = parent.x - 372 * s >= margin ? parent.x - 372 * s : parent.x + parent.w + 12 * s;
        if (monitorSubWindow())
        {
            out[1] = bound({childX, parent.y + 22 * s, 360 * s,
                            (22 + 28 * (monitorRowOffset(1) + std::max(size_t(1), items(1).size())) + 35) * s});
        }
        else
        {
            out[1] = bound({parent.x + parent.w * .49f, parent.y + (46 + 28 * row) * s, parent.w * .51f - 12 * s,
                            std::min(h * .76f, (2 + 26 * std::max(size_t(1), items(1).size())) * s)});
        }
        out[2] = bound({childX, parent.y + (22 + 28 * row) * s, 370 * s, 88 * s});
        for (int i = 1; i < 3; ++i)
        {
            if (monitorPlaced[size_t(i)])
            {
                out[size_t(i)].x = monitorX[size_t(i)] * w;
                out[size_t(i)].y = monitorY[size_t(i)] * h;
                out[size_t(i)] = bound(out[size_t(i)]);
            }
        }
        return out;
    }

    inline UIRect ContextMenu::monitorField(int level, int index, float w, float h) const
    {
        const auto r = monitorPanels(w, h)[size_t(level)];
        const float s = h / 720.f;
        const float ratio = level == 0 ? .49f : .43f;
        return {r.x + r.w * ratio, r.y + (25 + 28 * (index + monitorRowOffset(level))) * s, r.w * (1 - ratio) - 12 * s,
                21 * s};
    }

    inline UIRect ContextMenu::monitorButton(int level, int which, float w, float h) const
    {
        const auto r = monitorPanels(w, h)[size_t(level)];
        const float s = h / 720.f;
        const float bw = r.w * .34f;
        return {r.x + r.w * (which ? .55f : .11f), r.y + r.h - 26 * s, bw, 18 * s};
    }

    inline bool ContextMenu::monitorFieldSelected(int level, int index, bool single) const
    {
        if (monitorDragLevel >= 0)
        {
            return false;
        }
        return monitorKeyboard ? (monitorFooter < 0 && focus() == level && (single || current(level) == index))
                               : (monitorHoverLevel == level && monitorHoverIndex == index);
    }

    inline bool ContextMenu::monitorButtonSelected(int level, int which) const
    {
        return monitorDragLevel < 0 && monitorFooter == which && monitorFooterLevel == level &&
               (monitorKeyboard || monitorHover);
    }

    inline UIRect ContextMenu::monitorDropdown(float w, float h) const
    {
        const auto r = monitorField(monitorSubWindow() ? 1 : 2, monitorSubWindow() ? sortRow : 0, w, h);
        const float s = h / 720.f;
        const float edge = std::max(.6f, s), yy = r.y + r.h;
        const int visible = std::max(1, int((std::min(h * .76f, h * .9f - 8 * s - yy) - 2 * edge) / (26 * s) + .001f));
        const float hh = 2 * edge + 26 * s * std::min(size_t(visible), std::max(size_t(1), items(2).size()));
        const float ww = std::max(r.w, 220 * s), xx = std::clamp(r.x, 8 * s, std::max(8 * s, w - ww - 8 * s));
        return {xx, yy, ww, hh};
    }

    inline UIRect ContextMenu::pointerTarget(float w, float h) const
    {
        const int level = focus();
        if (monitorFooter >= 0)
        {
            return monitorButton(monitorFooterLevel, monitorFooter, w, h);
        }
        if (level == 2)
        {
            if (!monitorPicker)
            {
                return monitorField(monitorSubWindow() ? 1 : 2, monitorSubWindow() ? sortRow : 0, w, h);
            }
            const auto r = monitorDropdown(w, h);
            return monitorListRow(r, 2, countryRow, h);
        }
        if (level == 1 && sliderWindow())
        {
            auto target = monitorSlider(sortRow, w, h);
            const float scale = h / 720.f;
            const int maximum = sliderMaximum(sortRow);
            target.x += target.w * (maximum > 0 ? float(sliderValue(sortRow)) / maximum : 0.f) - 4 * scale;
            target.w = 8 * scale;
            return target;
        }
        if (level == 1 && !monitorSubWindow())
        {
            const auto r = monitorPanels(w, h)[1];
            return monitorListRow(r, 1, sortRow, h);
        }
        return monitorField(level, current(level), w, h);
    }

    inline std::string ContextMenu::monitorTitle(int level) const
    {
        if (level == 0)
        {
            switch (settingsView)
            {
                case SettingsView::Cinematic:
                    return "Cinematic";
                default:
                    return "Showroom Settings";
            }
        }
        const auto branch = level == 1 ? childBranch() : thirdBranch();
        switch (branch)
        {
            case MenuBranch::Sort:
                return "Sort by";
            case MenuBranch::Categories:
                return "Category";
            case MenuBranch::Countries:
                return "Countries";
            case MenuBranch::Classes:
                return "Vehicle Classes";
            case MenuBranch::CollectionLogo:
                return "Collection";
            case MenuBranch::Logos:
                return "Logos";
            case MenuBranch::Extras:
                return "Extras";
            case MenuBranch::Framing:
                return "Vehicle Framing";
            case MenuBranch::Volume:
                return "Volume";
            case MenuBranch::Reflections:
            case MenuBranch::StudioViewReflections:
                return "Reflections";
            case MenuBranch::Display:
                return "Display Settings";
            case MenuBranch::BrandLogo:
                return "Manufacturer Logo";
            case MenuBranch::CarLogo:
                return "Car Name Logo";
            case MenuBranch::Extra1:
                return "Extras 1";
            case MenuBranch::Extra2:
                return "Extras 2";
            case MenuBranch::VehFuncsExtra:
                return "VehFuncs Extras";
            default:
                return "Settings";
        }
    }

    inline std::string ContextMenu::monitorValue(int level, int index) const
    {
        const auto rows = items(level);
        if (index < 0 || size_t(index) >= rows.size())
        {
            return {};
        }
        const auto& item = rows[size_t(index)];
        if (level == 0 && index == 0 && settingsView == SettingsView::Cinematic)
            return animatedStudioBackdrop(studioBackdropCode(studioViewSettings, styleChoice, backgroundChoice))
                       ? "Animated"
                       : "Static";
        const auto branch = item.child;
        if (branch != MenuBranch::None)
        {
            if (branch == MenuBranch::Language)
            {
                return Localization::names[size_t(std::clamp(language, 0, 6))];
            }
            if (branch == MenuBranch::FloorReflections || branch == MenuBranch::VehicleReflections)
            {
                constexpr const char* names[]{"Off", "Low", "Medium", "High", "Ultra"};
                return names[std::clamp(branch == MenuBranch::FloorReflections ? floorReflections : vehicleReflections,
                                        0, 4)];
            }
            if (branch == MenuBranch::StudioViewFloorReflections || branch == MenuBranch::StudioViewVehicleReflections)
            {
                constexpr const char* names[]{"Off", "Low", "Medium", "High", "Ultra"};
                return names[std::clamp(branch == MenuBranch::StudioViewFloorReflections
                                            ? studioViewSettings.floorReflectionQuality()
                                            : studioViewSettings.vehicleReflectionQuality(),
                                        0, 4)];
            }
            if (branch == MenuBranch::Antialiasing || branch == MenuBranch::AmbientOcclusion)
            {
                constexpr const char* names[]{"Off", "Standard", "High", "Ultra"};
                return names[std::clamp(branch == MenuBranch::Antialiasing ? antialiasing : ambientOcclusion, 0, 3)];
            }
            if (branch == MenuBranch::ShowroomStyle)
            {
                return styleChoice == 2 ? "Hot Pursuit" : styleChoice == 1 ? "Prologue" : "Default";
            }
            if (branch == MenuBranch::Music)
            {
                return musicChoice == lavenderTrack ? "Pearl Lavender" :
                       musicChoice == pursuitTrack ? "User Track Player" : "Track " + std::to_string(musicChoice);
            }
            if (branch == MenuBranch::Background)
            {
                return studioBackgroundNames[size_t(std::clamp(backgroundChoice, 0, studioBackgroundCount - 1))];
            }
            if (branch == MenuBranch::UnitFormat)
            {
                static constexpr const char* names[] = {"Auto", "Metric", "Imperial"};
                return names[std::clamp(unitFormat, 0, 2)];
            }
            if (branch == MenuBranch::Sort)
                return "Settings";
            if (branch == MenuBranch::SortId)
                return order == 5 ? "Ascending" : order == 6 ? "Descending" : "Not Set";
            if (branch == MenuBranch::SortName)
                return order == 0 || order == 2 ? "Ascending" : order == 1 ? "Descending" : "Not Set";
            if (branch == MenuBranch::SortPrice)
                return order == 8 ? "Ascending" : order == 9 ? "Descending" : "Not Set";
            if (branch == MenuBranch::SortTopSpeed)
                return order == 7 ? "Ascending" : order == 3 ? "Descending" : "Not Set";
            if (branch == MenuBranch::Countries)
                return categorySummary(countryMask, countryFilter, unsigned(countryCount), "All Countries",
                                       categoryOptionBits(true));
            if (branch == MenuBranch::Classes)
                return categorySummary(classMask, classFilter, unsigned(classCount), "All Classes",
                                       categoryOptionBits(false));
            if (branch == MenuBranch::CinematicAnimation)
            {
                return cinematicAnimated ? "On" : "Off";
            }
            if (branch == MenuBranch::CinematicRotation)
            {
                return cinematicPaused ? "Off" : "On";
            }
            if (branch == MenuBranch::StudioViewAnimate)
            {
                return studioViewSettings.animate ? "On" : "Off";
            }
            if (branch == MenuBranch::StudioViewScene)
            {
                auto settings = studioViewSettings;
                settings.validate();
                return studioBackdropName(studioBackdropCode(settings, styleChoice, backgroundChoice));
            }
            if (branch == MenuBranch::StudioViewColor)
            {
                return studioViewSurfaceName(studioViewSettings.wallColor);
            }
            if (branch == MenuBranch::StudioViewFloor)
            {
                return studioViewSurfaceName(studioViewSettings.floorColor);
            }
            if (branch == MenuBranch::StudioViewPalette)
            {
                return studioViewSettings.lighting().name;
            }
            if (branch == MenuBranch::StudioViewReflections)
            {
                return "Settings";
            }
            if (branch == MenuBranch::StudioViewShadows)
            {
                return studioViewSettings.shadows ? "On" : "Off";
            }
            if (branch == MenuBranch::StudioViewPause)
            {
                return studioViewPaused ? "Paused" : "Playing";
            }
            if (branch == MenuBranch::Hotspots || item.action == StudioAction::Hotspots)
            {
                return hotspots ? "On" : "Off";
            }
            if (branch == MenuBranch::Shadows)
            {
                return shadows ? "On" : "Off";
            }
            if (branch == MenuBranch::CollectionLogo)
                return collectionLogo ? "On" : "Off";
            if (branch == MenuBranch::DealershipLogo)
                return dealershipLogo ? "On" : "Off";
            if (branch == MenuBranch::BrandLogo)
            {
                return brandLogo ? "On" : "Off";
            }
            if (branch == MenuBranch::CarLogo)
            {
                return carLogo ? "On" : "Off";
            }
            if (branch == MenuBranch::DisplayModelId)
            {
                return displayModelId ? "On" : "Off";
            }
            if (branch == MenuBranch::DisplayModelName)
            {
                return displayModelName ? "On" : "Off";
            }
            const int extraGroup = extraBranchGroup(branch);
            if (extraGroup >= 0)
            {
                const size_t group = size_t(extraGroup);
                const auto& values = extras[group];
                return values.empty() ? "Default"
                                      : values[size_t(std::clamp(extraChoice[group], 0, int(values.size()) - 1))];
            }
            return "Settings";
        }
        if (item.action == StudioAction::EnterTransFender)
        {
            return customizationEnabled ? "Enter" : "Unavailable";
        }
        if (item.action == StudioAction::Cinematic || item.action == StudioAction::EnterPhoto)
        {
            return "Enter";
        }
        return item.label;
    }

    inline std::string ContextMenu::help() const
    {
        if (!open || (!monitorHover && monitorDragLevel < 0))
        {
            return {};
        }
        if (monitorDragLevel >= 0 || monitorHeaderHover || monitorFooter >= 0 ||
            (!monitorKeyboard && monitorHoverLevel < 0 && sliderDrag < 0))
        {
            return {};
        }
        const int level = monitorHelpLevel >= 0 ? monitorHelpLevel : focus();
        const auto rows = items(level);
        const int index = monitorHelpLevel >= 0 ? monitorHelpIndex : current(level);
        if (index < 0 || size_t(index) >= rows.size())
        {
            return {};
        }
        const auto item = rows[size_t(index)];
        if (item.action == StudioAction::StudioViewType)
            return "Choose animated or static studio backgrounds";
        if (item.child == MenuBranch::DealershipLogo || item.action == StudioAction::DealershipLogo)
            return "With Manufacturer and Name on and both images available, show dealership identity above country/class; shared by dealerships only";
        const auto branch = item.child;
        if (branch == MenuBranch::CinematicAnimation || item.action == StudioAction::CinematicAnimation)
        {
            return "Pause or resume the studio background and shadow animation";
        }
        if (branch == MenuBranch::CinematicRotation || item.action == StudioAction::CinematicRotation)
        {
            return "Pause or resume vehicle rotation without changing the studio animation";
        }
        if (branch == MenuBranch::StudioViewAnimate || item.action == StudioAction::StudioViewAnimate)
        {
            if (studioViewSettings.scene == StudioViewScene::Softbox)
            {
                return "Keep the studio shadows moving while vehicle rotation is paused";
            }
            return "Keep the studio animation and shadows moving while vehicle rotation is paused";
        }
        if (branch == MenuBranch::StudioViewScene || item.action == StudioAction::StudioViewScene)
        {
            return "Choose the studio surrounding the vehicle";
        }
        if (branch == MenuBranch::StudioViewColor || item.action == StudioAction::StudioViewColor)
        {
            return "Change the studio background color";
        }
        if (branch == MenuBranch::StudioViewFloor || item.action == StudioAction::StudioViewFloor)
        {
            return "Change the studio floor color";
        }
        if (branch == MenuBranch::StudioViewPalette || item.action == StudioAction::StudioViewPalette)
        {
            return "Choose the lighting color for the animated studio";
        }
        if (branch == MenuBranch::StudioViewReflections || item.action == StudioAction::StudioViewReflections)
            return "Choose the quality of floor and vehicle reflections";
        if (branch == MenuBranch::StudioViewFloorReflections || item.action == StudioAction::StudioViewFloorReflections)
            return "Adjust the quality of the vehicle reflection on the floor";
        if (branch == MenuBranch::StudioViewVehicleReflections || item.action == StudioAction::StudioViewVehicleReflections)
            return "Adjust the quality of reflections on the vehicle";
        if (branch == MenuBranch::StudioViewShadows || item.action == StudioAction::StudioViewShadows)
        {
            return "Show or hide the vehicle shadow in the studio";
        }
        if (branch == MenuBranch::StudioViewPause || item.action == StudioAction::StudioViewPause)
        {
            return "Pause or resume vehicle rotation without changing the selected studio";
        }
        if (branch == MenuBranch::Hotspots || item.action == StudioAction::Hotspots)
        {
            return "Show interactive hotspots on the vehicle";
        }
        if (branch == MenuBranch::Language || item.action == StudioAction::Language)
        {
            return "Choose the menu and description language";
        }
        if (branch == MenuBranch::Reflections || branch == MenuBranch::FloorReflections ||
            branch == MenuBranch::VehicleReflections || item.action == StudioAction::FloorReflections ||
            item.action == StudioAction::VehicleReflections)
        {
            return "Adjust separate floor mirrors and masked vehicle reflections; quality adapts to supported render targets";
        }
        if (branch == MenuBranch::AmbientOcclusion || item.action == StudioAction::AmbientOcclusion)
        {
            return "Shade nearby surfaces independently of cast shadows; High and Ultra use private depth and normals when supported";
        }
        if (branch == MenuBranch::Antialiasing || item.action == StudioAction::Antialiasing)
        {
            return "Smooth rendered edges with capability-tested multisampling and bounded render-target memory";
        }
        if (branch == MenuBranch::Music || item.action == StudioAction::Music)
        {
            return "Choose the music for this showroom";
        }
        if (branch == MenuBranch::Background || item.action == StudioAction::Background)
        {
            return "Choose a background for the current showroom, country or class";
        }
        if (branch == MenuBranch::UnitFormat || item.action == StudioAction::UnitFormat)
        {
            return "Choose Windows measurement units, metric units or imperial units";
        }
        if (branch == MenuBranch::Categories)
        {
            return "Filter the vehicle list by class and country";
        }
        if (branch == MenuBranch::Sort)
        {
            return "Choose the order of the vehicle list";
        }
        if (branch == MenuBranch::SortId)
            return "Sort vehicles by model ID, lowest or highest first";
        if (branch == MenuBranch::SortName)
            return "Sort vehicles by model name, A to Z or Z to A";
        if (branch == MenuBranch::SortTopSpeed)
            return "Sort vehicles by top speed, slowest or fastest first";
        if (branch == MenuBranch::SortPrice)
            return "Sort vehicles by price, lowest or highest first";
        if (branch == MenuBranch::Countries || item.action == StudioAction::FilterCountry)
        {
            return "Show vehicles from the selected country";
        }
        if (branch == MenuBranch::Classes || item.action == StudioAction::FilterClass)
        {
            return "Show vehicles from the selected class";
        }
        if (branch == MenuBranch::Shadows || item.action == StudioAction::Shadows)
        {
            return "Switch the studio vehicle shadow on or off";
        }
        if (branch == MenuBranch::Display)
        {
            return "Choose the information beside the vehicle name below the thumbnails";
        }
        if (branch == MenuBranch::DisplayModelId || item.action == StudioAction::DisplayModelId)
        {
            return "Show the model ID beside the vehicle name below the thumbnails";
        }
        if (branch == MenuBranch::DisplayModelName || item.action == StudioAction::DisplayModelName)
        {
            return "Show the model name beside the vehicle name below the thumbnails";
        }
        if (branch == MenuBranch::CollectionLogo || item.action == StudioAction::CollectionLogo)
            return "Show or hide collection identity in the keyboard showroom; manufacturer logos keep their existing priority";
        if (branch == MenuBranch::Logos)
        {
            return "Choose the manufacturer and car name logo display";
        }
        if (branch == MenuBranch::BrandLogo || item.action == StudioAction::BrandLogo)
        {
            return "Use a supplied manufacturer logo when available";
        }
        if (branch == MenuBranch::CarLogo || item.action == StudioAction::CarLogo)
        {
            return "Use a supplied car name logo when available";
        }
        if (branch == MenuBranch::ShowroomStyle || item.action == StudioAction::ShowroomStyle)
            return "Choose the showroom layout and presentation style";
        if (level > 0 && childBranch() == MenuBranch::Framing)
            return "Zoom in or out for this vehicle. Changes save automatically";
        if (branch == MenuBranch::Framing)
            return "Adjust the zoom for this vehicle. Changes save automatically";
        if (branch == MenuBranch::Volume || item.action == StudioAction::Volume)
        {
            return "Adjust the game's radio/music and sound effects volume";
        }
        if (branch == MenuBranch::Extras)
        {
            return "Drag a slider to preview and select an available extra configuration";
        }
        if (item.action == StudioAction::EnterPhoto)
        {
            return "Frame and photograph the animated studio";
        }
        if (item.action == StudioAction::EnterTransFender)
        {
            return "Open TransFender to preview and select parts";
        }
        if (branch == MenuBranch::Extra1 || branch == MenuBranch::Extra2 || item.action == StudioAction::Extra1 ||
            item.action == StudioAction::Extra2)
        {
            return "Preview and apply this native extra category";
        }
        if (branch == MenuBranch::VehFuncsExtra || item.action == StudioAction::VehFuncsExtra)
        {
            return "Preview and apply one VehFuncs extra configuration";
        }
        if (level == 2 && childBranch() == MenuBranch::Sort)
        {
            const bool ascending = index == 0;
            switch (thirdBranch())
            {
                case MenuBranch::SortId:
                    return ascending ? "Show the lowest model IDs first" : "Show the highest model IDs first";
                case MenuBranch::SortName:
                    return ascending ? "Sort model names from A to Z" : "Sort model names from Z to A";
                case MenuBranch::SortTopSpeed:
                    return ascending ? "Show the slowest vehicles first" : "Show the fastest vehicles first";
                case MenuBranch::SortPrice:
                    return ascending ? "Show the least expensive vehicles first" : "Show the most expensive vehicles first";
                default:
                    break;
            }
        }
        switch (item.action)
        {
            case StudioAction::SortAscending:
                return "Order vehicles by name from A to Z";
            case StudioAction::SortDescending:
                return "Order vehicles by name from Z to A";
            case StudioAction::SortSpeed:
                return "Order vehicles by their top speed";
            case StudioAction::SortModelId:
                return "Order vehicles by model ID";
            case StudioAction::Favorites:
            case StudioAction::AllCars:
                return "Switch between favorites and the complete vehicle list";
            case StudioAction::Cinematic:
                return "Orbit and zoom around the selected vehicle";
            default:
                return {};
        }
    }

    inline UIRect ContextMenu::monitorListRow(UIRect list, int level, int index, float h) const
    {
        const float edge = std::max(.6f, h / 720.f), slot = 26 * h / 720.f;
        const float top = list.y + edge + (index - monitorStart(level, h, list.h)) * slot;
        const float bottom = std::min(top + slot, list.y + list.h - edge);
        if (top < list.y + edge - .01f || bottom <= top)
        {
            return {};
        }
        return {list.x + edge, top, std::max(0.f, list.w - 2 * edge), bottom - top};
    }

    inline bool ContextMenu::fieldOpensWindow(int level, int index) const
    {
        const auto rows = items(level);
        if (index < 0 || size_t(index) >= rows.size())
        {
            return false;
        }
        const auto b = rows[size_t(index)].child;
        return b == MenuBranch::Framing || b == MenuBranch::Display || b == MenuBranch::Logos ||
               b == MenuBranch::Extras || b == MenuBranch::Volume || b == MenuBranch::Reflections ||
               b == MenuBranch::StudioViewReflections || b == MenuBranch::Categories || b == MenuBranch::Sort ||
               rows[size_t(index)].action == StudioAction::EnterTransFender ||
               rows[size_t(index)].action == StudioAction::EnterPhoto ||
               rows[size_t(index)].action == StudioAction::Cinematic;
    }

    inline int ContextMenu::audibleTarget() const
    {
        if ((!open && !selectionExtras) || monitorDragLevel >= 0 || (!selectionExtras && monitorHeaderHover))
        {
            return -1;
        }
        if (monitorFooter >= 0)
        {
            return 10000 + monitorFooterLevel * 2 + monitorFooter;
        }
        if (monitorKeyboard)
        {
            return focus() * 1000 + current(focus());
        }
        if (monitorHoverLevel >= 0 && monitorHoverIndex >= 0)
        {
            return monitorHoverLevel * 1000 + monitorHoverIndex;
        }
        return -1;
    }

    inline UIRect ContextMenu::monitorSlider(int index, float w, float h) const
    {
        const auto field = monitorField(1, index, w, h);
        const float scale = h / 720.f;
        return {field.x + 9 * scale, field.y + 3 * scale, std::max(1.f, field.w - 18 * scale), field.h - 6 * scale};
    }

    inline bool ContextMenu::monitorSlide(float px, float py, float w, float h, bool down, bool pressed)
    {
        if ((!selectionExtras && (!open || !sub)) || !sliderWindow())
        {
            sliderDrag = -1;
            return false;
        }
        if (!down)
        {
            sliderDrag = -1;
            return false;
        }
        if (pressed)
        {
            for (int i = 0; i < int(items(1).size()); ++i)
            {
                if (monitorField(1, i, w, h).contains(px, py))
                {
                    sliderDrag = i;
                    break;
                }
            }
        }
        if (sliderDrag < 0)
        {
            return false;
        }
        const auto track = monitorSlider(sliderDrag, w, h);
        const int value = int(std::lround(std::clamp((px - track.x) / track.w, 0.f, 1.f) * sliderMaximum(sliderDrag)));
        setSliderValue(sliderDrag, value);
        sortRow = sliderDrag;
        focusLevel = 1;
        monitorKeyboard = false;
        monitorHover = true;
        monitorHoverLevel = 1;
        monitorHoverIndex = sliderDrag;
        monitorFooter = -1;
        monitorPicker = false;
        return true;
    }

    inline void ContextMenu::monitorPoint(float px, float py, float w, float h)
    {
        monitorHover = monitorHeaderHover = monitorKeyboard = false;
        monitorHelpLevel = monitorHelpIndex = monitorHoverLevel = monitorHoverIndex = monitorFooter = -1;
        if (monitorDragLevel >= 0 || sliderDrag >= 0)
        {
            monitorHover = true;
            return;
        }
        const float scale = h / 720.f;
        if (settingsView == SettingsView::Cinematic)
        {
            const auto f = monitorField(0, 0, w, h);
            typeSide = stepArrowBounds(f, scale, -1).contains(px, py)  ? -1
                       : stepArrowBounds(f, scale, 1).contains(px, py) ? 1
                                                                       : 0;
        }
        const auto boxes = monitorPanels(w, h);
        auto footer = [&](int level)
        {
            for (int button = 0; button < 2; ++button)
            {
                if (monitorButton(level, button, w, h).contains(px, py))
                {
                    monitorFooterLevel = level;
                    monitorFooter = button;
                    monitorHover = true;
                    return true;
                }
            }
            return false;
        };
        auto field = [&](int level, int index)
        {
            if (!monitorField(level, index, w, h).contains(px, py))
            {
                return false;
            }
            monitorHoverLevel = level;
            monitorHoverIndex = index;
            return true;
        };
        auto list = [&](UIRect box, int level)
        {
            if (!box.contains(px, py))
            {
                return false;
            }
            const auto rows = items(level);
            for (int i = monitorStart(level, h, box.h); i < int(rows.size()); ++i)
            {
                if (monitorListRow(box, level, i, h).contains(px, py))
                {
                    if (level == 2)
                    {
                        countryRow = i;
                        countryFocus = true;
                    }
                    else
                    {
                        sortRow = i;
                        countryFocus = false;
                    }
                    focusLevel = level;
                    monitorHover = true;
                    monitorHoverLevel = level;
                    monitorHoverIndex = i;
                    return true;
                }
            }
            return true;
        };
        if (monitorPicker && list(monitorDropdown(w, h), 2))
        {
            return;
        }
        if (monitorSelectorWindow())
        {
            const auto box = boxes[2];
            if (box.contains(px, py))
            {
                if (footer(2))
                {
                    return;
                }
                monitorHeaderHover = py < box.y + 22 * scale;
                field(2, 0);
                monitorHover = monitorHeaderHover || monitorHoverLevel == 2;
                return;
            }
        }
        if (sub)
        {
            if (monitorSubWindow())
            {
                const auto box = boxes[1];
                if (box.contains(px, py))
                {
                    if (footer(1))
                    {
                        return;
                    }
                    monitorHeaderHover = py < box.y + 22 * scale;
                    monitorHover = monitorHeaderHover;
                    const int i = int((py - box.y - 22 * scale) / (28 * scale));
                    if (py >= box.y + 22 * scale && py < box.y + box.h - 35 * scale && i >= 0 &&
                        size_t(i) < items(1).size())
                    {
                        monitorHelpLevel = 1;
                        monitorHelpIndex = i;
                        monitorHover = true;
                        if (field(1, i))
                        {
                            if (sortRow != i)
                            {
                                monitorPicker = false;
                                countryFocus = false;
                            }
                            sortRow = i;
                            focusLevel = 1;
                            countryFocus = false;
                        }
                    }
                    return;
                }
            }
            else if (!monitorSelectorWindow() && list(boxes[1], 1))
            {
                return;
            }
        }
        const auto box = boxes[0];
        if (!box.contains(px, py))
        {
            return;
        }
        if (footer(0))
        {
            return;
        }
        monitorHeaderHover = py < box.y + 22 * scale;
        monitorHover = monitorHeaderHover;
        const int i = int((py - box.y - 22 * scale) / (28 * scale));
        if (py >= box.y + 22 * scale && i >= 0 && size_t(i) < rootItems().size())
        {
            monitorHelpLevel = 0;
            monitorHelpIndex = i;
            monitorHover = true;
            if (field(0, i) && !sub)
            {
                if (row != i)
                {
                    row = i;
                    sortRow = countryRow = 0;
                    countryFocus = monitorPicker = false;
                }
                focusLevel = 0;
                countryFocus = false;
            }
        }
    }

    inline void ContextMenu::monitorBack()
    {
        monitorCancelled = true;
        monitorHover = true;
        monitorHeaderHover = false;
        monitorHelpLevel = monitorHelpIndex = monitorHoverLevel = monitorHoverIndex = monitorFooter = -1;
        if (monitorPicker)
        {
            monitorPicker = false;
            if (monitorSubWindow())
            {
                countryFocus = false;
                focusLevel = 1;
            }
            return;
        }
        if (focus() == 2)
        {
            countryFocus = false;
            focusLevel = 1;
            return;
        }
        if (sub)
        {
            sub = countryFocus = false;
            focusLevel = 0;
            return;
        }
        finish(-1);
    }

    inline void ContextMenu::monitorMove(int dx, int dy)
    {
        if (!open)
        {
            return;
        }
        monitorHover = monitorKeyboard = true;
        monitorHeaderHover = false;
        monitorHelpLevel = monitorHelpIndex = monitorHoverLevel = monitorHoverIndex = -1;
        const int level = monitorFooter >= 0 ? monitorFooterLevel : focus();
        if (monitorFooter >= 0)
        {
            if (dx)
            {
                monitorFooter = std::clamp(monitorFooter + dx, 0, 1);
            }
            if (dy)
            {
                monitorFooter = -1;
                focusLevel = level;
                countryFocus = level == 2;
                if (level == 0)
                {
                    row = dy < 0 ? int(rootItems().size()) - 1 : 0;
                    sub = false;
                }
                else if (level == 1)
                {
                    sortRow = dy < 0 ? int(items(1).size()) - 1 : 0;
                }
            }
            return;
        }
        if (level == 1 && sliderWindow() && dx)
        {
            setSliderValue(sortRow, sliderValue(sortRow) + dx);
            return;
        }
        if (dx && level == 0 && settingsView == SettingsView::Cinematic && row == 0)
        {
            typeSide = dx;
            typeChanged = true;
            return;
        }
        if (dx < 0)
        {
            monitorBack();
            return;
        }
        if (level == 2)
        {
            if (!monitorPicker)
            {
                if (dx > 0)
                {
                    monitorPicker = true;
                }
                else if (dy)
                {
                    monitorFooter = dy > 0 ? 0 : 1;
                    monitorFooterLevel = level;
                }
                return;
            }
            const int n = int(items(2).size());
            if (n)
            {
                countryRow = (countryRow + dy % n + n) % n;
            }
            return;
        }
        if (dx > 0)
        {
            const auto rows = items(level);
            const int index = current(level);
            if (index >= 0 && size_t(index) < rows.size() && rows[size_t(index)].child != MenuBranch::None)
            {
                monitorActivate();
            }
            return;
        }
        const int n = int(items(level).size());
        if (!n)
        {
            return;
        }
        if (level == 0)
        {
            if (row + dy >= n || row + dy < 0)
            {
                monitorFooter = dy > 0 ? 0 : 1;
                monitorFooterLevel = level;
                sub = countryFocus = monitorPicker = false;
            }
            else
            {
                row = (row + dy % n + n) % n;
                sortRow = countryRow = 0;
                sub = countryFocus = monitorPicker = false;
            }
        }
        else
        {
            if (monitorSubWindow() && (sortRow + dy >= n || sortRow + dy < 0))
            {
                monitorFooter = dy > 0 ? 0 : 1;
                monitorFooterLevel = level;
            }
            else
            {
                sortRow = (sortRow + dy % n + n) % n;
            }
            countryRow = 0;
            monitorPicker = countryFocus = false;
        }
    }

    inline StudioAction ContextMenu::monitorActivate()
    {
        if (!open)
        {
            return StudioAction::None;
        }
        monitorHover = true;
        monitorHelpLevel = monitorHelpIndex = -1;
        const int level = monitorFooter >= 0 ? monitorFooterLevel : focus();
        if (monitorFooter >= 0)
        {
            const int button = monitorFooter;
            monitorCancelled = button == 0;
            monitorFooter = -1;
            monitorPicker = false;
            if (level == 0)
            {
                finish(button == 0 ? -1 : 1);
            }
            else if (level == 1)
            {
                sub = countryFocus = false;
                focusLevel = 0;
            }
            else
            {
                monitorBack();
            }
            return StudioAction::None;
        }
        const auto rows = items(level);
        const int index = current(level);
        if (index < 0 || size_t(index) >= rows.size())
        {
            return StudioAction::None;
        }
        if (level == 2 && !monitorPicker)
        {
            monitorPicker = true;
            return StudioAction::None;
        }
        const auto item = rows[size_t(index)];
        if (item.action == StudioAction::StudioViewType)
            return item.action;
        if (item.action == StudioAction::EnterTransFender && !customizationEnabled)
        {
            return StudioAction::None;
        }
        if (item.child != MenuBranch::None)
        {
            if (level == 0)
            {
                sub = true;
                focusLevel = 1;
                countryFocus = false;
                sortRow = 0;
                monitorPlaced[1] = false;
                const auto options = items(1);
                for (size_t i = 0; i < options.size(); ++i)
                {
                    if (options[i].checked)
                    {
                        sortRow = int(i);
                        break;
                    }
                }
            }
            else
            {
                countryFocus = true;
                focusLevel = 2;
                countryRow = 0;
                monitorPicker = monitorSubWindow();
                monitorPlaced[2] = false;
                const auto options = items(2);
                for (size_t i = 0; i < options.size(); ++i)
                {
                    if (options[i].checked)
                    {
                        countryRow = int(i);
                        break;
                    }
                }
            }
            countries = thirdBranch() == MenuBranch::Countries;
            return StudioAction::None;
        }
        if (level == 1 && sliderWindow())
        {
            return StudioAction::None;
        }
        choice = item.value;
        if (level == 2 && monitorSubWindow())
        {
            monitorPicker = false;
            countryFocus = false;
            focusLevel = 1;
        }
        else if (item.action == StudioAction::Shadows)
        {
            sub = false;
            focusLevel = 0;
            countryFocus = false;
        }
        else
        {
            open = sub = countries = countryFocus = monitorPicker = false;
        }
        return item.action;
    }

    inline StudioAction ContextMenu::monitorClick(float px, float py, float w, float h)
    {
        if (!open)
        {
            return StudioAction::None;
        }
        monitorPoint(px, py, w, h);
        const float s = h / 720.f;
        const auto boxes = monitorPanels(w, h);
        auto pick = [&](UIRect box, int level)
        {
            const auto rows = items(level);
            for (int i = monitorStart(level, h, box.h); i < int(rows.size()); ++i)
            {
                if (monitorListRow(box, level, i, h).contains(px, py))
                {
                    if (level == 2)
                    {
                        countryRow = i;
                        countryFocus = true;
                    }
                    else
                    {
                        sortRow = i;
                        countryFocus = false;
                    }
                    focusLevel = level;
                    return true;
                }
            }
            return false;
        };
        if (monitorPicker && pick(monitorDropdown(w, h), 2))
        {
            return monitorActivate();
        }
        if (monitorSelectorWindow())
        {
            if (monitorField(2, 0, w, h).contains(px, py))
            {
                monitorPicker = !monitorPicker;
                return StudioAction::None;
            }
            for (int i = 0; i < 2; ++i)
            {
                if (monitorButton(2, i, w, h).contains(px, py))
                {
                    return monitorActivate();
                }
            }
            if (boxes[2].contains(px, py))
            {
                return StudioAction::None;
            }
        }
        if (sub)
        {
            if (monitorSubWindow())
            {
                for (size_t i = 0; i < items(1).size(); ++i)
                {
                    if (monitorField(1, int(i), w, h).contains(px, py))
                    {
                        sortRow = int(i);
                        focusLevel = 1;
                        countryFocus = false;
                        return monitorActivate();
                    }
                }
                for (int i = 0; i < 2; ++i)
                {
                    if (monitorButton(1, i, w, h).contains(px, py))
                    {
                        return monitorActivate();
                    }
                }
                if (boxes[1].contains(px, py))
                {
                    return StudioAction::None;
                }
            }
            else if (!monitorSelectorWindow() && pick(boxes[1], 1))
            {
                return monitorActivate();
            }
        }
        for (size_t i = 0; i < rootItems().size(); ++i)
        {
            if (monitorField(0, int(i), w, h).contains(px, py))
            {
                if (settingsView == SettingsView::Cinematic && i == 0 && !typeSide)
                    return StudioAction::None;
                row = int(i);
                focusLevel = 0;
                countryFocus = sub = monitorPicker = false;
                return monitorActivate();
            }
        }
        for (int i = 0; i < 2; ++i)
        {
            if (monitorButton(0, i, w, h).contains(px, py))
            {
                return monitorActivate();
            }
        }
        if (boxes[0].contains(px, py))
        {
            return StudioAction::None;
        }
        monitorCancelled = true;
        if (monitorPicker)
        {
            monitorPicker = false;
            return StudioAction::None;
        }
        if (sub)
        {
            sub = countryFocus = false;
            focusLevel = 0;
        }
        else if (!boxes[0].contains(px, py))
        {
            finish(-1);
        }
        (void)s;
        return StudioAction::None;
    }

    inline bool ContextMenu::monitorDrag(float px, float py, float w, float h, bool down, bool pressed)
    {
        if (!open)
        {
            return false;
        }
        if (!down)
        {
            monitorDragLevel = -1;
            return false;
        }
        const float s = h / 720.f;
        const auto boxes = monitorPanels(w, h);
        if (pressed)
        {
            if ((monitorPicker && monitorDropdown(w, h).contains(px, py)) ||
                (sub && !monitorSubWindow() && !monitorSelectorWindow() && boxes[1].contains(px, py)))
            {
                return false;
            }
            for (int level = 2; level >= 0; --level)
            {
                if ((level == 2 && !monitorSelectorWindow()) || (level == 1 && (!sub || !monitorSubWindow())))
                {
                    continue;
                }
                const auto r = boxes[size_t(level)];
                if (UIRect{r.x, r.y, r.w, 22 * s}.contains(px, py))
                {
                    monitorDragLevel = level;
                    monitorDragX = px - r.x;
                    monitorDragY = py - r.y;
                    monitorPicker = false;
                    break;
                }
            }
        }
        if (monitorDragLevel < 0)
        {
            return false;
        }
        const int level = monitorDragLevel;
        const auto r = boxes[size_t(level)];
        const float xx = std::clamp(px - monitorDragX, 8 * s, std::max(8 * s, w - r.w - 8 * s)),
                    yy = std::clamp(py - monitorDragY, 8 * s, std::max(8 * s, h * .9f - r.h - 8 * s));
        if (level == 0)
        {
            x = xx / w;
            y = yy / h;
        }
        else
        {
            monitorX[size_t(level)] = xx / w;
            monitorY[size_t(level)] = yy / h;
            monitorPlaced[size_t(level)] = true;
        }
        monitorHover = monitorHeaderHover = true;
        monitorKeyboard = false;
        monitorHoverLevel = monitorHoverIndex = monitorFooter = -1;
        return true;
    }
