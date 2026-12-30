        V3 cinematicPoint(const Mesh& m, const CinematicVehicleState& state, int component, CinematicPoint p) const
        {
            p = cinematicPartTransform(m.cinematic, &state, component).point(p);
            const float co = std::cos(lastCarAngle), si = std::sin(lastCarAngle);
            const V3 center{(m.low.x + m.high.x) * .5f, (m.low.y + m.high.y) * .5f, m.low.z};
            const V3 v = (V3{p.x, p.y, p.z} - center) * lastCarSize;
            return {v.x * co - v.y * si, v.x * si + v.y * co, v.z};
        }

        CinematicHotspotList hotspots(const Mesh& m, const CinematicVehicleState& state) const
        {
            CinematicHotspotList result;
            if (m.serial != lastCarSerial)
            {
                return result;
            }
            const float scale = lastCarCamera.h / 720.f, co = std::cos(lastCarAngle), si = std::sin(lastCarAngle);
            for (size_t i = 0; i < cinematicComponentCount; ++i)
            {
                if ((i >= 6 && !state.canSteer(int(i))) || !m.cinematic.supported(int(i)))
                {
                    continue;
                }
                const auto& p = m.cinematic.parts[i];
                const auto n = cinematicPartTransform(m.cinematic, &state, int(i)).vector(p.outward);
                const V3 outward{n.x * co - n.y * si, n.x * si + n.y * co, n.z};
                const auto anchor = cinematicPoint(m, state, int(i), p.anchor + p.outward * .025f);
                if (dot(outward, lastCarCamera.eye - anchor) <= .01f)
                {
                    continue;
                }
                float x = 0, y = 0, z = 0, r = 0;
                if (!lastCarCamera.project(anchor, x, y, z, r) || x < 8 * scale || x > lastCarCamera.w - 8 * scale ||
                    y < 8 * scale || y > lastCarCamera.h - 8 * scale)
                {
                    continue;
                }
                result.items[result.count++] = {int(i), x, y, 4.3f * scale};
            }
            return result;
        }

        int hitHotspot(const Mesh& m, const CinematicVehicleState& state, float x, float y) const
        {
            const auto projected = hotspots(m, state);
            const float scale = lastCarCamera.h / 720.f;
            for (size_t i = 0; i < projected.count; ++i)
            {
                const auto& h = projected.items[i];
                if (std::hypot(x - h.x, y - h.y) > h.radius + 5 * scale)
                {
                    continue;
                }
                const auto& p = m.cinematic.parts[size_t(h.component)];
                const V3 end = cinematicPoint(m, state, h.component, p.anchor + p.outward * .025f),
                         ray = end - lastCarCamera.eye;
                bool hidden = false;
                for (const auto& b : m.batches)
                {
                    if (b.component == h.component || b.alpha < .98f)
                    {
                        continue;
                    }
                    for (size_t j = 0; j + 2 < b.vertices.size(); j += 3)
                    {
                        auto point = [&](size_t k)
                        {
                            const auto& v = b.vertices[j + k].p;
                            return cinematicPoint(m, state, b.component, {v.x, v.y, v.z});
                        };
                        const V3 a = point(0), edge1 = point(1) - a, edge2 = point(2) - a, q = cross(ray, edge2);
                        const float det = dot(edge1, q);
                        if (std::abs(det) < 1.e-7f)
                        {
                            continue;
                        }
                        const V3 t = lastCarCamera.eye - a;
                        const float u = dot(t, q) / det;
                        if (u < 0 || u > 1)
                        {
                            continue;
                        }
                        const V3 v = cross(t, edge1);
                        const float w = dot(ray, v) / det;
                        if (w < 0 || u + w > 1)
                        {
                            continue;
                        }
                        const float distance = dot(edge2, v) / det;
                        if (distance > .001f && distance < .985f)
                        {
                            hidden = true;
                            break;
                        }
                    }
                    if (hidden)
                    {
                        break;
                    }
                }
                if (!hidden)
                {
                    return h.component;
                }
            }
            return -1;
        }

        void drawHotspots(IDirect3DDevice9* d, const Mesh& m, const CinematicVehicleState& state, float alpha = 1)
        {
            if (!d || alpha <= 0)
            {
                return;
            }
            const auto projected = hotspots(m, state);
            screen(d);
            d->SetTexture(0, nullptr);
            d->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_SELECTARG2);
            d->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG2);
            d->SetRenderState(D3DRS_ZENABLE, FALSE);
            d->SetRenderState(D3DRS_ZWRITEENABLE, FALSE);
            d->SetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
            auto circle = [&](float x, float y, float radius, DWORD fill)
            {
#ifndef GT4_ICON_EXPORT
                if (pngIcon(d, L"hotspot-disc.png",
                            {x - 1.6f * radius, y - 1.6f * radius, 3.2f * radius, 3.2f * radius},
                            float(fill >> 24) / 255.f, fill & 0xffffff))
                    return;
#endif
                std::array<ScreenVertex, 26> points{};
                points[0] = {x, y, 0, 1, fill, 0, 0};
                for (size_t j = 0; j <= 24; ++j)
                {
                    const float a = float(j) * 2 * pi / 24;
                    points[j + 1] = {x + std::cos(a) * radius, y + std::sin(a) * radius, 0, 1, fill, 0, 0};
                }
                d->DrawPrimitiveUP(D3DPT_TRIANGLEFAN, 24, points.data(), sizeof(ScreenVertex));
                ++drawCalls;
            };
            for (size_t i = 0; i < projected.count; ++i)
            {
                const auto& h = projected.items[i];
                circle(h.x, h.y + h.radius * .20f, h.radius * 1.35f, color(0x36383A, alpha * .55f));
                circle(h.x, h.y, h.radius * (h.component == state.focus ? 1.30f : 1.f),
                       color(h.component == state.focus ? 0xFFE1A0 : 0xFFFFFF, alpha));
            }
        }
