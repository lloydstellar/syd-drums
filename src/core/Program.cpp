#include "Program.h"

#include <cstring>
#include <fstream>
#include <iterator>

namespace syd
{
uint16_t crc16(const uint8_t* data, size_t size, uint16_t crc)
{
    for (size_t i = 0; i < size; ++i)
    {
        crc ^= uint16_t(data[i] << 8);
        for (int b = 0; b < 8; ++b)
            crc = (crc & 0x8000) ? uint16_t((crc << 1) ^ 0x1021) : uint16_t(crc << 1);
    }
    return crc;
}

uint32_t crc32(const uint8_t* data, size_t size)
{
    uint32_t crc = 0xFFFFFFFFu;
    for (size_t i = 0; i < size; ++i)
    {
        crc ^= data[i];
        for (int b = 0; b < 8; ++b)
            crc = (crc & 1) ? (crc >> 1) ^ 0xEDB88320u : crc >> 1;
    }
    return ~crc;
}

uint32_t readBits(const uint8_t* record, int offset, int width)
{
    uint32_t x = 0;
    for (int b = 0; b < width; ++b)
    {
        const int bit = offset + b;
        x = (x << 1) | ((record[bit >> 3] >> (7 - (bit & 7))) & 1u);
    }
    return x;
}

void writeBits(uint8_t* record, int offset, int width, uint32_t value)
{
    for (int b = 0; b < width; ++b)
    {
        const int bit = offset + b;
        const uint8_t mask = uint8_t(0x80 >> (bit & 7));
        if ((value >> (width - 1 - b)) & 1u)
            record[bit >> 3] |= mask;
        else
            record[bit >> 3] &= uint8_t(~mask);
    }
}

ChannelParams decodeRecord(const uint8_t* record, std::vector<std::string>* warnings)
{
    ChannelParams p;
    for (const auto& info : paramTable())
    {
        int value = int(readBits(record, info.bitOffset, info.bitWidth));
        if (info.id == Param::ToneWave)
        {
            const int index = waveIndexFromCode(value);
            if (index < 0)
            {
                if (warnings)
                    warnings->push_back("tone_wave: unknown wave code " + std::to_string(value) + ", using d1");
                p[info.id] = info.defaultValue;
            }
            else
                p[info.id] = index;
            continue;
        }
        if (value > info.maxValue)
        {
            if (warnings)
                warnings->push_back(std::string(info.key) + ": " + std::to_string(value) + " clamped to "
                                    + std::to_string(info.maxValue));
            value = info.maxValue;
        }
        p[info.id] = value;
    }
    return p;
}

void encodeRecord(const ChannelParams& p, uint8_t* record)
{
    std::memset(record, 0, kRecordSize);
    for (const auto& info : paramTable())
    {
        int value = p[info.id];
        if (info.id == Param::ToneWave)
            value = waveCodeFromIndex(value);
        if (value < 0)
            value = 0;
        if (value > int((1u << info.bitWidth) - 1))
            value = int((1u << info.bitWidth) - 1);
        writeBits(record, info.bitOffset, info.bitWidth, uint32_t(value));
    }
}

namespace
{
constexpr size_t kPayloadOffset = 24;
constexpr size_t kPayloadSize = 175;
constexpr size_t kRecordOffset = kPayloadOffset + 5; // channel k at 29 + 28k

uint32_t le32(const uint8_t* p) { return uint32_t(p[0]) | uint32_t(p[1]) << 8 | uint32_t(p[2]) << 16 | uint32_t(p[3]) << 24; }
uint16_t le16(const uint8_t* p) { return uint16_t(p[0] | p[1] << 8); }
void put32(uint8_t* p, uint32_t v)
{
    for (int i = 0; i < 4; ++i)
        p[i] = uint8_t(v >> (8 * i));
}
void put16(uint8_t* p, uint16_t v)
{
    p[0] = uint8_t(v);
    p[1] = uint8_t(v >> 8);
}

std::vector<uint8_t> readFile(const std::string& path, bool& ok)
{
    std::ifstream f(path, std::ios::binary);
    ok = bool(f);
    if (!ok)
        return {};
    return std::vector<uint8_t>((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
}
} // namespace

ProgramResult parseNd2p(const uint8_t* data, size_t size)
{
    ProgramResult r;
    if (size != kNd2pSize)
    {
        r.error = "not a program: size " + std::to_string(size) + ", expected 201 bytes";
        return r;
    }
    if (std::memcmp(data, "CBIN", 4) != 0 || std::memcmp(data + 8, "nd2p", 4) != 0)
    {
        r.error = "not a program: missing CBIN/nd2p header";
        return r;
    }
    if (le32(data + 4) != 0)
    {
        r.error = "unknown container version " + std::to_string(le32(data + 4));
        return r;
    }
    const uint32_t format = le32(data + 20);
    if (format != 3)
        r.warnings.push_back("program format version " + std::to_string(format) + ", expected 3");

    r.program.bank = le16(data + 12);
    r.program.index = le16(data + 14);
    if (r.program.index > 49)
        r.warnings.push_back("program index " + std::to_string(r.program.index) + " out of range 0..49");

    r.fileCrcOk = crc16(data, 199) == le16(data + 199);
    r.payloadCrcOk = crc16(data + kPayloadOffset, 173) == le16(data + kPayloadOffset + 173);
    if (!r.fileCrcOk)
        r.warnings.push_back("file CRC mismatch");
    if (!r.payloadCrcOk)
        r.warnings.push_back("payload CRC mismatch");

    for (int k = 0; k < kNumChannels; ++k)
    {
        std::vector<std::string> w;
        r.program.channels[size_t(k)] = decodeRecord(data + kRecordOffset + kRecordSize * size_t(k), &w);
        for (auto& s : w)
            r.warnings.push_back("channel " + std::to_string(k + 1) + ": " + s);
    }
    r.ok = true;
    return r;
}

ProgramResult readNd2pFile(const std::string& path)
{
    bool ok = false;
    auto bytes = readFile(path, ok);
    if (!ok)
    {
        ProgramResult r;
        r.error = "cannot open " + path;
        return r;
    }
    return parseNd2p(bytes.data(), bytes.size());
}

std::vector<uint8_t> writeNd2p(const Program& program, int echoTempo)
{
    std::vector<uint8_t> f(kNd2pSize, 0);
    std::memcpy(f.data(), "CBIN", 4);
    put32(f.data() + 4, 0);
    std::memcpy(f.data() + 8, "nd2p", 4);
    put16(f.data() + 12, uint16_t(program.bank));
    put16(f.data() + 14, uint16_t(program.index));
    put32(f.data() + 20, 3);
    for (int k = 0; k < kNumChannels; ++k)
    {
        ChannelParams p = program.channels[size_t(k)];
        p[Param::EchoBpm] = echoTempo;
        encodeRecord(p, f.data() + kRecordOffset + kRecordSize * size_t(k));
    }
    put16(f.data() + kPayloadOffset + 173, crc16(f.data() + kPayloadOffset, 173));
    put16(f.data() + 199, crc16(f.data(), 199));
    return f;
}

// ZIP reading: only what an .nd2_bank needs. The central directory lists the entries; each
// entry's data follows its local header.
BankResult parseBank(const uint8_t* data, size_t size)
{
    BankResult r;
    // End of central directory record: signature 0x06054b50, at least 22 bytes from the end.
    // (searched backwards, past an archive comment of up to 65535 bytes)
    size_t eocd = size_t(-1);
    if (size >= 22)
    {
        const size_t stop = size > 22 + 65535 ? size - 22 - 65535 : 0;
        for (size_t i = size - 22 + 1; i-- > stop;)
            if (le32(data + i) == 0x06054b50u)
            {
                eocd = i;
                break;
            }
    }
    if (eocd == size_t(-1))
    {
        r.error = "not a ZIP archive";
        return r;
    }
    const int entries = le16(data + eocd + 10);
    const size_t cdOffset = le32(data + eocd + 16);
    if (entries > 50)
    {
        r.error = "bank has " + std::to_string(entries) + " entries, at most 50 allowed";
        return r;
    }

    size_t p = cdOffset;
    for (int e = 0; e < entries; ++e)
    {
        if (p + 46 > size || le32(data + p) != 0x02014b50u)
        {
            r.error = "damaged ZIP central directory";
            return r;
        }
        const int method = le16(data + p + 10);
        const uint32_t crc = le32(data + p + 16);
        const size_t compSize = le32(data + p + 20);
        const size_t nameLen = le16(data + p + 28);
        const size_t extraLen = le16(data + p + 30);
        const size_t commentLen = le16(data + p + 32);
        const size_t localOffset = le32(data + p + 42);
        if (p + 46 + nameLen > size)
        {
            r.error = "damaged ZIP central directory";
            return r;
        }
        const std::string name(reinterpret_cast<const char*>(data + p + 46), nameLen);
        p += 46 + nameLen + extraLen + commentLen;

        if (method != 0)
        {
            r.error = name + ": compressed entry, programs must be stored";
            return r;
        }
        if (localOffset + 30 > size || le32(data + localOffset) != 0x04034b50u)
        {
            r.error = name + ": damaged local header";
            return r;
        }
        const size_t dataOffset = localOffset + 30 + le16(data + localOffset + 26) + le16(data + localOffset + 28);
        if (dataOffset + compSize > size)
        {
            r.error = name + ": entry runs past the end of the archive";
            return r;
        }
        if (crc32(data + dataOffset, compSize) != crc)
            r.warnings.push_back(name + ": ZIP CRC mismatch");

        ProgramResult pr = parseNd2p(data + dataOffset, compSize);
        if (!pr.ok)
        {
            r.warnings.push_back(name + ": " + pr.error + ", skipped");
            continue;
        }
        const int slot = pr.program.index;
        if (slot < 0 || slot > 49)
        {
            r.warnings.push_back(name + ": program index " + std::to_string(slot) + " out of range, skipped");
            continue;
        }
        if (r.present[size_t(slot)])
            r.warnings.push_back(name + ": slot " + std::to_string(slot) + " used twice, later entry wins");
        for (auto& w : pr.warnings)
            r.warnings.push_back(name + ": " + w);
        r.present[size_t(slot)] = true;
        r.programs[size_t(slot)] = std::move(pr);
    }
    r.ok = true;
    return r;
}

BankResult readBankFile(const std::string& path)
{
    bool ok = false;
    auto bytes = readFile(path, ok);
    if (!ok)
    {
        BankResult r;
        r.error = "cannot open " + path;
        return r;
    }
    return parseBank(bytes.data(), bytes.size());
}
} // namespace syd
