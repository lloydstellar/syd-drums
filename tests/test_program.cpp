// .nd2p and .nd2_bank import/export (docs/spec/parameters.md section 7). All test data is
// generated here; nothing depends on files from the original instrument.

#include "Check.h"
#include "Program.h"

#include <algorithm>
#include <cstring>
#include <random>
#include <string>
#include <vector>

using namespace syd;

namespace
{
Program randomProgram(std::mt19937& rng, int index)
{
    Program p;
    p.bank = 3;
    p.index = index;
    for (auto& ch : p.channels)
        for (const auto& info : paramTable())
            ch[info.id] = int(rng() % uint32_t(info.maxValue + 1));
    return p;
}

void put16(std::vector<uint8_t>& v, uint16_t x)
{
    v.push_back(uint8_t(x));
    v.push_back(uint8_t(x >> 8));
}
void put32(std::vector<uint8_t>& v, uint32_t x)
{
    for (int i = 0; i < 4; ++i)
        v.push_back(uint8_t(x >> (8 * i)));
}

struct ZipEntry
{
    std::string name;
    std::vector<uint8_t> data;
    uint16_t method = 0; // 0 = stored
};

// A minimal ZIP writer for the tests: local headers, central directory, end record.
std::vector<uint8_t> makeZip(const std::vector<ZipEntry>& entries)
{
    std::vector<uint8_t> z, cd;
    for (const auto& e : entries)
    {
        const uint32_t offset = uint32_t(z.size());
        const uint32_t crc = crc32(e.data.data(), e.data.size());
        put32(z, 0x04034b50u);
        put16(z, 10);
        put16(z, 0);
        put16(z, e.method);
        put16(z, 0);
        put16(z, 0);
        put32(z, crc);
        put32(z, uint32_t(e.data.size()));
        put32(z, uint32_t(e.data.size()));
        put16(z, uint16_t(e.name.size()));
        put16(z, 0);
        z.insert(z.end(), e.name.begin(), e.name.end());
        z.insert(z.end(), e.data.begin(), e.data.end());

        put32(cd, 0x02014b50u);
        put16(cd, 20);
        put16(cd, 10);
        put16(cd, 0);
        put16(cd, e.method);
        put16(cd, 0);
        put16(cd, 0);
        put32(cd, crc);
        put32(cd, uint32_t(e.data.size()));
        put32(cd, uint32_t(e.data.size()));
        put16(cd, uint16_t(e.name.size()));
        put16(cd, 0);
        put16(cd, 0);
        put16(cd, 0);
        put16(cd, 0);
        put32(cd, 0);
        put32(cd, offset);
        cd.insert(cd.end(), e.name.begin(), e.name.end());
    }
    const uint32_t cdOffset = uint32_t(z.size());
    z.insert(z.end(), cd.begin(), cd.end());
    put32(z, 0x06054b50u);
    put16(z, 0);
    put16(z, 0);
    put16(z, uint16_t(entries.size()));
    put16(z, uint16_t(entries.size()));
    put32(z, uint32_t(cd.size()));
    put32(z, cdOffset);
    put16(z, 0);
    return z;
}

std::string entryName(int i)
{
    char buf[32];
    std::snprintf(buf, sizeof buf, "Program %03d.nd2p", i);
    return buf;
}
} // namespace

TEST(program_checksums)
{
    const char* s = "123456789";
    CHECK(crc16(reinterpret_cast<const uint8_t*>(s), 9) == 0x29B1, "CRC-16/CCITT-FALSE check value");
    CHECK(crc32(reinterpret_cast<const uint8_t*>(s), 9) == 0xCBF43926u, "CRC-32 check value");
}

TEST(program_bit_fields)
{
    uint8_t rec[kRecordSize] {};
    writeBits(rec, 200, 6, 40); // pan
    CHECK(rec[25] == 0xA0 && readBits(rec, 200, 6) == 40, "pan at bits 200..205: %02x", rec[25]);
    writeBits(rec, 2, 3, 5); // filter type: bits 2..4 of byte 0
    CHECK(rec[0] == 0x28, "filter type bits: %02x", rec[0]);
    writeBits(rec, 71, 10, 570); // echo_bpm crosses a byte boundary
    CHECK(readBits(rec, 71, 10) == 570, "echo_bpm");
    CHECK(readBits(rec, 200, 6) == 40 && readBits(rec, 2, 3) == 5, "neighbours untouched");

    // The fields cover exactly the used bits; the gaps listed in 7.3 stay zero.
    int used = 0;
    for (const auto& info : paramTable())
        used += info.bitWidth;
    CHECK(used == 224 - 2 - 6 - 2 - 3 - 5 - 3 - 18, "used bits %d", used);
}

TEST(program_record_round_trip)
{
    std::mt19937 rng(7);
    for (int i = 0; i < 200; ++i)
    {
        const Program p = randomProgram(rng, 0);
        uint8_t rec[kRecordSize];
        encodeRecord(p.channels[0], rec);
        std::vector<std::string> warnings;
        const ChannelParams back = decodeRecord(rec, &warnings);
        CHECK(back.v == p.channels[0].v && warnings.empty(), "round trip %d", i);
    }
    // Tone Wave is stored as the wave code: d1 (host index 26) is code 7, C3 (37) is code 34.
    ChannelParams cp;
    uint8_t rec[kRecordSize];
    encodeRecord(cp, rec);
    CHECK(readBits(rec, 102, 6) == 7, "default wave d1 = code 7");
    cp[Param::ToneWave] = 37;
    encodeRecord(cp, rec);
    CHECK(readBits(rec, 102, 6) == 34, "C3 = code 34");
}

