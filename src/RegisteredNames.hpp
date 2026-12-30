#pragma once
#include "ModelNames.hpp"
#include <algorithm>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <map>
#include <sstream>

namespace gt4
{
    inline bool resolvedGxtDisplay(const char* display)
    {
        return display && *display && std::strcmp(display, "NULL") != 0;
    }

    class RegisteredNames
    {
        struct Row
        {
            uint32_t key = 0;
            std::string name, texture, handling, gxt, animation;
        };

        std::map<int, Row> rows;
        std::map<int, std::string> animations;

    public:
        void clear()
        {
            rows.clear();
            animations.clear();
        }

        void parse(std::istream& in, bool sectionsOnly = false)
        {
            std::string line;
            bool cars = false, mergedHandling = false, bareIDE = false;
            while (std::getline(in, line))
            {
                line = trimName(line.substr(0, line.find_first_of("#;")));
                auto folded = lowerName(line);
                if (!folded.empty() && folded.back() == ':')
                    folded = trimName(folded.substr(0, folded.size() - 1));
                if (sectionsOnly && (folded == "vehicles.ide" || folded == "vehicle.ide"))
                {
                    bareIDE = true;
                    cars = true;
                    mergedHandling = false;
                    continue;
                }
                if (sectionsOnly && (folded == "handling.cfg" || folded == "carcols.dat" || folded == "carmods.dat"))
                {
                    bareIDE = false;
                    cars = false;
                }
                if (bareIDE)
                {
                    std::string data = line;
                    std::replace(data.begin(), data.end(), ',', ' ');
                    std::istringstream prefix(data);
                    std::string number, name, texture, type, handling, gxt, animation;
                    int id = 0;
                    if (prefix >> number >> name >> texture >> type >> handling >> gxt >> animation)
                        if (decimalModelId(number, id) && (lowerName(type) == "car" || lowerName(type) == "mtruck" ||
                                                           lowerName(type) == "bike" || lowerName(type) == "bmx"))
                            animations[id] = lowerName(animation);
                }

                if (!folded.empty() && folded.front() == '[' && folded.back() == ']')
                {
                    cars = folded == "[vehicles.ide]" || folded == "[vehicle.ide]";
                    mergedHandling = sectionsOnly && folded == "[handling.cfg]";
                    continue;
                }
                if (folded == "cars")
                {
                    mergedHandling = false;
                    if (!sectionsOnly)
                    {
                        cars = true;
                    }
                    continue;
                }
                if (folded == "end")
                {
                    cars = false;
                    mergedHandling = false;
                    continue;
                }
                if (line.empty())
                {
                    continue;
                }
                std::replace(line.begin(), line.end(), ',', ' ');
                std::istringstream fields(line);
                std::string number, name;
                int id = 0;
                if (!(fields >> number >> name) || !decimalModelId(number, id) || name.empty() || name.size() > 96)
                {
                    continue;
                }
                if (!cars)
                {
                    // some merged text files mislabel IDE rows; require their complete native vehicle prefix
                    std::string texture, type;
                    if (!mergedHandling || !(fields >> texture >> type))
                    {
                        continue;
                    }
                    const auto kind = lowerName(type);
                    const bool vehicle = kind == "car" || kind == "mtruck" || kind == "quad" || kind == "bike" ||
                                         kind == "bmx" || kind == "boat" || kind == "train" || kind == "plane" ||
                                         kind == "heli" || kind == "trailer" || kind == "f_heli" || kind == "f_plane";
                    if (!vehicle || texture.empty() || texture.size() > 96 ||
                        !std::all_of(texture.begin(), texture.end(),
                                     [](unsigned char c)
                                     {
                                         return std::isalnum(c) || c == '_' || c == '-';
                                     }))
                    {
                        continue;
                    }
                }
                if (!std::all_of(name.begin(), name.end(),
                                 [](unsigned char c)
                                 {
                                     return std::isalnum(c) || c == '_' || c == '-';
                                 }))
                {
                    continue;
                }
                std::istringstream registration(line);
                std::string numberAgain, nameAgain, texture, type, handling, gxt, animation;
                registration >> numberAgain >> nameAgain >> texture >> type >> handling >> gxt >> animation;
                rows[id] = {modelNameKey(name), name, texture, handling, gxt, animation};
                animations[id] = lowerName(animation);
            }
        }

        void load(const std::filesystem::path& file, bool sectionsOnly = false)
        {
            std::ifstream stream(file);
            if (stream)
            {
                parse(stream, sectionsOnly);
            }
        }

        std::string find(int id, uint32_t key) const
        {
            const auto it = rows.find(id);
            return it != rows.end() && it->second.key == key ? it->second.name : std::string{};
        }

        std::string textureFor(int id) const
        {
            auto it = rows.find(id);
            return it == rows.end() ? std::string{} : it->second.texture;
        }
        std::string handlingFor(int id) const
        {
            auto it = rows.find(id);
            return it == rows.end() ? std::string{} : it->second.handling;
        }
        std::string gxtFor(int id) const
        {
            auto it = rows.find(id);
            return it == rows.end() ? std::string{} : it->second.gxt;
        }
        bool vanFor(int id) const
        {
            auto it = animations.find(id);
            return it != animations.end() && it->second == "van";
        }
        size_t size() const
        {
            return rows.size();
        }
    };

    inline RegisteredNames registeredNames;
}
