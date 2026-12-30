        void drawCountryPicker(IDirect3DDevice9* d, float W, float H, const Model& s)
        {
            const auto& p = s.countryPicker;
            if (!p.open)
                return;
            const float fade = std::clamp(float((s.clock - p.openedAt) / .08), 0.f, 1.f);
            uiFade = fade;
            d->SetPixelShader(nullptr);
            d->SetVertexShader(nullptr);
            d3dShopOverlay(d);
            d->SetRenderState(D3DRS_SCISSORTESTENABLE, FALSE);
            d->SetRenderState(D3DRS_STENCILENABLE, FALSE);
            const float scale = H / 720.f;
            auto box = p.panel(W, H);
            const auto items = p.matches();
            messageWindow(d, box, "Countries", scale, 1);
            auto field = messageRow(d, box, 0, "Search", "", scale, 1);
            const auto icon = monitorArrowPanel(field, scale);
            monitorBevel(d, icon, 1, scale, false, false, false);
            searchIcon(d, icon, scale, 1);
            const float size = fitted(p.query, 14.5f * scale, icon.x - field.x - 18 * scale, true);
            text(d, p.query, field.x + 9 * scale, field.y + 4 * scale, size, color(0x08080C), false, 0, true);
            if (p.editing && int(s.clock * 2) % 2 == 0)
                rect(d, field.x + 9 * scale + textWidth(p.query, size, true), field.y + 4 * scale, scale, 15 * scale,
                     color(0x08080C));
            const auto g = p.grid(W, H);
            rect(d, g.x, g.y, g.w, g.h, color(0xA5A5AB));
            for (int i = p.firstRow * CountryPicker::columns;
                 i < int(items.size()) && i < (p.firstRow + CountryPicker::visibleRows) * CountryPicker::columns; ++i)
            {
                const auto c = p.cell(W, H, i);
                const int id = items[size_t(i)];
                const float pop = p.editing ? 0.f : p.pop(s.clock, i);
                const float k = 1.f + .12f * pop;
                const float cx = c.x + c.w * .5f;
                const float ballY = c.y + 11 * scale + 22 * scale, labelY = c.y + 61 * scale;
                const float anchor = (ballY + labelY) * .5f;
                const float cy = anchor + (ballY - anchor) * k, ly = anchor + (labelY - anchor) * k;
                const float diameter = 44 * scale * k;
                if (flags)
                    rect(d, cx - diameter * .5f, cy - diameter * .5f, diameter, diameter, color(0xFFFFFF), flags,
                         float(id % 16) / 16, float(id / 16) / float((countryCount + 15) / 16), float(id % 16 + 1) / 16,
                         float(id / 16 + 1) / float((countryCount + 15) / 16));
                const std::string name = countryLabel(Country(id));
                text(d, name, cx, ly, fitted(name, 12.5f * scale * k, c.w - 10 * scale, true), color(0x111114), true, 0,
                     true);
            }
            if (items.empty())
                text(d, "No countries found", g.x + g.w * .5f, g.y + g.h * .45f, 15 * scale, color(0x111114), true, 0,
                     true);
            if (p.maxRow(items.size()) > 0)
            {
                const auto track = p.scrollTrack(W, H), thumb = p.scrollThumb(W, H, items.size());
                rect(d, track.x, track.y, track.w, track.h, color(0x8B8C92));
                monitorBevel(d, thumb, 1, scale, p.scrolling, false, false);
            }
            monitorButton(d, {box.x + box.w * .5f - 70 * scale, box.y + box.h - 34 * scale, 140 * scale, 22 * scale},
                          "Cancel", 1, scale, p.cancelHot, 1);
            if (p.confirm >= 0)
            {
                const float alpha = p.confirmMotion.reveal(s.clock);
                uiFade = alpha;
                rect(d, 0, 0, W, H, color(0, .48f * alpha));
                UIRect prompt{(W - 640 * scale) * .5f, (H - 182 * scale) * .5f + p.confirmMotion.offset(s.clock, H),
                              640 * scale, 182 * scale};
                messageWindow(d, prompt, "Countries", scale, 1);
                text(d, "Are you sure you would like to set this vehicle to this country?", W * .5f,
                     prompt.y + 49 * scale, 15 * scale, color(0x111114), true, 0, true);
                const std::string selected = countryLabel(Country(p.confirm));
                text(d, selected, W * .5f, prompt.y + 86 * scale, 17 * scale, color(0x111114), true, 0, true);
                for (int i = 0; i < 2; ++i)
                    monitorButton(d,
                                  {prompt.x + prompt.w * .5f + (i ? 12 : -192) * scale,
                                   prompt.y + prompt.h - 48 * scale, 180 * scale, 30 * scale},
                                  i ? "No" : "Yes", 1, scale, p.confirmChoice == i, 3, 18);
            }
            if (s.ui.keyboard.open)
                keyboardPanel(d, W, H, s);
            uiFade = 1.f;
        }

        void drawVehicleWarning(IDirect3DDevice9* d, float W, float H, const Model& s)
        {
            if (!s.vehicleWarningOpen)
                return;
            const float alpha = s.vehicleWarningMotion.reveal(s.clock), scale = std::min(H / 720.f, W / 960.f);
            const float offset = s.vehicleWarningMotion.offset(s.clock, H);
            UIRect box{W * .5f - 380 * scale, H * .5f - 225 * scale + offset, 760 * scale, 450 * scale};
            d->SetPixelShader(nullptr);
            d->SetVertexShader(nullptr);
            d3dShopOverlay(d);
            d->SetRenderState(D3DRS_SCISSORTESTENABLE, FALSE);
            d->SetRenderState(D3DRS_STENCILENABLE, FALSE);
            rect(d, 0, 0, W, H, color(0, .55f * alpha));
            uiFade = alpha;
            roundedRectangle(d, box.x + 3 * scale, box.y + 4 * scale, box.w, box.h, 12 * scale, color(0, .30f * alpha));
            roundedRectangle(d, box.x, box.y, box.w, box.h, 12 * scale, color(0x252527, alpha));
            rect(d, box.x, box.y + 48 * scale, box.w, 352 * scale, color(0xC5C5CA, alpha));
            if (!suppliedIcon(d, 4, {box.x + 20 * scale, box.y + 9 * scale, 29 * scale, 29 * scale}, alpha))
                text(d, "i", box.x + 31 * scale, box.y + 8 * scale, 25 * scale, color(0xD1D1D4), false, 0, true);
            text(d, "Vehicle Data Warning", box.x + 63 * scale, box.y + 11 * scale, 24 * scale, color(0xD1D1D4), false,
                 0, true);
            text(d, "Some registered vehicles need attention", box.x + 27 * scale, box.y + 67 * scale, 19 * scale,
                 color(0x151519), false, 0, true);
            text(d, "Check the listed vehicle files. Unsafe previews are skipped.", box.x + 27 * scale,
                 box.y + 97 * scale, 12 * scale, color(0x24242A), false, 0, true);
            rect(d, box.x + 24 * scale, box.y + 119 * scale, box.w - 48 * scale, scale, color(0x777780, .65f));
            std::vector<std::string> lines;
            for (auto remaining : s.vehicleWarnings)
            {
                while (!remaining.empty())
                {
                    size_t count = remaining.size();
                    while (count > 1 && textWidth(remaining.substr(0, count), 13 * scale, true) > box.w - 68 * scale)
                        --count;
                    if (count < remaining.size())
                    {
                        const auto space = remaining.rfind(' ', count);
                        if (space != std::string::npos && space > 0)
                            count = space;
                    }
                    lines.push_back(remaining.substr(0, count));
                    const auto next = remaining.find_first_not_of(' ', count);
                    remaining = next == std::string::npos ? "" : remaining.substr(next);
                }
            }
            const int visible = 13, maxFirst = std::max(0, int(lines.size()) - visible),
                      first = std::clamp(s.vehicleWarningScroll, 0, maxFirst);
            vehicleWarningMaxScroll = maxFirst;
            for (int i = 0; i < visible && first + i < int(lines.size()); ++i)
                text(d, lines[size_t(first + i)], box.x + 24 * scale, box.y + (133 + 18 * i) * scale, 13 * scale,
                     color(0x151519), false, 0, true);
            if (maxFirst > 0)
            {
                const float thumb = 234.f * visible / float(lines.size());
                rect(d, box.x + box.w - 19 * scale, box.y + 133 * scale, 5 * scale, 234 * scale, color(0x909098));
                rect(d, box.x + box.w - 19 * scale, box.y + (133 + (234 - thumb) * first / maxFirst) * scale, 5 * scale,
                     thumb * scale, color(0xE9AD37));
            }
            monitorButton(d, {W * .5f - 110 * scale, H * .5f + 186 * scale + offset, 220 * scale, 26 * scale}, "OK", 1,
                          scale, true, 2.5f, 16);
            if (s.pointerVisible && !s.ui.controllerUsed)
                cursor(d, s.pointerX * W, s.pointerY * H, H / 720.f * .85f, 1);
            uiFade = 1;
        }
