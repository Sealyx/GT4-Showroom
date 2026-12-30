#pragma once
#include "../ModelNames.hpp"
#include <fstream>
#include <filesystem>
#include <map>
namespace gt4
{
    inline std::map<std::string, std::string> modelFonts;
    inline void readModelFonts(const std::filesystem::path& path)
    {
        modelFonts.clear();
        std::ifstream input(path);
        std::string line, section;
        while (std::getline(input, line))
        {
            if (line.compare(0, 3, "\xEF\xBB\xBF") == 0)
                line.erase(0, 3);
            line = trimName(line.substr(0, line.find_first_of(";#")));
            if (line.empty())
                continue;
            if (line.front() == '[' && line.back() == ']')
            {
                section = lowerName(trimName(line.substr(1, line.size() - 2)));
                continue;
            }
            const auto eq = line.find('=');
            if (eq != std::string::npos && lowerName(trimName(line.substr(0, eq))) == "font" && !section.empty())
            {
                int numeric = 0;
                if (decimalModelId(section, numeric))
                    section = std::to_string(numeric);
                modelFonts[section] = lowerName(trimName(line.substr(eq + 1)));
            }
        }
    }
    inline std::string modelFont(int id, const std::string& name, uint32_t key = 0)
    {
        auto it = modelFonts.find(std::to_string(id));
        if (it != modelFonts.end())
            return it->second;
        it = modelFonts.find(lowerName(name));
        if (it != modelFonts.end())
            return it->second;
        if (key)
            for (const auto& rule : modelFonts)
            {
                int numeric = 0;
                if (!decimalModelId(rule.first, numeric) && modelNameKey(rule.first) == key)
                    return rule.second;
            }
        return {};
    }
}
