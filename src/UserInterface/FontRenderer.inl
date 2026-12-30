        bool loadFont(const std::wstring& file, const std::wstring& family)
        {
            if (font)
            {
                font->Release();
                font = nullptr;
            }
            releaseTitleFont();
            return fontAsset.load(file, family);
        }

        bool loadPrizeNameFont(const std::wstring& file, int weight = FW_BOLD)
        {
            if (prizeNameFont)
            {
                prizeNameFont->Release();
                prizeNameFont = nullptr;
            }
            return prizeNameAsset.load(file, L"Liberation Sans", weight);
        }

        bool loadInfoFont(const std::wstring& file)
        {
            if (infoFont)
            {
                infoFont->Release();
                infoFont = nullptr;
            }
            return infoAsset.load(file, L"Liberation Sans", FW_NORMAL);
        }

        TextStyle infoStyle(IDirect3DDevice9* device)
        {
            if (!infoFont && infoAsset.loaded())
            {
                fontAtlas(device, infoFont, infoWidths, infoAsset, 96, 128, nullptr, false);
            }
            return infoFont ? TextStyle{infoFont, infoWidths, 96, 128, 1.08f} : textStyle(true);
        }

        std::string fontReport(bool prize = false) const
        {
            return prize ? prizeNameAsset.diagnostic() : fontAsset.diagnostic();
        }

        static float textWidth(const std::string& source, float h, const TextStyle& style)
        {
            const auto& s = localized(source);
            if (needsUnicode(s))
            {
                return UnicodeText::measure(s) * h;
            }
            const auto& advances = style.advances;
            float w = 0;
            for (unsigned char c : s)
            {
                w += (c >= 32 && c < 128 ? advances[c - 32] : advances['?' - 32]) * h / style.em * style.widthScale;
            }
            return w;
        }

        static float fitted(const std::string& s, float h, float maxWidth, const TextStyle& style)
        {
            const float w = textWidth(s, h, style);
            return w > maxWidth ? h * maxWidth / w : h;
        }

        float textWidth(const std::string& s, float h, bool prize = false) const
        {
            return textWidth(s, h, textStyle(prize));
        }

        float fitted(const std::string& s, float h, float maxWidth, bool prize = false) const
        {
            return fitted(s, h, maxWidth, textStyle(prize));
        }

        void releaseTitleFont()
        {
            if (titleFont)
            {
                titleFont->Release();
                titleFont = nullptr;
            }
            titleFontAttempted = false;
        }
