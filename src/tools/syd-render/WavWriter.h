#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace syd
{
// Writes interleaved stereo 32-bit PCM. WAV headers only hold integer rates, so the engine rate
// 38,085.9375 Hz is written as 38086 Hz and the exact rate goes into an INFO comment.
bool writeWav32(const std::string& path, const std::vector<int32_t>& interleaved, int headerRate,
                const std::string& comment);
// Interleaved stereo 32-bit float (--rate renders, which may go above full scale).
bool writeWavFloat(const std::string& path, const std::vector<float>& interleaved, int rate, const std::string& comment);
} // namespace syd
