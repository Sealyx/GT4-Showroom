#pragma once
#include "VehicleLogos.hpp"
#include <fstream>
#include <new>

namespace gt4
{
    class IconDictionary
    {
        IconDictionary* fallback = nullptr;
        std::vector<uint8_t> bytes;
        std::filesystem::path loaded;
        std::map<std::string, size_t> entries;
        static uint32_t u32(const uint8_t* p)
        {
            uint32_t value;
            std::memcpy(&value, p, 4);
            return value;
        }
        static unsigned u16(const uint8_t* p)
        {
            uint16_t value;
            std::memcpy(&value, p, 2);
            return value;
        }
        void open(const std::filesystem::path& file)
        {
            if (loaded == file)
                return;
            loaded = file;
            bytes.clear();
            entries.clear();
            std::error_code ec;
            const auto length = std::filesystem::file_size(file, ec);
            if (ec || length < 28 || length > 256 * 1024 * 1024)
                return;
            try
            {
                bytes.resize(size_t(length));
            }
            catch (const std::bad_alloc&)
            {
                return;
            }
            std::ifstream stream(file, std::ios::binary);
            if (!stream.read(reinterpret_cast<char*>(bytes.data()), std::streamsize(bytes.size())) ||
                u32(bytes.data()) != 0x16 || u32(bytes.data() + 4) != bytes.size() - 12)
            {
                bytes.clear();
                return;
            }
            for (size_t at = 12; at + 12 <= bytes.size();)
            {
                const auto* chunk = bytes.data() + at;
                const size_t size = u32(chunk + 4), end = at + 12 + size;
                if (end > bytes.size())
                {
                    entries.clear();
                    return;
                }
                if (u32(chunk) == 0x15 && size >= 104)
                {
                    const auto* header = chunk + 24;
                    if (u32(chunk + 12) == 1 && u32(chunk + 16) >= 92 && u32(chunk + 16) <= size - 12 &&
                        u32(header) == 9 && header[85] && std::memchr(header + 8, 0, 32))
                    {
                        const unsigned w = u16(header + 80), h = u16(header + 82);
                        const unsigned format = u32(header + 76);
                        const bool rgba = format == D3DFMT_A8R8G8B8 || format == D3DFMT_X8R8G8B8;
                        const bool bc1 = format == D3DFMT_DXT1;
                        const size_t length = rgba ? size_t(w) * h * 4 : size_t((w + 3) / 4) * ((h + 3) / 4) * 8;
                        if (w && h && w <= 4096 && h <= 4096 && (rgba || bc1) && length == u32(header + 88) &&
                            length <= u32(chunk + 16) - 92)
                            entries.emplace(reinterpret_cast<const char*>(header + 8), at + 24);
                    }
                }
                at = end;
            }
        }

        // Decode the top level because cursors and flags also need readable ARGB pixels
        static void decodeBC1(const uint8_t* block, unsigned w, unsigned h, uint32_t* output)
        {
            for (unsigned y = 0; y < h; y += 4)
            {
                for (unsigned x = 0; x < w; x += 4, block += 8)
                {
                    const unsigned a = u16(block), b = u16(block + 2);
                    const auto rgb = [](unsigned value)
                    {
                        return std::array<unsigned, 3>{(value & 31) * 255 / 31, ((value >> 5) & 63) * 255 / 63,
                                                       (value >> 11) * 255 / 31};
                    };
                    const auto first = rgb(a), second = rgb(b);
                    uint32_t colors[4]{0xff000000, 0xff000000, 0xff000000, a > b ? 0xff000000u : 0u};
                    for (unsigned channel = 0; channel < 3; ++channel)
                    {
                        const unsigned shift = channel * 8, p = first[channel], q = second[channel];
                        colors[0] |= p << shift;
                        colors[1] |= q << shift;
                        colors[2] |= (a > b ? (2 * p + q) / 3 : (p + q) / 2) << shift;
                        if (a > b)
                            colors[3] |= ((p + 2 * q) / 3) << shift;
                    }
                    for (unsigned j = 0; j < 4 && y + j < h; ++j)
                        for (unsigned i = 0; i < 4 && x + i < w; ++i)
                            output[(y + j) * w + x + i] = colors[(block[4 + j] >> (2 * i)) & 3];
                }
            }
        }

    public:
        void useFallback(IconDictionary& icons)
        {
            fallback = &icons;
        }

