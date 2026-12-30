        void selectorButton(IDirect3DDevice9* d, UIRect arrow, float scale, bool selected, bool opensWindow, float alpha)
        {
#ifndef GT4_ICON_EXPORT
            const char* asset=opensWindow?(selected?"selector-window-highlight":"selector-window-normal"):
                                         (selected?"selector-down-highlight":"selector-down-normal");
            if(buttonBackdrop(d,asset,arrow,alpha,false)) return;
#endif
            const float edge=std::max(.6f,scale);
            const auto& ramp = selected ? monitorOrange : monitorArrowGray;
            for (size_t i = 0; i < ramp.size(); ++i) {
                rect(d,
                     arrow.x,
                     arrow.y + arrow.h * i / ramp.size(),
                     arrow.w,
                     arrow.h / ramp.size() + .1f,
                     color(ramp[i], alpha));
            }
            rect(d, arrow.x, arrow.y, edge * .65f, arrow.h, color(selected ? 0xFFD18A : 0xF2F4F9, alpha));
            const float xx = arrow.x + arrow.w * .5f, yy = arrow.y + arrow.h * .51f;
            if (opensWindow) {
                for (int i = 0; i < 3; ++i) {
                    const float height = (i == 1 ? 6.f : 10.f) * scale;
                    rect(d,
                         xx + (i - 1) * 5 * scale - 1.5f * scale,
                         yy + 5 * scale - height,
                         3 * scale,
                         height,
                         color(0x111214, alpha));
                }
                return;
            }
            screen(d);
            d->SetTexture(0, nullptr);
            const ScreenVertex triangle[] = {{xx - 4.5f * scale, yy - 2.5f * scale, 0, 1, color(0x111214, alpha), 0, 0},
                                             {xx + 4.5f * scale, yy - 2.5f * scale, 0, 1, color(0x111214, alpha), 0, 0},
                                             {xx, yy + 3.4f * scale, 0, 1, color(0x111214, alpha), 0, 0}};
            d->DrawPrimitiveUP(D3DPT_TRIANGLELIST, 1, triangle, sizeof(ScreenVertex));
            ++drawCalls;
        }

        void monitorBevel(IDirect3DDevice9* d,
                          UIRect r,
                          float alpha,
                          float scale,
                          bool selected,
                          bool opensWindow = false,
                          bool drawArrow = true)
        {
            rect(d, r.x, r.y, r.w, r.h, color(0x696A72, alpha));
            const float edge = std::max(.6f, scale), height = r.h - 2 * edge;
            for (size_t i = 0; i < monitorFieldGray.size(); ++i) {
                rect(d,
                     r.x + edge,
                     r.y + edge + height * i / monitorFieldGray.size(),
                     r.w - 2 * edge,
                     height / monitorFieldGray.size() + .1f,
                     color(monitorFieldGray[i], alpha));
            }
            rect(d, r.x + edge, r.y + edge, edge, height, color(0xECEEF5, alpha));
            rect(d, r.x + edge, r.y + r.h - edge, r.w - 2 * edge, edge, color(0x9697A0, alpha));
            if (!drawArrow) {
                return;
            }
            selectorButton(d,monitorArrowPanel(r,scale),scale,selected,opensWindow,alpha);
        }

        void monitorButton(IDirect3DDevice9* d,
                           UIRect r,
                           const std::string& caption,
                           float alpha,
                           float scale,
                           bool selected,
                           float captionShift = 0,
                           float captionSize = 12)
        {
            bool edited=false;
#ifndef GT4_ICON_EXPORT
            edited=buttonBackdrop(d,selected?"shared-highlight":"shared-normal",r,alpha);
#endif
            if(!edited) {
            const auto key = std::make_pair(int(std::lround(r.w / r.h * 64)), selected);
            auto found = monitorButtons.find(key);
            if (found == monitorButtons.end()) {
                const auto image = monitorButtonImage(r.w / r.h, selected);
                IDirect3DTexture9* texture = nullptr;
                if (SUCCEEDED(d->CreateTexture(UINT(image.width),
                                               UINT(image.height),
                                               1,
                                               0,
                                               D3DFMT_A8R8G8B8,
                                               D3DPOOL_MANAGED,
                                               &texture,
                                               nullptr))) {
                    D3DLOCKED_RECT lock{};
                    if (SUCCEEDED(texture->LockRect(0, &lock, nullptr, 0))) {
                        for (int y = 0; y < image.height; ++y) {
                            std::memcpy(static_cast<uint8_t*>(lock.pBits) + y * lock.Pitch,
                                        image.pixels.data() + y * image.width,
                                        size_t(image.width) * 4);
                        }
                        texture->UnlockRect(0);
                        if (monitorButtons.size() >= 16) {
                            monitorButtons.begin()->second->Release();
                            monitorButtons.erase(monitorButtons.begin());
                        }
                        found = monitorButtons.emplace(key, texture).first;
                    } else {
                        texture->Release();
                    }
                }
            }
            if (found != monitorButtons.end()) {
                screen(d);
                d->SetTexture(0, found->second);
                d->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_MODULATE);
                d->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_MODULATE);
                const float bottom = r.y + r.h * 72 / 64;
                const DWORD tint = color(0xFFFFFF, alpha);
                const ScreenVertex v[] = {{r.x - .5f, r.y - .5f, 0, 1, tint, 0, 0},
                                          {r.x + r.w - .5f, r.y - .5f, 0, 1, tint, 1, 0},
                                          {r.x - .5f, bottom - .5f, 0, 1, tint, 0, 1},
                                          {r.x + r.w - .5f, bottom - .5f, 0, 1, tint, 1, 1}};
                d->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, v, sizeof(ScreenVertex));
                ++drawCalls;
            }
            }
            text(d,
                 caption,
                 r.x + r.w * .5f,
                 r.y + (2.f + captionShift) * scale,
                 fitted(caption, captionSize * scale, r.w - 18 * scale),
                 color(0x101013, alpha),
                 true,
                 0,
                 true);
        }

        void monitorNextIcon(IDirect3DDevice9* d, float x, float y, float scale, float alpha)
        {
#ifndef GT4_ICON_EXPORT
            const float extent=16.f/3.f*scale;
            if(pngIcon(d,L"arrow-right.png",{x-extent,y-extent,2*extent,2*extent},alpha,0x111115)) return;
#endif
            screen(d);
            d->SetTexture(0, nullptr);
            d->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_SELECTARG2);
            d->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG2);
            auto v = [&](float a, float b) {
                return ScreenVertex{x + a * scale, y + b * scale, 0, 1, color(0x111115, alpha), 0, 0};
            };
            const ScreenVertex p[] = {v(-2.5f, -4.5f), v(2.5f, 0), v(-2.5f, 4.5f)};
            d->DrawPrimitiveUP(D3DPT_TRIANGLELIST, 1, p, sizeof(ScreenVertex));
            ++drawCalls;
        }

        void monitorStepArrow(IDirect3DDevice9* d, UIRect box, float scale, bool selected, int direction, float alpha=1)
        {
#ifndef GT4_ICON_EXPORT
            const char* asset=direction<0?(selected?"step-left-highlight":"step-left-normal"):
                                         (selected?"step-right-highlight":"step-right-normal");
            if(buttonBackdrop(d,asset,box,alpha,false))return;
#endif
            const auto& ramp = selected ? monitorOrange : monitorArrowGray;
            for (size_t band = 0; band < ramp.size(); ++band) {
                rect(d,
                     box.x,
                     box.y + box.h * band / ramp.size(),
                     box.w,
                     box.h / ramp.size() + .1f,
                     color(ramp[band], alpha));
            }
            rect(d, box.x, box.y, scale * .65f, box.h, color(selected ? 0xFFD18A : 0xF2F4F9,alpha));
            const float x = box.x + box.w * .5f, y = box.y + box.h * .5f;
#ifndef GT4_ICON_EXPORT
            const float extent=16.f/3.f*scale;
            if(pngIcon(d,direction<0?L"arrow-left.png":L"arrow-right.png",
                       {x-extent,y-extent,2*extent,2*extent},alpha,0x111214)) return;
#endif
            screen(d);
            d->SetTexture(0, nullptr);
            const float left = direction < 0 ? 2.5f : -2.5f;
            const float right = -left;
            const DWORD ink = color(0x111214,alpha);
            const ScreenVertex triangle[]{{x + left * scale, y - 4.5f * scale, 0, 1, ink, 0, 0},
                                          {x + right * scale, y, 0, 1, ink, 0, 0},
                                          {x + left * scale, y + 4.5f * scale, 0, 1, ink, 0, 0}};
            d->DrawPrimitiveUP(D3DPT_TRIANGLELIST, 1, triangle, sizeof(ScreenVertex));
            ++drawCalls;
        }
