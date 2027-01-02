#pragma once
#include "MusicInput.hpp"
#include <mmsystem.h>
#include <cmath>
#include <atomic>
#include <future>
#include <memory>
#include <string>

namespace gt4
{
    // Keep the scan, ordering and shortcut resolution owned by the SA 1.0 user radio manager
    inline int scannedTrackCount()
    {
        if ((uintptr_t)GetModuleHandleW(nullptr) != 0x400000) return 0;
        const auto manager = reinterpret_cast<const unsigned char*>(0xB6B970);
        return manager[4] && *reinterpret_cast<const uintptr_t*>(manager)
                   ? *reinterpret_cast<const unsigned short*>(manager + 6) : 0;
    }

    inline std::wstring nextRadioFile()
    {
        if (!scannedTrackCount())
            return {};
        void* manager = reinterpret_cast<void*>(0xB6B970);
        const int id = reinterpret_cast<int(__thiscall*)(void*)>(0x4F3250)(manager);
        if (id < 0 || id >= scannedTrackCount())
            return {};
        auto path = reinterpret_cast<char*(__thiscall*)(void*, int)>(0x4F3050)(manager, id);
        if (!path)
            return {};
        wchar_t file[MAX_PATH * 2]{};
        const int length = MultiByteToWideChar(CP_ACP, 0, path, -1, file, int(std::size(file)));
        reinterpret_cast<void(__cdecl*)(void*)>(0x8214BD)(path);
        return length > 1 ? file : L"";
    }

    // The two long recordings cannot fit in the 32-bit showroom's in-memory music buffers
    class MusicStream
    {
        std::atomic<bool> cancel{false};
        std::atomic<long> level{-10000};
        std::future<bool> task;
        int current = 0;
        int attempts = 0;
        bool fallback = false;

        template<class T> using MediaPtr = std::unique_ptr<T, ReleaseMedia<T>>;

        struct Queue
        {
            HWAVEOUT device = nullptr;
            WAVEHDR slots[5]{};
            std::vector<short> data[5];
            unsigned index = 0;
            bool paused = false;

            ~Queue()
            {
                if (!device) return;
                waveOutReset(device);
                for (auto& slot : slots)
                    if (slot.dwFlags & WHDR_PREPARED)
                        waveOutUnprepareHeader(device, &slot, sizeof slot);
                waveOutClose(device);
            }

            bool wait(WAVEHDR& slot, const std::atomic<bool>& quit, const std::atomic<long>& level)
            {
                while (!quit)
                {
                    if (paused != (level <= -10000))
                    {
                        paused = !paused;
                        if ((paused ? waveOutPause(device) : waveOutRestart(device)) != MMSYSERR_NOERROR)
                            return false;
                    }
                    if (!paused && !(slot.dwFlags & WHDR_INQUEUE)) return true;
                    Sleep(6);
                }
                return false;
            }

            bool push(const std::vector<short>& block, const std::atomic<bool>& quit, const std::atomic<long>& level)
            {
                auto& header = slots[index];
                if (!wait(header, quit, level)) return false;
                if ((header.dwFlags & WHDR_PREPARED) && waveOutUnprepareHeader(device,&header,sizeof header))
                    return false;
                auto& samples = data[index];
                samples.resize(block.size());
                float gain = std::pow(10.f, level.load()/2000.f);
                for (size_t i=0; i<block.size(); ++i)
                    samples[i] = short(block[i]*gain);
                header = {};
                header.lpData = reinterpret_cast<char*>(samples.data());
                header.dwBufferLength = DWORD(samples.size()*sizeof(short));
                index = (index+1)%std::size(slots);
                return !waveOutPrepareHeader(device,&header,sizeof header) && !waveOutWrite(device,&header,sizeof header);
            }
        };

