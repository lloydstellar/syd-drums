#include "WavWriter.h"

#include <cstdio>
#include <cstring>

namespace syd
{
namespace
{
// format 1: PCM, 3: IEEE float; 32-bit words either way
bool writeWords(const std::string& path, const std::vector<uint32_t>& lr, int rate, const std::string& comment, uint16_t format)
{
    FILE* f = std::fopen(path.c_str(), "wb");
    if (!f)
        return false;
    auto u32 = [&](uint32_t v) {
        const uint8_t b[4] = { uint8_t(v), uint8_t(v >> 8), uint8_t(v >> 16), uint8_t(v >> 24) };
        std::fwrite(b, 1, 4, f);
    };
    auto u16 = [&](uint16_t v) {
        const uint8_t b[2] = { uint8_t(v), uint8_t(v >> 8) };
        std::fwrite(b, 1, 2, f);
    };
    const uint32_t cmtLen = uint32_t(comment.size() + 1); // with the terminating NUL
    const uint32_t cmtPad = cmtLen + (cmtLen & 1);
    const uint32_t listLen = 4 + 8 + cmtPad;
    const uint32_t dataLen = uint32_t(lr.size() * 4);

    std::fwrite("RIFF", 1, 4, f);
    u32(4 + (8 + 16) + (8 + listLen) + (8 + dataLen));
    std::fwrite("WAVE", 1, 4, f);
    std::fwrite("fmt ", 1, 4, f);
    u32(16);
    u16(format);
    u16(2);
    u32(uint32_t(rate));
    u32(uint32_t(rate) * 8);
    u16(8);
    u16(32);
    std::fwrite("LIST", 1, 4, f);
    u32(listLen);
    std::fwrite("INFO", 1, 4, f);
    std::fwrite("ICMT", 1, 4, f);
    u32(cmtLen);
    std::fwrite(comment.c_str(), 1, cmtLen, f);
    if (cmtLen & 1)
        std::fputc(0, f);
    std::fwrite("data", 1, 4, f);
    u32(dataLen);
    for (uint32_t s : lr)
        u32(s);
    return std::fclose(f) == 0;
}
} // namespace

bool writeWav32(const std::string& path, const std::vector<int32_t>& lr, int rate, const std::string& comment)
{
    return writeWords(path, std::vector<uint32_t>(lr.begin(), lr.end()), rate, comment, 1);
}

bool writeWavFloat(const std::string& path, const std::vector<float>& lr, int rate, const std::string& comment)
{
    std::vector<uint32_t> words(lr.size());
    std::memcpy(words.data(), lr.data(), lr.size() * sizeof(float));
    return writeWords(path, words, rate, comment, 3);
}
} // namespace syd