        bool missing(unsigned w, unsigned h, std::vector<uint32_t>& output)
        {
            auto& source = fallback ? *fallback : *this;
            const auto it = source.entries.find("no-texture");
            const auto* header = it == source.entries.end() ? nullptr : source.bytes.data() + it->second;
            const unsigned tw = header ? u16(header + 80) : 0, th = header ? u16(header + 82) : 0;
            std::vector<uint32_t> tile;
            try
            {
                output.resize(size_t(w) * h);
                if (header && u32(header + 76) == D3DFMT_DXT1)
                {
                    tile.resize(size_t(tw) * th);
                    decodeBC1(header + 92, tw, th, tile.data());
                }
            }
            catch (const std::bad_alloc&)
            {
                return false;
            }
            // Repeat the editable tile, keeping square checks on wide panels
            const unsigned period = std::max(2u, std::min(w, h) / (std::min(w, h) <= 256 ? 2 : 4));
            for (unsigned y = 0; y < h; ++y)
            {
                for (unsigned x = 0; x < w; ++x)
                {
                    const unsigned sample = (y % period * th / period) * tw + x % period * tw / period;
                    auto& pixel = output[size_t(y) * w + x];
                    if (!header)
                        pixel = ((x * 2 / period + y * 2 / period) & 1) ? 0xff000000u : 0xffff01edu;
                    else
                        pixel = tile.empty() ? u32(header + 92 + sample * 4) : tile[sample];
                }
            }
            return true;
        }

        void prime(const std::filesystem::path& file)
        {
            open(file);
        }

        void reset()
        {
            bytes.clear();
            entries.clear();
            loaded.clear();
        }
        bool pixels(const std::filesystem::path& file, const std::string& name, unsigned& width, unsigned& height,
                    std::vector<uint32_t>& output)
        {
            open(file);
            const auto found = entries.find(name);
            if (found == entries.end())
                return false;
            const auto* header = bytes.data() + found->second;
            width = u16(header + 80);
            height = u16(header + 82);
            try
            {
                output.resize(size_t(width) * height);
            }
            catch (const std::bad_alloc&)
            {
                return false;
            }
            if (u32(header + 76) == D3DFMT_DXT1)
                decodeBC1(header + 92, width, height, output.data());
            else
            {
                std::memcpy(output.data(), header + 92, output.size() * 4);
                if (u32(header + 76) == D3DFMT_X8R8G8B8)
                    for (auto& pixel : output)
                        pixel |= 0xff000000;
            }
            return true;
        }
        VehicleLogos::Image load(IDirect3DDevice9* device, const std::filesystem::path& file, const std::wstring& name)
        {
            const std::string key(name.begin(), name.end());
            VehicleLogos::Image image;
            if (!device)
                return image;
            unsigned w = 0, h = 0;
            std::vector<uint32_t> data;
            if (!pixels(file, key, w, h, data))
            {
                w = h = key.find("flag-") == 0 ? 128 : 256;
                if (key == "currency-dollar")
                {
                    w = 108;
                    h = 256;
                }
                else if (key == "purchase-key")
                {
                    h = 192;
                }
                if (file.filename() == L"tutorial.txd")
                {
                    w = 2048;
                    h = 1152;
                }
                else if (file.filename() == L"transfender.txd")
                {
                    w = 1024;
                    h = key == "logo" ? 156 : key == "stroke" ? 455 : 684;
                }
                else if (file.filename() == L"studios.txd")
                {
                    w = 1024;
                    h = 512;
                }
                if (!missing(w, h, data))
                    return image;
            }
            return upload(device, w, h, data);
        }

        VehicleLogos::Image placeholder(IDirect3DDevice9* device, unsigned w, unsigned h)
        {
            std::vector<uint32_t> data;
            if (!missing(w, h, data))
                return {};
            return upload(device, w, h, data);
        }

    private:
        static VehicleLogos::Image upload(IDirect3DDevice9* device, unsigned w, unsigned h,
                                          const std::vector<uint32_t>& data)
        {
            VehicleLogos::Image image;
            if (FAILED(device->CreateTexture(w, h, 1, 0, D3DFMT_A8R8G8B8, D3DPOOL_MANAGED, &image.texture, nullptr)))
                return image;
            D3DLOCKED_RECT lock{};
            if (FAILED(image.texture->LockRect(0, &lock, nullptr, 0)))
            {
                image.texture->Release();
                return {};
            }
            for (unsigned y = 0; y < h; ++y)
                std::memcpy(static_cast<uint8_t*>(lock.pBits) + y * lock.Pitch, data.data() + size_t(y) * w, w * 4);
            image.texture->UnlockRect(0);
            image.width = w;
            image.height = h;
            return image;
        }
    };
}