TEST(program_nd2p_round_trip)
{
    std::mt19937 rng(11);
    const Program p = randomProgram(rng, 17);
    const auto bytes = writeNd2p(p, 123);
    CHECK(bytes.size() == kNd2pSize, "size");
    CHECK(std::memcmp(bytes.data(), "CBIN", 4) == 0 && std::memcmp(bytes.data() + 8, "nd2p", 4) == 0, "header");

    const ProgramResult r = parseNd2p(bytes.data(), bytes.size());
    CHECK(r.ok && r.fileCrcOk && r.payloadCrcOk && r.warnings.empty(), "clean parse: %s",
          r.warnings.empty() ? "" : r.warnings[0].c_str());
    CHECK(r.program.bank == 3 && r.program.index == 17, "bank/program index");
    CHECK(r.program.echoTempo() == 123, "echo tempo taken from channel 1");
    for (int c = 0; c < kNumChannels; ++c)
    {
        ChannelParams expect = p.channels[size_t(c)];
        expect[Param::EchoBpm] = 123; // export writes the kit tempo into every channel
        CHECK(r.program.channels[size_t(c)].v == expect.v, "channel %d", c + 1);
    }
}

TEST(program_nd2p_errors_and_warnings)
{
    std::mt19937 rng(13);
    auto bytes = writeNd2p(randomProgram(rng, 4), 90);

    auto bad = bytes;
    bad[60] ^= 0x01; // inside channel 2's record
    ProgramResult r = parseNd2p(bad.data(), bad.size());
    CHECK(r.ok && !r.fileCrcOk && !r.payloadCrcOk, "CRC mismatch is reported, file still loads");

    bad = bytes;
    CHECK(!parseNd2p(bad.data(), 200).ok, "wrong size rejected");
    bad[0] = 'X';
    CHECK(!parseNd2p(bad.data(), bad.size()).ok, "wrong magic rejected");

    // A value above its range is clamped and reported: level (91/6) = 63.
    Program p;
    auto f = writeNd2p(p, 90);
    writeBits(f.data() + 29, 91, 6, 63);
    r = parseNd2p(f.data(), f.size());
    CHECK(r.ok && r.program.channels[0][Param::Level] == 50 && !r.warnings.empty(), "level clamped");

    // Unknown wave code.
    f = writeNd2p(p, 90);
    writeBits(f.data() + 29 + 28, 102, 6, 45);
    r = parseNd2p(f.data(), f.size());
    CHECK(r.ok && r.program.channels[1][Param::ToneWave] == 26 && !r.warnings.empty(), "unknown wave code");
}

TEST(program_bank)
{
    std::mt19937 rng(17);
    std::vector<Program> progs;
    std::vector<ZipEntry> entries;
    for (int i = 0; i < 50; ++i)
        progs.push_back(randomProgram(rng, i));
    // Entries in a shuffled order and with names that do not match the header: the program
    // index inside each file decides the slot.
    std::vector<int> order(50);
    for (int i = 0; i < 50; ++i)
        order[size_t(i)] = i;
    std::shuffle(order.begin(), order.end(), rng);
    for (int i = 0; i < 50; ++i)
        entries.push_back({ entryName(i), writeNd2p(progs[size_t(order[size_t(i)])], 200) });

    auto zip = makeZip(entries);
    BankResult b = parseBank(zip.data(), zip.size());
    CHECK(b.ok && b.warnings.empty(), "bank parses: %s", b.ok ? "" : b.error.c_str());
    bool all = true;
    for (int s = 0; s < 50; ++s)
    {
        ChannelParams expect = progs[size_t(s)].channels[2];
        expect[Param::EchoBpm] = 200;
        all = all && b.present[size_t(s)] && b.programs[size_t(s)].program.index == s
              && b.programs[size_t(s)].program.channels[2].v == expect.v;
    }
    CHECK(all, "every slot holds the program with that index");

    // 51 entries are invalid.
    auto more = entries;
    more.push_back({ "extra.nd2p", writeNd2p(progs[0], 200) });
    zip = makeZip(more);
    CHECK(!parseBank(zip.data(), zip.size()).ok, "more than 50 entries rejected");

    // A compressed entry is invalid.
    auto comp = entries;
    comp[5].method = 8;
    zip = makeZip(comp);
    CHECK(!parseBank(zip.data(), zip.size()).ok, "compressed entry rejected");

    // A damaged entry is reported through the ZIP CRC and the program CRCs, and still loads.
    zip = makeZip(entries);
    const size_t firstData = 30 + entries[0].name.size();
    zip[firstData + 40] ^= 0x10;
    b = parseBank(zip.data(), zip.size());
    CHECK(b.ok && b.warnings.size() >= 2, "damaged entry reported (%zu warnings)", b.warnings.size());

    const char junk[] = "not a zip at all";
    CHECK(!parseBank(reinterpret_cast<const uint8_t*>(junk), sizeof junk).ok, "garbage rejected");
}
