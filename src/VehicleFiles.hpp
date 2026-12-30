#pragma once
#include "ModelNames.hpp"
#include <filesystem>
#include <fstream>
#include <set>
#include <cstring>
#include <cstdint>
#include <sstream>
namespace gt4
{
    struct VehicleFiles
    {
        std::set<std::string> assets, audio, handling, gxt;
        bool complete = true;
        void directory(std::ifstream& file, uint32_t count)
        {
            if (count > 1000000)
            {
                complete = false;
                return;
            }
            for (uint32_t i = 0; i < count; ++i)
            {
                char row[32]{};
                if (!file.read(row, 32))
                {
                    complete = false;
                    break;
                }
                char name[25]{};
                std::memcpy(name, row + 8, 24);
                assets.insert(lowerName(name));
            }
        }
        void archive(const std::filesystem::path& path)
        {
            std::ifstream file(path, std::ios::binary);
            char header[4]{};
            uint32_t count = 0;
            if (file.read(header, 4) && std::memcmp(header, "VER2", 4) == 0 &&
                file.read(reinterpret_cast<char*>(&count), 4))
            {
                directory(file, count);
                return;
            }
            auto dir = path;
            dir.replace_extension(".dir");
            std::error_code ec;
            const auto bytes = std::filesystem::file_size(dir, ec);
            if (!ec && bytes % 32 == 0)
            {
                std::ifstream index(dir, std::ios::binary);
                directory(index, uint32_t(bytes / 32));
            }
        }
        void textFile(const std::filesystem::path& path)
        {
            std::ifstream input(path);
            std::string row;
            while (std::getline(input, row))
            {
                if (row.compare(0, 3, "\xEF\xBB\xBF") == 0)
                    row.erase(0, 3);
                row = trimName(row);
                if (row.empty() || row[0] == '#' || row[0] == ';')
                    continue;
                const auto split = row.find_first_of(" \t");
                if (split == std::string::npos)
                    continue;
                const auto value = trimName(row.substr(split));
                if (!value.empty())
                    gxt.insert(lowerName(row.substr(0, split)));
            }
        }
        void handlingFile(const std::filesystem::path& path)
        {
            std::error_code ec;
            const auto bytes = std::filesystem::file_size(path, ec);
            if (ec || bytes > 4 * 1024 * 1024)
                return;
            std::ifstream input(path);
            std::string row;
            while (std::getline(input, row))
            {
                row = trimName(row);
                if (row.empty() || row[0] == '#' || row[0] == ';' || row[0] == '$' || row[0] == '!' || row[0] == '%')
                    continue;
                std::replace(row.begin(), row.end(), ',', ' ');
                std::istringstream fields(row);
                std::string name;
                float numbers[7]{};
                if (!(fields >> name))
                    continue;
                bool valid = true;
                for (auto& n : numbers)
                    if (!(fields >> n))
                    {
                        valid = false;
                        break;
                    }
                if (valid && numbers[0] > 0 && numbers[1] > 0)
                    handling.insert(lowerName(name));
            }
        }
        static VehicleFiles scan(const std::filesystem::path& root)
        {
            VehicleFiles out;
            std::error_code ec;
            out.handlingFile(root / L"data/handling.cfg");
            for (const auto& start : {root / L"models", root / L"modloader"})
            {
                for (std::filesystem::recursive_directory_iterator
                         it(start, std::filesystem::directory_options::skip_permission_denied, ec),
                     end;
                     it != end; it.increment(ec))
                {
                    if (ec)
                    {
                        out.complete = false;
                        ec.clear();
                        continue;
                    }
                    if (!it->is_regular_file(ec))
                        continue;
                    const auto extension = lowerName(it->path().extension().u8string());
                    if (extension == ".dff" || extension == ".txd")
                        out.assets.insert(lowerName(it->path().filename().u8string()));
                    else if (extension == ".fxt")
                        out.textFile(it->path());
                    else if (extension == ".img")
                        out.archive(it->path());
                    else if (extension == ".txt" ||
                             (extension == ".cfg" &&
                              lowerName(it->path().filename().u8string()).find("handling") != std::string::npos))
                        out.handlingFile(it->path());
                }
            }
            std::ifstream audio(root / L"data/gtasa_vehicleAudioSettings.cfg");
            std::string row;
            while (std::getline(audio, row))
            {
                row = trimName(row);
                if (row.empty() || row[0] == '#' || row[0] == ';')
                    continue;
                std::istringstream fields(row);
                std::string name;
                int type;
                if (fields >> name >> type)
                    out.audio.insert(lowerName(name));
            }
            return out;
        }
    };
}