        static bool render(const std::wstring& path, const std::atomic<bool>& quit, const std::atomic<long>& volume)
        {
            if (FAILED(MFStartup(MF_VERSION))) return false;
            struct Runtime { ~Runtime(){ MFShutdown(); } } runtime;
            IMFSourceReader* source = nullptr;
            if (FAILED(MFCreateSourceReaderFromURL(path.c_str(),nullptr,&source))) return false;
            MediaPtr<IMFSourceReader> reader(source);
            IMFMediaType* raw = nullptr;
            if (FAILED(MFCreateMediaType(&raw))) return false;
            MediaPtr<IMFMediaType> type(raw);
            constexpr DWORD audio = MF_SOURCE_READER_FIRST_AUDIO_STREAM;
            if (FAILED(type->SetGUID(MF_MT_MAJOR_TYPE,MFMediaType_Audio)) ||
                FAILED(type->SetGUID(MF_MT_SUBTYPE,MFAudioFormat_PCM)) ||
                FAILED(reader->SetCurrentMediaType(audio,nullptr,type.get())) ||
                FAILED(reader->GetCurrentMediaType(audio,&raw))) return false;
            MediaPtr<IMFMediaType> actual(raw);
            WAVEFORMATEX* format = nullptr;
            UINT32 size = 0;
            if (FAILED(MFCreateWaveFormatExFromMFMediaType(actual.get(),&format,&size))) return false;
            Queue queue;
            bool ok = format && format->wBitsPerSample==16 && format->nChannels<=2 && format->nChannels>0 &&
                      format->nBlockAlign==format->nChannels*2;
            const size_t chunk = ok ? (format->nSamplesPerSec/32)*format->nChannels : 0;
            if (ok && !quit)
                ok = waveOutOpen(&queue.device,WAVE_MAPPER,format,0,0,CALLBACK_NULL)==MMSYSERR_NOERROR;
            CoTaskMemFree(format);
            if (!ok || !chunk || quit) return false;
            std::vector<short> block;
            block.reserve(chunk);
            int empty = 0;
            bool played = false;
            while (!quit)
            {
                IMFSample* sample = nullptr;
                DWORD flags = 0;
                HRESULT result = reader->ReadSample(audio,0,nullptr,&flags,nullptr,&sample);
                MediaPtr<IMFSample> frame(sample);
                if (FAILED(result) || (flags & (MF_SOURCE_READERF_ERROR|MF_SOURCE_READERF_CURRENTMEDIATYPECHANGED)))
                    return false;
                if (frame)
                {
                    IMFMediaBuffer* buffer = nullptr;
                    if (FAILED(frame->ConvertToContiguousBuffer(&buffer))) return false;
                    MediaPtr<IMFMediaBuffer> pcm(buffer);
                    BYTE* bytes = nullptr;
                    DWORD length = 0;
                    if (FAILED(buffer->Lock(&bytes,nullptr,&length))) return false;
                    auto data = reinterpret_cast<const short*>(bytes);
                    size_t count = length/2;
                    while (count && !quit)
                    {
                        auto take = std::min(count,chunk-block.size());
                        block.insert(block.end(),data,data+take);
                        data += take;
                        count -= take;
                        if (block.size()==chunk)
                        {
                            if (!queue.push(block,quit,volume)){buffer->Unlock();return false;}
                            block.clear();
                            played = true;
                        }
                    }
                    buffer->Unlock();
                    empty = 0;
                }
                if (flags & MF_SOURCE_READERF_ENDOFSTREAM)
                {
                    if (!block.empty() && !queue.push(block,quit,volume)) return false;
                    for (auto& slot:queue.slots)
                        if (!queue.wait(slot,quit,volume)) return false;
                    return played || !block.empty();
                }
                if (++empty>100) return false;
            }
            return false;
        }

    public:
        ~MusicStream()
        {
            cancel = true;
            if (task.valid()) task.wait();
        }
        void clear()
        {
            cancel = true;
            level = -10000;
            current = attempts = 0;
            fallback = false;
        }
        void update(int selected, const std::wstring& folder, long volume)
        {
            if (selected != current)
            {
                clear();
                current = selected;
            }
            if (task.valid())
            {
                if (!cancel) level = volume;
                if (task.wait_for(std::chrono::milliseconds(0)) != std::future_status::ready)
                    return;
                bool ended = false;
                try { ended = task.get(); } catch (...) {}
                if (!cancel && !ended)
                {
                    if (selected != pursuitTrack || fallback || ++attempts >= scannedTrackCount())
                    {
                        if (selected == 2 || fallback) attempts = -1;
                        else fallback = true;
                    }
                }
                if (ended) attempts = 0;
            }
            if (!selected || volume <= -10000 || attempts < 0)
                return;
            std::wstring path;
            if (selected == pursuitTrack && !fallback)
            {
                path = nextRadioFile();
                if (path.empty()) fallback = true;
            }
            if (path.empty())
                path = assetPath(folder + (selected == lavenderTrack && !fallback ? L"track-PL.wav" : L"track-2.wav")).wstring();
            cancel = false;
            level = volume;
            try
            {
                task = std::async(std::launch::async, [this,path] {
                    if (FAILED(CoInitializeEx(nullptr, COINIT_MULTITHREADED))) return false;
                    bool result = render(path, cancel, level);
                    CoUninitialize();
                    return result;
                });
            }
            catch (...) { attempts = -1; }
        }
    };
}

