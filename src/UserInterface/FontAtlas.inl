        void fontAtlas(IDirect3DDevice9* d, IDirect3DTexture9*& atlas, std::array<float, 96>& advances,
                       PrivateFont& asset, int em = 29, int cell = 64, const wchar_t* systemFamily = nullptr,
                       bool highDensity = true, int gutter = 0)
        {
            if (atlas)
            {
                return;
            }
            D3DCAPS9 caps{};
            d->GetDeviceCaps(&caps);
            const int samples = highDensity && cell <= 128 && caps.MaxTextureWidth >= UINT(cell * 32) &&
                                        caps.MaxTextureHeight >= UINT(cell * 12)
                                    ? 2
                                    : 1;
            const int rasterCell = cell * samples;
            const int w = rasterCell * 16, h = rasterCell * 6;
            HDC dc = CreateCompatibleDC(nullptr);
            if (!dc)
            {
                return;
            }
            BITMAPINFO bi{};
            bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
            bi.bmiHeader.biWidth = w;
            bi.bmiHeader.biHeight = -h;
            bi.bmiHeader.biPlanes = 1;
            bi.bmiHeader.biBitCount = 32;
            bi.bmiHeader.biCompression = BI_RGB;
            void* pixels = nullptr;
            HBITMAP bitmap = CreateDIBSection(dc, &bi, DIB_RGB_COLORS, &pixels, nullptr, 0);
            if (!bitmap)
            {
                DeleteDC(dc);
                return;
            }
            auto old = SelectObject(dc, bitmap);
            HFONT f = systemFamily ? CreateFontW(-em * samples, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, ANSI_CHARSET,
                                                 OUT_TT_ONLY_PRECIS, CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY,
                                                 DEFAULT_PITCH | FF_ROMAN, systemFamily)
                                   : asset.createFont(dc, em * samples);
            if (!f)
            {
                SelectObject(dc, old);
                DeleteObject(bitmap);
                DeleteDC(dc);
                return;
            }
            auto oldFont = SelectObject(dc, f);
            TEXTMETRICW metrics{};
            if (!systemFamily && GetTextMetricsW(dc, &metrics))
            {
                const float ascent = float(metrics.tmAscent) / float(em * samples);
                if (&asset == &fontAsset)
                {
                    footerMainAscent = ascent;
                }
                else if (&asset == &prizeNameAsset)
                {
                    footerDescriptionAscent = ascent;
                }
            }
            SetTextColor(dc, RGB(255, 255, 255));
            SetBkColor(dc, RGB(0, 0, 0));
            std::memset(pixels, 0, size_t(w) * h * 4);
            for (int i = 0; i < 96; ++i)
            {
                char ch = char(i + 32);
                SIZE sz{};
                GetTextExtentPoint32A(dc, &ch, 1, &sz);
                advances[i] = float(sz.cx) / float(samples);
                TextOutA(dc, (i % 16) * rasterCell + gutter * samples, (i / 16) * rasterCell + gutter * samples, &ch,
                         1);
            }
            bool mipmaps = SUCCEEDED(
                d->CreateTexture(w, h, 0, D3DUSAGE_AUTOGENMIPMAP, D3DFMT_A8R8G8B8, D3DPOOL_MANAGED, &atlas, nullptr));
            if (!mipmaps)
            {
                d->CreateTexture(w, h, 1, 0, D3DFMT_A8R8G8B8, D3DPOOL_MANAGED, &atlas, nullptr);
            }
            if (atlas)
            {
                D3DLOCKED_RECT l{};
                if (SUCCEEDED(atlas->LockRect(0, &l, nullptr, 0)))
                {
                    for (int y = 0; y < h; ++y)
                    {
                        for (int x = 0; x < w; ++x)
                        {
                            const DWORD src = static_cast<DWORD*>(pixels)[size_t(y) * w + x];
                            const DWORD a = std::max({src & 255, (src >> 8) & 255, (src >> 16) & 255});
                            reinterpret_cast<DWORD*>(static_cast<uint8_t*>(l.pBits) + size_t(y) * l.Pitch)[x] =
                                (a << 24) | 0xFFFFFF;
                        }
                    }
                    atlas->UnlockRect(0);
                    if (mipmaps)
                    {
                        atlas->SetAutoGenFilterType(D3DTEXF_LINEAR);
                        atlas->GenerateMipSubLevels();
                    }
                }
                else
                {
                    atlas->Release();
                    atlas = nullptr;
                }
            }
            SelectObject(dc, oldFont);
            SelectObject(dc, old);
            DeleteObject(f);
            DeleteObject(bitmap);
            DeleteDC(dc);
            if (!atlas && samples > 1)
            {
                fontAtlas(d, atlas, advances, asset, em, cell, systemFamily, false, gutter);
            }
        }

        void fontCreate(IDirect3DDevice9* d)
        {
            fontAtlas(d, font, widths, fontAsset);
            if (!titleFontAttempted && font)
            {
                titleFontAttempted = true;
                D3DCAPS9 caps{};
                d->GetDeviceCaps(&caps);
                if (caps.MaxTextureWidth >= 2560 && caps.MaxTextureHeight >= 960)
                {
                    titleFontEm = 80;
                    titleFontCell = 160;
                    fontAtlas(d, titleFont, titleWidths, fontAsset, titleFontEm, titleFontCell);
                }
                if (!titleFont)
                {
                    titleFontEm = 64;
                    titleFontCell = 128;
                    fontAtlas(d, titleFont, titleWidths, fontAsset, titleFontEm, titleFontCell);
                }
            }
            if (!prizeNameFont)
            {
                D3DCAPS9 caps{};
                d->GetDeviceCaps(&caps);
                prizeFontEm = caps.MaxTextureWidth >= 4096 && caps.MaxTextureHeight >= 1536 ? 192 : 96;
                prizeFontCell = prizeFontEm == 192 ? 256 : 128;
                fontAtlas(d, prizeNameFont, prizeNameWidths, prizeNameAsset, prizeFontEm, prizeFontCell);
                if (!prizeNameFont && prizeFontEm > 96)
                {
                    prizeFontEm = 96;
                    prizeFontCell = 128;
                    fontAtlas(d, prizeNameFont, prizeNameWidths, prizeNameAsset, prizeFontEm, prizeFontCell);
                }
            }
        }
