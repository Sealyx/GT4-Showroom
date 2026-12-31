        void monitorSettings(IDirect3DDevice9* d, float W, float H, const Model& s, const Entry& entry, bool extrasOnly = false,
                             float panelAlpha = 1, float panelOffset = 0)
        {
#ifdef BODY_REVIEW
            if (extrasOnly)
                ++extrasPanelDraws;
#endif
            ContextMenu snapshot;
            if (extrasOnly)
            {
                snapshot = s.ui.menu;
                snapshot.selectionExtras = true;
            }
            const auto& m = extrasOnly ? snapshot : s.ui.menu;
            const auto shift = [&](UIRect box)
            {
                box.y += panelOffset;
                return box;
            };
            const float scale = H / 720.f;
            const float alpha = extrasOnly ? panelAlpha : ease(float((s.clock - m.began) / .12));
            auto boxes = m.monitorPanels(W, H);
            for (auto& box : boxes)
                box = shift(box);
            auto window = [&](int level, bool single)
            {
                const auto r = boxes[size_t(level)];
                rect(d, r.x + 3 * scale, r.y + 3 * scale, r.w, r.h, color(0, .26f * alpha));
                rect(d, r.x, r.y, r.w, r.h, color(0xB6B6BB, alpha));
                rect(d, r.x, r.y, r.w, 21 * scale, color(0x17130A, alpha));
                text(d, m.monitorTitle(level), r.x + r.w * .5f,
                     r.y + (level == 0 && m.settingsView != SettingsView::Cinematic ? 3.f : 2.f) * scale,
                     fitted(m.monitorTitle(level), 13 * scale, r.w - 20 * scale, true), color(0xD0D0D2, alpha), true, 0,
                     true);
                const auto rows = m.items(level);
                const int count = single ? 1 : int(rows.size());
                const int offset = m.monitorRowOffset(level);
                if (offset)
                {
                    const float top = r.y + 22 * scale;
                    rect(d, r.x + 2 * scale, top, r.w - 4 * scale, 28 * scale, color(0xB4B4B9, alpha));
                    text(d, "Model Name", r.x + 12 * scale, top + 4 * scale, 13.5f * scale, color(0x08080C, alpha),
                         false, 0, true);
                    auto nameField = shift(m.monitorField(level, 0, W, H));
                    nameField.y = top + 3 * scale;
                    monitorBevel(d, nameField, alpha, scale, false, false, false);
                    const auto caption = vehicleCaption(entry, s.ui);
                    text(d, caption, nameField.x + 9 * scale, nameField.y + 3.4f * scale,
                         fitted(caption, 13.5f * scale, nameField.w - 18 * scale, true), color(0x08080C, alpha),
                         false, 0, true);
                }
                for (int i = 0; i < count; ++i)
                {
                    const float yy = r.y + (22 + 28 * (i + offset)) * scale;
                    if (yy + 28 * scale > r.y + r.h - 35 * scale + .01f)
                    {
                        break;
                    }
                    rect(d, r.x + 2 * scale, yy, r.w - 4 * scale, 28 * scale,
                         color((i + offset) % 2 ? 0xACACB1 : 0xB4B4B9, alpha));
                    const auto field = shift(m.monitorField(level, i, W, H));
                    std::string caption, value;
                    if (single)
                    {
                        const auto b = m.thirdBranch();
                        caption = b == MenuBranch::Countries ? "Country"
                                  : b == MenuBranch::Classes ? "Class"
                                                             : "Selection";
                        const auto options = m.items(2);
                        if (!options.empty())
                        {
                            value = options[size_t(std::clamp(m.countryRow, 0, int(options.size()) - 1))].label;
                        }
                    }
                    else
                    {
                        caption = rows[size_t(i)].label;
                        value = m.monitorValue(level, i);
                    }
                    text(d, caption, r.x + 12 * scale, yy + 4 * scale,
                         fitted(caption, 13.5f * scale, field.x - r.x - 22 * scale, true), color(0x08080C, alpha),
                         false, 0, true);
                    if (level == 1 && m.sliderWindow())
                    {
                        const auto track = shift(m.monitorSlider(i, W, H));
                        const float center = track.y + track.h * .5f;
                        const float filled = track.w * m.sliderValue(i) / std::max(1, m.sliderMaximum(i));
                        rect(d, track.x, center - 2 * scale, track.w, 4 * scale, color(0x92939A, alpha));
                        rect(d, track.x, center - 1.5f * scale, filled, 3 * scale, color(0xF3AA27, alpha));
                        const UIRect knob{track.x + filled - 4 * scale, track.y, 8 * scale, track.h};
                        const bool editedKnob =
                            buttonBackdrop(d, m.monitorFieldSelected(level, i) ? "slider-highlight" : "slider-normal",
                                           knob, alpha, false);
                        if (!editedKnob)
                        {
                            const auto& ramp = m.monitorFieldSelected(level, i) ? monitorOrange : monitorArrowGray;
                            for (size_t band = 0; band < ramp.size(); ++band)
                            {
                                rect(d, knob.x, knob.y + knob.h * band / ramp.size(), knob.w,
                                     knob.h / ramp.size() + .1f, color(ramp[band], alpha));
                            }
                        }
                    }
                    else if (level == 0 && !single && rows[size_t(i)].action == StudioAction::StudioViewType)
                    {
                        monitorBevel(d, field, alpha, scale, false, false, false);
                        const auto left = stepArrowBounds(field, scale, -1), right = stepArrowBounds(field, scale, 1);
                        const float edge = left.w;
                        monitorStepArrow(d, left, scale, m.monitorFieldSelected(level, i) && m.typeSide < 0, -1, alpha);
                        monitorStepArrow(d, right, scale, m.monitorFieldSelected(level, i) && m.typeSide > 0, 1, alpha);
                        text(d, value, field.x + field.w * .5f, field.y + 3.4f * scale,
                             fitted(value, 13 * scale, field.w - 2 * edge, true), color(0x151519, alpha), true, 0,
                             true);
                    }
                    else
                    {
                        monitorBevel(d, field, alpha, scale, m.monitorFieldSelected(level, i, single),
                                     !single && m.fieldOpensWindow(level, i));
                        text(d, value, field.x + 8 * scale, field.y + 3.4f * scale,
                             fitted(value, 13.5f * scale, monitorArrowPanel(field, scale).x - field.x - 12 * scale,
                                    true),
                             color(0x08080C, alpha), false, 0, true);
                    }
                }
                monitorButton(d, shift(m.monitorButton(level, 0, W, H)), level ? "Back" : "Cancel", alpha, scale,
                              m.monitorButtonSelected(level, 0));
                monitorButton(d, shift(m.monitorButton(level, 1, W, H)), "OK", alpha, scale,
                              m.monitorButtonSelected(level, 1));
            };
            auto dropdown = [&](UIRect r, int level)
            {
                const float reveal = ease(float((s.clock - m.monitorChanged) / .09));
                if (reveal <= .001f)
                {
                    return;
                }
                const float a = alpha * reveal;
                rect(d, r.x + 3 * scale, r.y + 3 * scale, r.w, r.h, color(0, .36f * a));
                rect(d, r.x, r.y, r.w, r.h, color(0xE1E1E3, a));
                rect(d, r.x, r.y, r.w, scale, color(0xFAFAFA, a));
                rect(d, r.x + r.w - scale, r.y, scale, r.h, color(0x55565B, a));
                rect(d, r.x, r.y + r.h - scale, r.w, scale, color(0x55565B, a));
                const auto options = m.items(level);
                const int first = m.monitorStart(level, H, r.h);
                for (int i = first; i < int(options.size()); ++i)
                {
                    const auto row = m.monitorListRow(r, level, i, H);
                    if (row.h < 25 * scale)
                    {
                        break;
                    }
                    const auto& item = options[size_t(i)];
                    const bool multi = level == 2 && (item.action == StudioAction::FilterCountry ||
                                                      item.action == StudioAction::FilterClass);
                    if (multi && item.value < 0)
                    {
                        rect(d, row.x + 9 * scale, row.y + row.h - 1.5f * scale, row.w - 18 * scale, .7f * scale,
                             color(0x8B8C92, a));
                        rect(d, row.x + 9 * scale, row.y + row.h - .8f * scale, row.w - 18 * scale, .7f * scale,
                             color(0xFAFAFA, a));
                    }
                    if (multi)
                    {
                        const float side = 13 * scale;
                        const float x = row.x + row.w - 23 * scale;
                        const float y = row.y + (row.h - side) * .5f;
                        rect(d, x, y, side, side, color(0x16171A, a));
                        rect(d, x + scale, y + scale, side - 2 * scale, side - 2 * scale,
                             color(item.checked ? 0xEEB039 : 0xE1E1E3, a));
                    }
                    else if (m.current(level) == i)
                    {
                        rect(d, r.x, row.y, row.x + row.w - r.x, row.h, color(0xEEB039, a));
                    }
                    text(d, item.label, row.x + 13 * scale, row.y + 4 * scale,
                         fitted(item.label, 13.5f * scale, row.w - 30 * scale, true), color(0x08080C, a), false, 0,
                         true);
                    if (item.child != MenuBranch::None)
                    {
                        monitorNextIcon(d, row.x + row.w - 10 * scale, row.y + row.h * .55f, scale, a);
                    }
                }
            };
            if (m.selectionExtras)
            {
                window(1, false);
                return;
            }
            window(0, false);
            if (m.sub)
            {
                if (m.monitorSubWindow())
                {
                    window(1, false);
                }
                else if (m.monitorSelectorWindow())
                {
                    window(2, true);
                }
                else
                {
                    dropdown(boxes[1], 1);
                }
            }
            if (m.monitorPicker)
            {
                dropdown(m.monitorDropdown(W, H), 2);
            }
        }

        void studioMenu(IDirect3DDevice9* d, float W, float H, const Model& s, const Entry& entry)
        {
            if (s.ui.menu.open && !s.ui.menu.selectionExtras && !s.purchase.active())
                monitorSettings(d, W, H, s, entry);
            else if (!s.ui.cinematic.active && s.selectionPanelAlpha(Page::Extras) > .001f)
            {
                const auto& motion = s.selectionPanels[2];
                monitorSettings(d, W, H, s, entry, true, s.selectionPanelAlpha(Page::Extras),
                                motion.visible ? 0 : s.selectionPanelOffset(Page::Extras, H / 720.f));
            }
        }

        void keyboardPanel(IDirect3DDevice9* d, float W, float H, const Model& s)
        {
            if ((!s.searching && !s.plateOpen && !s.countryPicker.open) || !s.ui.keyboard.open)
            {
                return;
            }
            const float scale = H / 720.f;
            const auto first = s.ui.keyboard.box(W, H, 0), last = s.ui.keyboard.box(W, H, 39);
            rect(d, first.x - 7 * scale, first.y - 7 * scale, last.x + last.w - first.x + 14 * scale,
                 last.y + last.h - first.y + 14 * scale, color(0x080B0D, .97f));
            for (int i = 0; i < 40; ++i)
            {
                const auto b = s.ui.keyboard.box(W, H, i);
                rect(d, b.x, b.y, b.w, b.h, color(i == s.ui.keyboard.selected ? 0x867C50 : 0x303638, .95f));
                rect(d, b.x, b.y, b.w, scale, color(0x9EA5A2, .6f));
                const auto key = s.plateOpen && i == 38 ? std::string("SPAWN") : s.ui.keyboard.key(i);
                label(d, key, b.x + b.w * .5f, b.y + 5 * scale, fitted(key, 11 * scale, b.w - 6 * scale), 1, true);
            }
        }
