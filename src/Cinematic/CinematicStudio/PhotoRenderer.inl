        bool savePhoto(IDirect3DDevice9* d, const Model& s, const std::filesystem::path& folder,
                       std::filesystem::path& saved)
        {
            return saveStudioViewPhoto(d, target, s.photo, folder, saved);
        }

        void drawStudioViewPhoto(IDirect3DDevice9* d, float W, float H, const Model& s, bool cropOnly = false)
        {
#ifdef BODY_REVIEW
            const D3DTEXTURESTAGESTATETYPE types[]{D3DTSS_TEXCOORDINDEX, D3DTSS_TEXTURETRANSFORMFLAGS,
                                                   D3DTSS_COLORARG1,     D3DTSS_COLORARG2,
                                                   D3DTSS_ALPHAARG1,     D3DTSS_ALPHAARG2};
            for (size_t i = 0; i < 6; ++i)
                d->GetTextureStageState(0, types[i], &photoEntryStates[i]);
            d->GetTextureStageState(1, D3DTSS_COLOROP, &photoEntryStates[6]);
            d->GetTextureStageState(2, D3DTSS_COLOROP, &photoEntryStates[7]);
            d->GetRenderState(D3DRS_STENCILENABLE, &photoEntryStates[8]);
            d->GetRenderState(D3DRS_SCISSORTESTENABLE, &photoEntryStates[9]);
            d->GetRenderState(D3DRS_CLIPPLANEENABLE, &photoEntryStates[10]);
            d->GetRenderState(D3DRS_ZENABLE, &photoEntryStates[11]);
#endif
            d->SetPixelShader(nullptr);
            d->SetVertexShader(nullptr);
            d3dShopOverlay(d);
            d->SetRenderState(D3DRS_STENCILENABLE, FALSE);
            d->SetRenderState(D3DRS_SCISSORTESTENABLE, FALSE);
            d->SetRenderState(D3DRS_CLIPPLANEENABLE, 0);
            d->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
            d->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
            d->SetRenderState(D3DRS_SEPARATEALPHABLENDENABLE, FALSE);
            d->SetRenderState(D3DRS_COLORWRITEENABLE, 15);
            d->SetTextureStageState(0, D3DTSS_TEXCOORDINDEX, 0);
            d->SetTextureStageState(0, D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_DISABLE);
            d->SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
            d->SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_DIFFUSE);
            d->SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
            d->SetTextureStageState(0, D3DTSS_ALPHAARG2, D3DTA_DIFFUSE);
            for (DWORD stage : {1u, 2u})
            {
                d->SetTextureStageState(stage, D3DTSS_COLOROP, D3DTOP_DISABLE);
                d->SetTextureStageState(stage, D3DTSS_ALPHAOP, D3DTOP_DISABLE);
            }
            const auto& photo = s.photo;
            if (photo.requested)
            {
                return;
            }
            const auto crop = photo.crop(unsigned(W), unsigned(H));
            rect(d, 0, 0, W, float(crop.y), 0xFF000000);
            rect(d, 0, float(crop.y + crop.height), W, H - crop.y - crop.height, 0xFF000000);
            rect(d, 0, float(crop.y), float(crop.x), float(crop.height), 0xFF000000);
            rect(d, float(crop.x + crop.width), float(crop.y), W - crop.x - crop.width, float(crop.height), 0xFF000000);
            if (cropOnly || s.interfaceReveal <= 0)
            {
                return;
            }
            const float scale = StudioViewPhoto::uiScale(W, H);
            {
                const auto box = photo.panel(W, H);
                rect(d, box.x + 3 * scale, box.y + 3 * scale, box.w, box.h, color(0, .26f));
                rect(d, box.x, box.y, box.w, box.h, 0xFFB6B6BB);
                rect(d, box.x, box.y, box.w, 21 * scale, 0xFF17130A);
                text(d, "Photo Lab", box.x + box.w * .5f, box.y + 3 * scale,
                     fitted("Photo Lab", 13 * scale, box.w - 20 * scale, true), 0xFFD0D0D2, true, 0, true);
                const char* names[]{"Zoom", "FOV", "Roll", "Ratio", "Preset"};
                for (int row = 0; row < StudioViewPhoto::settingCount; ++row)
                {
                    const auto item = photo.choice(W, H, row);
                    const auto field = photo.field(W, H, row);
                    rect(d, item.x, item.y, item.w, item.h, row % 2 ? 0xFFACACB1 : 0xFFB4B4B9);
                    text(d, names[row], box.x + 12 * scale, item.y + 4 * scale,
                         fitted(names[row], 13.5f * scale, field.x - box.x - 22 * scale, true), 0xFF08080C, false, 0,
                         true);
                    monitorBevel(d, field, 1, scale, false, false, false);
                    for (const int direction : {-1, 1})
                    {
                        monitorStepArrow(d, photo.arrow(W, H, row, direction), scale,
                                         !photo.visuals && photo.row == row && photo.side == direction, direction);
                    }
                    char value[48]{};
                    if (row == 0)
                    {
                        std::snprintf(value, sizeof(value), "%.2fx", photo.zoom);
                    }
                    else if (row == 1)
                    {
                        std::snprintf(value, sizeof(value), "%.0f", photo.fov);
                    }
                    else if (row == 2)
                    {
                        std::snprintf(value, sizeof(value), "%+.0f", photo.roll);
                    }
                    else if (row == 3)
                    {
                        std::snprintf(value, sizeof(value), "%s", StudioViewPhoto::ratios[size_t(photo.ratio)]);
                    }
                    else
                    {
                        std::snprintf(value, sizeof(value), "%d%s", photo.preset + 1,
                                      photo.presets[size_t(photo.preset)].valid ? "" : " - Empty");
                    }
                    const auto left = photo.arrow(W, H, row, -1);
                    const auto right = photo.arrow(W, H, row, 1);
                    text(d, value, field.x + field.w * .5f, field.y + 3.4f * scale,
                         fitted(value, 13.5f * scale, right.x - left.x - left.w - 10 * scale, true), 0xFF08080C, true,
                         0, true);
                }
                for (int row : {StudioViewPhoto::saveRow, StudioViewPhoto::loadRow})
                {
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
                const auto box = photo.visualPanel(W, H);
                rect(d, box.x + 3 * scale, box.y + 3 * scale, box.w, box.h, color(0, .26f));
                rect(d, box.x, box.y, box.w, box.h, 0xFFB6B6BB);
                rect(d, box.x, box.y, box.w, 21 * scale, 0xFF17130A);
                text(d, "Visuals", box.x + box.w * .5f, box.y + 3 * scale,
                     fitted("Visuals", 13 * scale, box.w - 20 * scale, true), 0xFFD0D0D2, true, 0, true);
                for (int i = 0; i < photo.visualCount(); ++i)
                {
                    const auto b = photo.visualItem(W, H, i);
                    const auto f = photo.visualField(W, H, i);
                    rect(d, b.x, b.y, b.w, b.h, i % 2 ? 0xFFACACB1 : 0xFFB4B4B9);
                    text(d, s.photoVisualName(i), b.x + 10 * scale, b.y + 4 * scale, 13.5f * scale, 0xff111114, false,
                         0, true);
                    monitorBevel(d, f, 1, scale, false, false, false);
                    const auto left = photo.visualArrow(W, H, i, -1), right = photo.visualArrow(W, H, i, 1);
                    const float edge = left.w;
                    monitorStepArrow(d, left, scale, photo.visuals && photo.row == i && photo.side < 0, -1);
                    monitorStepArrow(d, right, scale, photo.visuals && photo.row == i && photo.side > 0, 1);
                    const auto value = s.photoVisualValue(i);
                    text(d, value, f.x + f.w * .5f, f.y + 3 * scale, fitted(value, 13 * scale, f.w - 2 * edge, true),
                         0xff151519, true, 0, true);
                }
            }
            // keep the same footer and reveal as browsing; short pages leave the type at its normal size
            const bool statusVisible = !photo.status.empty() && s.clock < photo.statusUntil;
            const float px = s.pointerX * W, py = s.pointerY * H;
            const bool hover = s.pointerVisible && !s.ui.controllerUsed && photo.row >= 0 &&
                               (photo.visuals ? photo.row < photo.visualCount() &&
                                                    photo.visualItem(W, H, photo.row).contains(px, py)
                                              : photo.row < StudioViewPhoto::rowCount &&
                                                    photo.choice(W, H, photo.row).contains(px, py));
            const char* hint = hover || s.clock < photo.settingHelpUntil ? photo.settingHelp() : "";
            const auto message = statusVisible ? photo.status : *hint ? std::string(hint) : photo.help(s.clock, s.ui.controllerUsed);
            rect(d, 0, H * .907f + footerDrop, W, H * .093f, 0xFF000000);
            drawFooterText(d, W, H, message, statusVisible || *hint, s.clock);
            if (s.pointerVisible && !s.ui.controllerUsed)
            {
                cursor(d, s.pointerX * W, s.pointerY * H, scale * .85f, 1);
            }
        }
