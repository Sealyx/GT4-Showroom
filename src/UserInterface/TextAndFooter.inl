        void text(IDirect3DDevice9* d,
                  const std::string& source,
                  float x,
                  float y,
                  float height,
                  DWORD col,
                  bool center,
                  float skew,
                  const TextStyle& style,
                  float rotation = 0,
                  float clipLeft = -1.e20f,
                  float clipRight = 1.e20f)
        {
            const auto& s = localized(source);
            if (needsUnicode(s)) {
                const auto* image = unicodeText.get(d, s);
                if (!image) {
                    return;
                }
                screen(d);
                const float scale = height / image->em;
                const float advance = image->advance * scale;
                const float left = center ? x - advance * .5f : x;
                const float right = left + image->width * scale;
                const float bottom = y + image->height * scale;
                const float pivotX = left + advance * .5f, pivotY = y + height * .5f;
                ScreenVertex quad[]{{left + skew, y, 0, 1, col, 0, 0},
                                    {right + skew, y, 0, 1, col, 1, 0},
                                    {left, bottom, 0, 1, col, 0, 1},
                                    {right, bottom, 0, 1, col, 1, 1}};
                if (rotation) {
                    const float sine = std::sin(rotation), cosine = std::cos(rotation);
                    for (auto& vertex : quad) {
                        const float dx = vertex.x - pivotX, dy = vertex.y - pivotY;
                        vertex.x = pivotX + dx * cosine - dy * sine;
                        vertex.y = pivotY + dx * sine + dy * cosine;
                    }
                } else {
                    const float a = std::clamp(clipLeft, left, right), b = std::clamp(clipRight, left, right);
                    quad[0].x = quad[2].x = a;
                    quad[1].x = quad[3].x = b;
                    quad[0].u = quad[2].u = (a - left) / (right - left);
                    quad[1].u = quad[3].u = (b - left) / (right - left);
                }
                d->SetTexture(0, image->texture);
                d->SetSamplerState(0, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
                d->SetSamplerState(0, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
                d->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_MODULATE);
                d->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_MODULATE);
                d->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, quad, sizeof(ScreenVertex));
                ++drawCalls;
                return;
            }
            auto* atlas = style.texture;
            const auto& advances = style.advances;
            if (!atlas) {
                return;
            }
            screen(d);
            std::vector<ScreenVertex> glyphs;
            glyphs.reserve(s.size() * 6);
            const float cell = style.cell;
            const float gutter = style.gutter;
            const float sy = height / style.em;
            const float sx = sy * style.widthScale;
            float length = 0;
            for (unsigned char c : s) {
                length += (c >= 32 && c < 128 ? advances[c - 32] : advances['?' - 32]) * sx;
            }
            const float pivotX = center ? x : x + length * .5f;
            const float pivotY = y + height * .5f;
            if (center) {
                x -= length * .5f;
            }
            d->SetTexture(0, atlas);
            d->SetSamplerState(0, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
            d->SetSamplerState(0, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
            d->SetSamplerState(0, D3DSAMP_MIPFILTER, D3DTEXF_LINEAR);
            d->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_MODULATE);
            d->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_MODULATE);
            for (unsigned char ch : s) {
                const int i = ch >= 32 && ch < 128 ? ch - 32 : '?' - 32;
                const float u = float(i % 16) / 16, v = float(i / 16) / 6;
                ScreenVertex q[] = {{x - gutter * sx + skew - .5f, y - gutter * sy - .5f, 0, 1, col, u, v},
                                    {x + (advances[i] + gutter + 1) * sx + skew - .5f,
                                     y - gutter * sy - .5f,
                                     0,
                                     1,
                                     col,
                                     u + (advances[i] + 2 * gutter + 1) / (16 * cell),
                                     v},
                                    {x + (advances[i] + gutter + 1) * sx - .5f,
                                     y + (cell - gutter) * sy - .5f,
                                     0,
                                     1,
                                     col,
                                     u + (advances[i] + 2 * gutter + 1) / (16 * cell),
                                     v + 1.f / 6},
                                    {x - gutter * sx - .5f, y + (cell - gutter) * sy - .5f,
                                     0, 1, col, u, v + 1.f / 6}};
                if (rotation) {
                    const float sine = std::sin(rotation), cosine = std::cos(rotation);
                    for (auto& vertex : q) {
                        const float dx = vertex.x - pivotX, dy = vertex.y - pivotY;
                        vertex.x = pivotX + dx * cosine - dy * sine;
                        vertex.y = pivotY + dx * sine + dy * cosine;
                    }
                }
                if (!rotation && (q[1].x <= clipLeft || q[0].x >= clipRight)) {
                    x += advances[i] * sx;
                    continue;
                }
                if (!rotation && (q[0].x < clipLeft || q[1].x > clipRight)) {
                    const float left = q[0].x;
                    const float span = q[1].x - left;
                    const float leftU = q[0].u, spanU = q[1].u - leftU;
                    const float a = std::clamp(clipLeft, left, q[1].x);
                    const float b = std::clamp(clipRight, left, q[1].x);
                    q[0].x = q[3].x = a;
                    q[1].x = q[2].x = b;
                    q[0].u = q[3].u = leftU + spanU * (a - left) / span;
                    q[1].u = q[2].u = leftU + spanU * (b - left) / span;
                }
                glyphs.insert(glyphs.end(), {q[0], q[1], q[2], q[0], q[2], q[3]});
                x += advances[i] * sx;
            }
            if (!glyphs.empty()) {
                d->DrawPrimitiveUP(D3DPT_TRIANGLELIST, UINT(glyphs.size() / 3), glyphs.data(), sizeof(ScreenVertex));
                ++drawCalls;
            }
        }

        void text(IDirect3DDevice9* d,
                  const std::string& s,
                  float x,
                  float y,
                  float height,
                  DWORD col,
                  bool center = false,
                  float skew = 0,
                  bool prize = false)
        {
            text(d, s, x, y, height, col, center, skew, textStyle(prize));
        }

        void label(IDirect3DDevice9* d,
                   const std::string& s,
                   float x,
                   float y,
                   float h,
                   float alpha,
                   bool center,
                   float skew,
                   const TextStyle& style)
        {
            if(prologueLabels){
                const bool softSerif=style.texture==shopSerifFont;
                const float strength=softSerif?.45f:1.f;
                const float r=std::max(1.5f,h*.045f)*(softSerif?.6f:1.f);
                for(int ring=0;ring<2;++ring)for(int i=0;i<8;++i){const float angle=i*.785398163f;const float radius=r*(ring?1.8f:1.f);text(d,s,x+std::cos(angle)*radius+r*.6f,y+std::sin(angle)*radius+r*.9f,h,color(0,alpha*strength*(ring?.22f:.48f)),center,skew,style);}
                text(d,s,x+r*1.6f,y+r*1.8f,h,color(0,alpha*strength*.9f),center,skew,style);
            }
            text(d, s, x + 1.5f, y + 2, h, color(0x000000, alpha * .9f), center, skew, style);
            text(d, s, x, y, h, color(prologueLabels?0xFFFFFF:0xD6D9D9, alpha), center, skew, style);
        }

        void label(IDirect3DDevice9* d,
                   const std::string& s,
                   float x,
                   float y,
                   float h,
                   float alpha = 1,
                   bool center = false,
                   float skew = 0,
                   bool prize = false)
        {
            label(d, s, x, y, h, alpha, center, skew, textStyle(prize));
        }

        float footerReveal(const std::string& message, double now)
        {
            if (message != footerText || footerBegan < 0. || now < footerBegan) {
                footerText = message;
                footerBegan = now;
            }
            return ease(float((now - footerBegan) / .16));
        }

        // clip the footer itself, so long help never borrows the vehicle counter's space
        void drawFooterText(IDirect3DDevice9* device, float width, float height, std::string message,
                            bool description, double now, bool reserveCount = false, bool fullStop = true,
                            float verticalOffset = 0)
        {
            if (description && fullStop) {
                message = footerSentence(std::move(message));
            }
            const float scale = height / 720.f;
            const FooterLayout layout(height);
            const float size = (description ? 16.f : 18.f) * scale;
            const float left = width * (reserveCount ? .12f : .04f);
            const float right = width * (reserveCount ? .88f : .96f);
            const float markerWidth = description ? 19.f * scale : 0.f;
            std::vector<float> markers;
            std::string spaced;
            const float space = std::max(1.f, textWidth(" ", size, description));
            for (size_t begin = 0; begin < message.size();) {
                const size_t separator = message.find('\x1f', begin);
                auto run = message.substr(begin, separator == std::string::npos ? separator : separator - begin);
                if (separator != std::string::npos) {
                    while (!run.empty() && run.back() == ' ') {
                        run.pop_back();
                    }
                }
                spaced += run;
                if (separator == std::string::npos) {
                    break;
                }
                spaced.append(size_t(std::ceil(12 * scale / space)), ' ');
                markers.push_back(textWidth(spaced, size, description));
                spaced.append(size_t(std::ceil(19 * scale / space)), ' ');
                begin = message.find_first_not_of(' ', separator + 1);
                if (begin == std::string::npos) {
                    break;
                }
            }
            message = std::move(spaced);
            const float content = textWidth(message, size, description) + markerWidth;
            const float reveal = footerReveal(message, now);
            const double scrollTime = !description && content > right - left
                                          ? std::min(now - footerBegan,
                                              footerControlDuration(content, right - left, scale) - 5.)
                                          : now - footerBegan;
            const float offset = footerMarquee(content, right - left, scrollTime, scale);
            const float center = width * .5f;
            const float start = content <= right - left ? center - content * .5f : left - offset;
            const float baseline = layout.countY + layout.countHeight * footerMainAscent;
            const float ascent = description ? footerDescriptionAscent : footerMainAscent;
            const float y = footerDrop + baseline - size * ascent + (1 - reveal) * 9 * scale + verticalOffset * scale;
            if (description) {
                const float x0 = std::max(left, start), x1 = std::min(right, start + 6 * scale);
                if (x1 > x0) {
                    rect(device, x0, y + size * .36f, x1 - x0, 6 * scale, color(0xFFFFFF, reveal));
                }
            }
            for (float offset : markers) {
                const float x0 = std::max(left, start + markerWidth + offset);
                const float x1 = std::min(right, start + markerWidth + offset + 6 * scale);
                if (x1 > x0) {
                    rect(device, x0, y + size * .36f, x1 - x0, 6 * scale, color(0xFFFFFF, reveal));
                }
            }
            text(device, message, start + markerWidth, y, size, color(0xFFFFFF, reveal),
                 false, 0, textStyle(description), 0, left, right);
        }

        std::string contextualHelp(const Model& model, float width, float height, const Entry* entry = nullptr) const
        {
            if (model.ui.menu.open) {
                return model.ui.menu.help();
            }
            if (!entry || model.ui.cinematic.active || !model.pointerVisible || model.ui.controllerUsed) {
                return {};
            }
            const float x = model.pointerX * width, y = model.pointerY * height, scale = height / 720.f;
            if (UIRect{46 * scale, 33 * scale, 34 * scale, 28 * scale}.contains(x, y)) {
                return "Filter the vehicle list by its assigned country";
            }
            const float classWidth = textWidth(entry->category, 26 * scale);
            if (UIRect{104 * scale, 19 * scale, classWidth, 34 * scale}.contains(x, y)) {
                return "Vehicles are grouped into classes according to their type and role";
            }
            return {};
        }

        void cursor(IDirect3DDevice9* d, float x, float y, float scale, float alpha)
        {
#ifdef BODY_REVIEW
            ++pointerDraws;
#endif
#ifndef GT4_ICON_EXPORT
            if(pngCursor(d,x,y,scale,alpha)) return;
#endif
            screen(d);
            d->SetTexture(0, nullptr);
            d->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_SELECTARG2);
            d->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG2);
            auto vertex = [&](ArrowPoint p, uint32_t rgb, float opacity, float offset = 0.f) {
                #ifdef GT4_ICON_EXPORT
                const float angle=0.f;
#else
                const float angle = std::clamp(cursorFeedback, 0.f, 1.f) * pi / 6;
#endif
                p = {p.x * std::cos(angle) - p.y * std::sin(angle),
                     p.x * std::sin(angle) + p.y * std::cos(angle)};
                return ScreenVertex{
                    x + p.x * scale + offset, y + p.y * scale + offset, 0, 1, color(rgb, alpha * opacity), 0, 0};
            };
            const int indices[] = {0, 1, 2, 0, 2, 3};
            for (int layer = 0; layer < 2; ++layer) {
#ifdef GT4_ICON_EXPORT
                if(layer==0) continue;
#endif
                ScreenVertex v[6]{};
                for (int i = 0; i < 6; ++i) {
                    v[i] = vertex(cursorOutline[size_t(indices[i])],
                                  layer ? studioViewBlend(0x9C740E, 0x303438, cursorFeedback) : 0x080A07,
                                  layer ? 1.f : .35f,
                                  layer ? 0 : 1.4f * scale);
                }
                d->DrawPrimitiveUP(D3DPT_TRIANGLELIST, 2, v, sizeof(ScreenVertex));
                ++drawCalls;
            }
            const uint32_t gold[] = {0xF6CE42, 0xA77B0C, 0xB88B11, 0xFFE25B, 0xE4AF12, 0xF8CB27};
            ScreenVertex faces[6]{};
            for (int i = 0; i < 6; ++i) {
                constexpr uint32_t monochrome[]{0xFAFAFA, 0x888888, 0xA0A0A0, 0xFFFFFF, 0xCFCFCF, 0xE8E8E8};
                faces[i] = vertex(cursorInset[size_t(indices[i])], studioViewBlend(gold[i], monochrome[i], cursorFeedback), 1);
            }
            d->DrawPrimitiveUP(D3DPT_TRIANGLELIST, 2, faces, sizeof(ScreenVertex));
            ++drawCalls;
            auto stroke = [&](ArrowPoint a, ArrowPoint b, float width, uint32_t rgb) {
                const float dx = b.x - a.x, dy = b.y - a.y, length = std::sqrt(dx * dx + dy * dy);
                if (length < .001f) {
                    return;
                }
                const ArrowPoint n{-dy / length * width * .5f, dx / length * width * .5f};
                const ArrowPoint q[] = {
                    {a.x + n.x, a.y + n.y}, {b.x + n.x, b.y + n.y}, {b.x - n.x, b.y - n.y}, {a.x - n.x, a.y - n.y}};
                const ScreenVertex v[] = {vertex(q[0], rgb, 1),
                                          vertex(q[1], rgb, 1),
                                          vertex(q[2], rgb, 1),
                                          vertex(q[0], rgb, 1),
                                          vertex(q[2], rgb, 1),
                                          vertex(q[3], rgb, 1)};
                d->DrawPrimitiveUP(D3DPT_TRIANGLELIST, 2, v, sizeof(ScreenVertex));
                ++drawCalls;
            };
            stroke(cursorInset[0], cursorInset[1], .65f, studioViewBlend(0xDEB837, 0xDADADA, cursorFeedback));
            stroke(cursorInset[0], cursorInset[3], .85f, studioViewBlend(0xA57308, 0x808080, cursorFeedback));
        }

        void drawSelectionChip(IDirect3DDevice9* d, Rect b, float scale, float opacity, bool selected,
                               const Paint* paint, unsigned slots, const Livery* livery)
        {
            rect(d, b.x + 3 * scale, b.y + 5 * scale, b.w, b.h, color(0, .58f * opacity));
            if (selected) {
                rect(d, b.x - scale, b.y - scale, b.w + 2 * scale, b.h + 2 * scale, color(0xE6DD9F, opacity));
            }
            if (paint) {
                for (unsigned slot = 0; slot < slots; ++slot) {
                    const float height = b.h / slots;
                    rect(d, b.x, b.y + height * slot, b.w, height, color(paint->rgb[slot], opacity));
                }
            } else {
                rect(d, b.x, b.y, b.w, b.h, color(0x353C3E, opacity));
                auto* texture = static_cast<IDirect3DTexture9*>(livery->texture.get());
                D3DSURFACE_DESC desc{};
                if (texture && SUCCEEDED(texture->GetLevelDesc(0, &desc)) && desc.Width && desc.Height) {
                    const float fit = 1.65f * std::max(b.w / desc.Width, b.h / desc.Height);
                    const float du = b.w / (fit * desc.Width), dv = b.h / (fit * desc.Height);
                    const float u = std::clamp(livery->focusU - du * .5f, 0.f, 1.f - du);
                    const float v = std::clamp(livery->focusV - dv * .5f, 0.f, 1.f - dv);
                    rect(d, b.x, b.y, b.w, b.h, color(0xFFFFFF, opacity), texture, u, v, u + du, v + dv);
                } else if (livery->index >= 0) {
                    label(d, "...", b.x + b.w * .5f, b.y + b.h * .45f,
                          std::min(8.f * scale, b.w / 3.7f), opacity, true);
                }
            }
            screen(d);
            d->SetTexture(0, nullptr);
            d->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_SELECTARG2);
            d->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG2);
            const float left = b.x - .5f, right = left + b.w, top = b.y - .5f;
            const auto band = [&](float y0, float y1, float y2, float y3, DWORD upper, DWORD lower) {
                ScreenVertex strip[] = {{left,top+b.h*y0,0,1,upper,0,0},{right,top+b.h*y1,0,1,upper,0,0},
                                        {left,top+b.h*y2,0,1,lower,0,0},{right,top+b.h*y3,0,1,lower,0,0}};
                d->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, strip, sizeof(ScreenVertex));
            };
            band(0, 0, .33f, .25f, color(0xFFFFFF, .035f * opacity), color(0xFFFFFF, .16f * opacity));
            band(.78f, .78f, 1, 1, color(0, 0), color(0, .085f * opacity));
        }
