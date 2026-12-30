        static constexpr float prologueStroke = 1.5f;
        static constexpr uint32_t prologueOrange = 0xFFB340, prologueGlow = 0xFF941F;

        static float prologuePulse(double clock)
        {
            const float phase = float(std::fmod(clock, .75) / .75);
            return ease(phase < .5f ? phase * 2.f : (1.f - phase) * 2.f);
        }

        void prologueFrameBand(IDirect3DDevice9* d, Rect box, float radius, float inner, float outer, DWORD innerInk,
                               DWORD outerInk)
        {
            screen(d);
            d->SetTexture(0, nullptr);
            d->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_SELECTARG2);
            d->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG2);
            std::array<ScreenVertex, 106> strip{};
            size_t index = 0;
            const auto point = [&](int corner, float a, float expansion, DWORD ink)
            {
                const float rx = box.x + (corner == 0 || corner == 3 ? radius : box.w - radius);
                const float ry = box.y + (corner < 2 ? radius : box.h - radius);
                return ScreenVertex{
                    rx + (radius + expansion) * std::cos(a), ry + (radius + expansion) * std::sin(a), 0, 1, ink, 0, 0};
            };
            for (int corner = 0; corner < 4; ++corner)
            {
                for (int step = 0; step <= 12; ++step)
                {
                    const float a = -pi + corner * pi * .5f + step * pi / 24;
                    strip[index++] = point(corner, a, outer, outerInk);
                    strip[index++] = point(corner, a, inner, innerInk);
                }
            }
            strip[index++] = strip[0];
            strip[index++] = strip[1];
            d->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, UINT(index - 2), strip.data(), sizeof(ScreenVertex));
        }

        void prologuePaintChip(IDirect3DDevice9* d, Rect slot, const Paint& paint, bool selected, float alpha,
                               double clock, uint8_t paintMask)
        {
            const float pulse = selected ? prologuePulse(clock) : 0.f;
            const float radius = slot.w * (selected ? .525f : .43f);
            const float x = slot.x + slot.w * .5f, y = slot.y + slot.h * .5f;
            screen(d);
            d->SetTexture(0, nullptr);
            d->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_SELECTARG2);
            d->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG2);
            d->SetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
            d->SetRenderState(D3DRS_ZENABLE, FALSE);
            auto disc = [&](float cx, float cy, float rx, float ry, DWORD center, DWORD edge)
            {
                std::array<ScreenVertex, 42> vertices{};
                vertices[0] = {cx, cy, 0, 1, center, 0, 0};
                for (size_t i = 0; i <= 40; ++i)
                {
                    const float angle = float(i) * 2.f * pi / 40.f;
                    vertices[i + 1] = {cx + rx * std::cos(angle), cy + ry * std::sin(angle), 0, 1, edge, 0, 0};
                }
                d->DrawPrimitiveUP(D3DPT_TRIANGLEFAN, 40, vertices.data(), sizeof(ScreenVertex));
            };

            if (selected)
            {
                const DWORD glow = color(prologueGlow, alpha * .90f * pulse);
                const DWORD ring = color(prologueOrange, alpha * pulse);
                const auto haloBand = [&](float inner, float outer, DWORD innerInk, DWORD outerInk)
                {
                    std::array<ScreenVertex, 82> halo{};
                    for (size_t i = 0; i <= 40; ++i)
                    {
                        const float angle = float(i) * 2.f * pi / 40.f;
                        const float co = std::cos(angle), si = std::sin(angle);
                        halo[i * 2] = {x + outer * co, y + outer * si, 0, 1, outerInk, 0, 0};
                        halo[i * 2 + 1] = {x + inner * co, y + inner * si, 0, 1, innerInk, 0, 0};
                    }
                    d->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 80, halo.data(), sizeof(ScreenVertex));
                };
                haloBand(radius - 1.f, radius + 2.25f, color(0xFF941F, 0), glow);
                haloBand(radius + 2.25f, radius + 12.f, glow, color(0xFF941F, 0));
                std::array<ScreenVertex, 82> stroke{};
                for (size_t i = 0; i <= 40; ++i)
                {
                    const float angle = float(i) * 2.f * pi / 40.f;
                    const float co = std::cos(angle), si = std::sin(angle);
                    stroke[i * 2] = {x + (radius + 3.f) * co, y + (radius + 3.f) * si, 0, 1, ring, 0, 0};
                    stroke[i * 2 + 1] = {x + (radius + 3.f - prologueStroke) * co,
                                         y + (radius + 3.f - prologueStroke) * si,
                                         0,
                                         1,
                                         ring,
                                         0,
                                         0};
                }
                d->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 80, stroke.data(), sizeof(ScreenVertex));
            }

            std::array<unsigned, 4> slots{};
            unsigned count = 0;
            for (unsigned slot = 0; slot < slots.size(); ++slot)
            {
                if (paintMask & (1u << slot))
                {
                    slots[count++] = slot;
                }
            }
            if (!count)
            {
                slots[count++] = 0;
            }
            if (count == 1)
            {
                disc(x, y, radius * .84f, radius * .84f, color(paint.rgb[slots[0]], alpha),
                     color(paint.rgb[slots[0]], alpha, .38f));
            }
            else
            {
                for (unsigned segment = 0; segment < count; ++segment)
                {
                    constexpr unsigned steps = 24;
                    const uint32_t rgb = paint.rgb[slots[segment]];
                    std::array<ScreenVertex, steps + 2> wedge{};
                    wedge[0] = {x, y, 0, 1, color(rgb, alpha), 0, 0};
                    for (unsigned i = 0; i <= steps; ++i)
                    {
                        const float angle = -pi * .5f + (float(segment) + float(i) / steps) * 2.f * pi / count;
                        wedge[i + 1] = {x + radius * .84f * std::cos(angle),
                                        y + radius * .84f * std::sin(angle),
                                        0,
                                        1,
                                        color(rgb, alpha, .38f),
                                        0,
                                        0};
                    }
                    d->DrawPrimitiveUP(D3DPT_TRIANGLEFAN, steps, wedge.data(), sizeof(ScreenVertex));
                }
            }
            disc(x - radius * .24f, y - radius * .30f, radius * .47f, radius * .24f, color(0xFFFFFF, alpha * .68f),
                 color(0xFFFFFF, 0));
        }
