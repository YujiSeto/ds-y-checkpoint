#pragma once
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <vector>

namespace editors
{
    struct ValueMatch
    {
        uint32_t offset = 0;
        uint32_t value = 0;
    };

    class ValueSearch
    {
    public:
        static std::vector<ValueMatch> Find(const std::vector<uint8_t>& buf, uint32_t target, bool is32Bit, size_t maxResults = 64)
        {
            std::vector<ValueMatch> out;
            size_t step = is32Bit ? 4 : 2;
            if (buf.size() < step) return out;
            for (size_t off = 0; off + step <= buf.size(); off += step)
            {
                uint32_t val = ReadAt(buf, off, is32Bit);
                if (val == target)
                {
                    out.push_back({static_cast<uint32_t>(off), val});
                    if (out.size() >= maxResults) break;
                }
            }
            return out;
        }

        static uint32_t ReadAt(const std::vector<uint8_t>& buf, size_t off, bool is32Bit)
        {
            if (is32Bit && off + 4 <= buf.size())
            {
                uint32_t v = 0;
                std::memcpy(&v, buf.data() + off, 4);
                return v;
            }
            if (!is32Bit && off + 2 <= buf.size())
            {
                uint16_t v = 0;
                std::memcpy(&v, buf.data() + off, 2);
                return v;
            }
            return 0;
        }

        static bool WriteAt(std::vector<uint8_t>& buf, size_t off, uint32_t val, bool is32Bit)
        {
            if (is32Bit && off + 4 <= buf.size())
            {
                std::memcpy(buf.data() + off, &val, 4);
                return true;
            }
            if (!is32Bit && off + 2 <= buf.size())
            {
                uint16_t v16 = static_cast<uint16_t>(val & 0xFFFFu);
                std::memcpy(buf.data() + off, &v16, 2);
                return true;
            }
            return false;
        }
    };
}
