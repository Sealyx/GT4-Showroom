#ifdef GT4_ICON_EXPORT
        void exportIcon(IDirect3DDevice9* d, int icon)
        {
            d->SetPixelShader(nullptr);
            d->SetVertexShader(nullptr);
            d->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
            d->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
            d->SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_DISABLE);
            if (!prizeNameFont)
                fontCreate(d);
            d->SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
            d->SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_DIFFUSE);
            d->SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
            d->SetTextureStageState(0, D3DTSS_ALPHAARG2, D3DTA_DIFFUSE);
            d3dShopOverlay(d);
            if (icon == 0)
                purchaseKeyArt(d, 512, 384, 5, 1);
            else if (icon == 1)
                shopPriceMark(d, 512, 512, 16, true);
            else if (icon == 9)
            {
                shopStrokeTried = true;
                shopPriceMark(d, 512, 512, 16, false);
            }
            else if (icon == 2)
                shopDollar(d, 512, 512, 384);
            else if (icon == 3 || icon == 4)
            {
                cursorFeedback = icon == 4 ? 1 : 0;
                cursor(d, 256, 128, 20, 1);
            }
            else if (icon == 5)
            {
                const int indices[]{0, 1, 2, 0, 2, 3};
                ScreenVertex vertices[6]{};
                for (int i = 0; i < 6; ++i)
                {
                    const auto p = cursorOutline[size_t(indices[i])];
                    vertices[i] = {256 + p.x * 20, 128 + p.y * 20, 0, 1, color(0x080A07, .35f), 0, 0};
                }
                d->DrawPrimitiveUP(D3DPT_TRIANGLELIST, 2, vertices, sizeof(ScreenVertex));
            }
            else if (icon == 6)
                marker(d, 512, 512, 32, 1);
            else if (icon == 7)
                monitorNextIcon(d, 512, 512, 96, 1);
            else if (icon == 8)
            {
                ScreenVertex points[26]{};
                points[0] = {512, 512, 0, 1, 0xffffffff, 0, 0};
                for (size_t j = 0; j <= 24; ++j)
                {
                    const float a = float(j) * 2 * pi / 24;
                    points[j + 1] = {512 + 320 * std::cos(a), 512 + 320 * std::sin(a), 0, 1, 0xffffffff, 0, 0};
                }
                d->DrawPrimitiveUP(D3DPT_TRIANGLEFAN, 24, points, sizeof(ScreenVertex));
            }
        }
        void exportButtonArtwork(IDirect3DDevice9* d, int index)
        {
            d->SetPixelShader(nullptr);
            d->SetVertexShader(nullptr);
            d->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
            d->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
            d->SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
            d->SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_DIFFUSE);
            d->SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
            d->SetTextureStageState(0, D3DTSS_ALPHAARG2, D3DTA_DIFFUSE);
            d->SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_DISABLE);
            d3dShopOverlay(d);
            if (index == 2 || index == 3)
                purchaseButtonBackground(d, {0, 0, 384, 64}, 64.f / 38.16f, index == 3, 1);
            else if (index >= 4 && index < 8)
                monitorStepArrow(d, {0, 0, 80, 64}, 3.2f, index % 2, index < 6 ? -1 : 1);
            else if (index >= 8 && index < 12)
                selectorButton(d, {0, 0, 80, 64}, 3.2f, index % 2, index >= 10, 1);
            else if (index == 12 || index == 13)
            {
                const auto& ramp = index == 13 ? monitorOrange : monitorArrowGray;
                for (size_t band = 0; band < ramp.size(); ++band)
                    rect(d, 0, 64.f * band / ramp.size(), 16, 64.f / ramp.size() + .1f, color(ramp[band]));
            }
            else if (index == 14)
                shopWashBack(d, 512, 384, 16);
            else if (index == 15)
                prizeButtonBackground(d, {0, 0, 384, 64}, 64.f / .034f, 1);
        }
        void exportCoinComparison(IDirect3DDevice9* d)
        {
            shopPriceMark(d, 160, 90, 2, true);
            text(d, "$", 160, 56, 62, color(0xFF9500), true, 0, textStyle(true));
            assert(pngIcon(d, L"price-coin.png", {416.5f, 26.5f, 128, 128}, 1));
            assert(pngCurrency(d, 480, 56, 62, 0xFF9500));
            shopDollar(d, 160, 230, 24);
            text(d, "$", 160, 230 - 24 * .94f, 24 * 1.63f, color(0x281405), true, 0, true);
            assert(pngIcon(d, L"account-coin.png", {448.5f, 198.5f, 64, 64}, 1));
            assert(pngCurrency(d, 480, 230 - 24 * .94f, 24 * 1.63f, 0x281405));
        }
        std::vector<uint8_t> exportCurrency(unsigned& width, unsigned& height)
        {
            width = unsigned(prizeNameWidths['$' - 32]) + 1;
            height = unsigned(prizeFontCell);
            std::vector<uint8_t> pixels(size_t(width) * height * 4);
            D3DLOCKED_RECT lock{};
            assert(SUCCEEDED(prizeNameFont->LockRect(0, &lock, nullptr, D3DLOCK_READONLY)));
            for (unsigned y = 0; y < height; ++y)
                std::memcpy(pixels.data() + size_t(y) * width * 4,
                            static_cast<uint8_t*>(lock.pBits) + y * lock.Pitch + ('$' - 32) * prizeFontCell * 4,
                            width * 4);
            prizeNameFont->UnlockRect(0);
            return pixels;
        }
#endif
