#pragma once
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <filesystem>
#include <string>
#include <array>
namespace gt4
{
    inline constexpr int maximumMusicTrack = 28;
    inline std::filesystem::path musicTrackFolder, checkedMusicFolder;
    inline std::array<bool, maximumMusicTrack + 1> musicTrackPresence{};
    inline uint64_t musicTrackCheckedAt = 0;
    inline void refreshMusicTracks()
    {
        musicTrackPresence.fill(false);
        checkedMusicFolder = musicTrackFolder;
        musicTrackCheckedAt = GetTickCount64();
        WIN32_FIND_DATAW data{};
        const auto pattern = (musicTrackFolder / L"track-*.wav").wstring();
        HANDLE found = FindFirstFileW(pattern.c_str(), &data);
        if (found == INVALID_HANDLE_VALUE)
            return;
        do
        {
            if (data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
                continue;
            std::wstring name = data.cFileName;
            for (auto& c : name)
                if (c >= L'A' && c <= L'Z')
                    c += L'a' - L'A';
            if (name.size() < 11 || name.compare(0, 6, L"track-") != 0 || name.substr(name.size() - 4) != L".wav")
                continue;
            int id = 0;
            bool valid = true;
            for (size_t i = 6; i < name.size() - 4; ++i)
            {
                if (name[i] < L'0' || name[i] > L'9')
                {
                    valid = false;
                    break;
                }
                id = id * 10 + name[i] - L'0';
                if (id > maximumMusicTrack)
                {
                    valid = false;
                    break;
                }
            }
            if (valid && id >= 1 && name == L"track-" + std::to_wstring(id) + L".wav")
                musicTrackPresence[size_t(id)] = true;
        } while (FindNextFileW(found, &data));
        FindClose(found);
    }
    inline bool musicTrackAvailable(int track)
    {
        if (musicTrackCheckedAt == 0 || checkedMusicFolder != musicTrackFolder ||
            GetTickCount64() - musicTrackCheckedAt > 2000)
            refreshMusicTracks();
        return track >= 1 && track <= maximumMusicTrack && musicTrackPresence[size_t(track)];
    }
    inline constexpr int lavenderTrack = 29, pursuitTrack = 30;
    inline bool streamTrack(int id)
    {
        return id == 2 || id == lavenderTrack || id == pursuitTrack;
    }
    inline int validatedMusicTrack(int track)
    {
        if (track == pursuitTrack || (track == lavenderTrack && GetFileAttributesW(
                (musicTrackFolder / L"track-PL.wav").c_str()) != INVALID_FILE_ATTRIBUTES))
            return track;
        return musicTrackAvailable(track) ? track : (musicTrackAvailable(2) ? 2 : 1);
    }
}
