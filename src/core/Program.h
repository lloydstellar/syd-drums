// Import and export of the original's program formats (docs/spec/parameters.md section 7):
// .nd2p files (201 bytes, one program of six channel records) and .nd2_bank files (a ZIP
// archive of 50 stored .nd2p entries).
#pragma once

#include "Params.h"

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace syd
{
// CRC-16/CCITT-FALSE (poly 0x1021, init 0xFFFF, no reflection, no final XOR), parameters.md 7.4.
uint16_t crc16(const uint8_t* data, size_t size, uint16_t crc = 0xFFFF);

// CRC-32 as used by ZIP (reflected poly 0xEDB88320, init and final XOR 0xFFFFFFFF).
uint32_t crc32(const uint8_t* data, size_t size);

constexpr size_t kNd2pSize = 201;
constexpr size_t kRecordSize = 28;

// Bit field access in a 28-byte channel record: bit 0 is the MSB of byte 0, fields MSB first.
uint32_t readBits(const uint8_t* record, int offset, int width);
void writeBits(uint8_t* record, int offset, int width, uint32_t value);

// Decode / encode one channel record. decodeRecord clamps out-of-range values and appends a
// message per clamped field to `warnings`.
ChannelParams decodeRecord(const uint8_t* record, std::vector<std::string>* warnings = nullptr);
void encodeRecord(const ChannelParams& p, uint8_t* record);

struct Program
{
    int bank = 0;  // bank index from the file header
    int index = 0; // program index 0..49 from the file header
    std::array<ChannelParams, kNumChannels> channels;

    // The global echo tempo of a kit: channel 1's echo_bpm (decision 17).
    int echoTempo() const { return channels[0][Param::EchoBpm]; }
};

struct ProgramResult
{
    bool ok = false;          // false when the file is not a readable program at all
    bool fileCrcOk = false;   // CRC over bytes 0..198
    bool payloadCrcOk = false; // CRC over payload bytes 0..172
    std::string error;
    std::vector<std::string> warnings; // clamped values, CRC mismatches
    Program program;
};

ProgramResult parseNd2p(const uint8_t* data, size_t size);
ProgramResult readNd2pFile(const std::string& path);

// Export: writes the kit's echo tempo into echo_bpm of all six channels, both CRCs, format 3.
std::vector<uint8_t> writeNd2p(const Program& program, int echoTempo);

struct BankResult
{
    bool ok = false;
    std::string error;
    std::vector<std::string> warnings;
    std::array<bool, 50> present {}; // slot filled by a program
    std::array<ProgramResult, 50> programs;
};

// Reads an .nd2_bank archive. Entries must be stored (no compression); the program index in
// each file header decides its slot. More than 50 entries make the archive invalid.
BankResult parseBank(const uint8_t* data, size_t size);
BankResult readBankFile(const std::string& path);
} // namespace syd
