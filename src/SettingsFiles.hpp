#pragma once
#include <filesystem>
#include <vector>
#include <windows.h>
namespace gt4
{
    inline bool migrateSettingsFiles(const std::filesystem::path& assets)
    {
        namespace fs = std::filesystem;
        std::error_code ec;
        const auto destination = assets / L"settings";
        fs::create_directories(destination, ec);
        if (ec)
            return false;
        bool ok = true;
        for (fs::directory_iterator it(assets, ec), end; !ec && it != end; it.increment(ec))
        {
            if (!it->is_regular_file(ec) || it->path().extension() != L".ini")
                continue;
            const auto old = it->path(), target = destination / old.filename();
            if (!fs::exists(target, ec))
            {
                fs::copy_file(old, target, fs::copy_options::none, ec);
                if (ec)
                {
                    ok = false;
                    ec.clear();
                    continue;
                }
                if (fs::file_size(old, ec) != fs::file_size(target, ec) || ec)
                {
                    ok = false;
                    ec.clear();
                    continue;
                }
            }
            else
            {
                std::vector<wchar_t> sections(65536), rows(65536);
                if (GetPrivateProfileSectionNamesW(sections.data(), DWORD(sections.size()), old.c_str()) >=
                    sections.size() - 2)
                {
                    ok = false;
                    continue;
                }
                bool merged = true;
                for (const wchar_t* section = sections.data(); *section && merged; section += wcslen(section) + 1)
                {
                    if (GetPrivateProfileSectionW(section, rows.data(), DWORD(rows.size()), old.c_str()) >=
                        rows.size() - 2)
                    {
                        merged = false;
                        break;
                    }
                    for (const wchar_t* row = rows.data(); *row; row += wcslen(row) + 1)
                    {
                        const std::wstring line(row);
                        const auto equal = line.find(L'=');
                        if (equal == std::wstring::npos)
                            continue;
                        const auto key = line.substr(0, equal), value = line.substr(equal + 1);
                        wchar_t existing[65536]{};
                        GetPrivateProfileStringW(section, key.c_str(), L"\x1", existing, 65536, target.c_str());
                        if (std::wstring(existing) == L"\x1")
                        {
                            if (!WritePrivateProfileStringW(section, key.c_str(), value.c_str(), target.c_str()))
                            {
                                merged = false;
                                break;
                            }
                            GetPrivateProfileStringW(section, key.c_str(), L"\x1", existing, 65536, target.c_str());
                            if (std::wstring(existing) != value)
                            {
                                merged = false;
                                break;
                            }
                        }
                    }
                }
                if (!merged)
                {
                    ok = false;
                    continue;
                }
            }
            fs::remove(old, ec);
            if (ec)
            {
                ok = false;
                ec.clear();
            }
        }
        return ok && !ec;
    }
}
