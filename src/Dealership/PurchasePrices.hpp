#pragma once
#include "../Variants.hpp"
#include <limits>
namespace gt4
{
    struct PurchasePrices
    {
        struct Rule
        {
            ExclusionConfig model;
            int value;
            int source = 0;
        };
        std::vector<Rule> rules;
        static bool parse(std::wstring text, int& value)
        {
            const auto begin = text.find_first_not_of(L" \t\r\n");
            if (begin == std::wstring::npos)
                return false;
            text = text.substr(begin, text.find_last_not_of(L" \t\r\n") - begin + 1);
            int64_t total = 0;
            unsigned group = 0;
            bool comma = false;
            for (wchar_t c : text)
            {
                if (c == L',')
                {
                    if (!group || (!comma && group > 3) || (comma && group != 3))
                        return false;
                    comma = true;
                    group = 0;
                    continue;
                }
                if (c < L'0' || c > L'9')
                    return false;
                total = total * 10 + c - L'0';
                ++group;
                if (total > std::numeric_limits<int>::max())
                    return false;
            }
            if (!group || (comma && group != 3))
                return false;
            value = int(total);
            return true;
        }
        void append(const std::filesystem::path& path, int source = 0)
        {
            std::vector<wchar_t> sections(65536);
            const DWORD n = GetPrivateProfileSectionNamesW(sections.data(), DWORD(sections.size()), path.c_str());
            if (n >= sections.size() - 2)
                return;
            for (const wchar_t* section = sections.data(); *section; section += wcslen(section) + 1)
            {
                std::wstring w(section);
                if (std::any_of(w.begin(), w.end(),
                                [](wchar_t c)
                                {
                                    return c > 127;
                                }))
                    continue;
                ExclusionConfig token;
                parseModelTokens(std::string(w.begin(), w.end()), token);
                if (token.ids.size() + token.names.size() != 1)
                    continue;
                wchar_t text[128]{};
                const auto count = GetPrivateProfileStringW(section, L"Prize", L"", text, 128, path.c_str());
                int price = 0;
                if (count < 127 && parse(text, price))
                    rules.push_back({std::move(token), price, source});
            }
        }
        void load(const std::filesystem::path& path)
        {
            rules.clear();
            append(path);
        }
        void load(const std::filesystem::path& vanilla, const std::filesystem::path& addon)
        {
            rules.clear();
            append(addon, 1);
            append(vanilla);
        }
        int resolve(const Entry& e, int fallback) const
        {
            for (int source : {1, 0})
            {
                for (const auto& r : rules)
                    if (r.source == source && r.model.ids.count(e.id))
                        return r.value;
                for (const auto& r : rules)
                    if (r.source == source && variantMatches(r.model, e))
                        return r.value;
            }
            return fallback;
        }
    };
    inline PurchasePrices purchasePrices;
}
