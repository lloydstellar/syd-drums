// The host parameters of Syd Drums and Syd Drums Single (docs/spec/parameters.md sections 3, 4
// and 5): identity, names, ranges, host list order and display text. Plain C++, no JUCE, so the
// tools and a later interface can use the same text.
#pragma once

#include "Params.h"

#include <array>
#include <string>
#include <string_view>
#include <vector>

namespace syd::host
{
// What a host parameter drives. Values 0..33 are the stored channel parameters (syd::Param).
enum Target : int
{
    kMute = 100,
    kSolo,
    kMasterLevel,
    kIndependentNoise,
    kEchoSync,
    kEchoTempo,
    kEchoDivision,
    kMasterCompressor, // master effects (decision 23), not part of the original
    kMasterDrive,
    kMasterCrunch,
    kMasterTransients,
};

struct ParamDef
{
    int target;            // syd::Param as int, or a Target above
    int slot;              // channel slot (numeric ID = 1000 * channel + slot), or the global ID
    std::string_view key;  // string ID: c<channel>_<key> for channel parameters, the key for globals
    std::string_view name; // full name; the host name is "<channel> <name>"
    std::string_view label;
    int maxValue;          // range 0..maxValue, step 1
    int defaultValue;
    bool list;             // stepped list parameter with names
    int version = 1;       // version hint: 1 for the parameters of the first release, higher for later ones
};

// The 35 channel parameters of one channel in host list order (section 5.3): the quick page
// first, then the rest of TONE, NOISE, CLICK/DIST/EQ, ECHO and OUTPUT.
const std::array<ParamDef, 35>& channelParams();

// The 5 global parameters in host list order (section 5.1).
const std::array<ParamDef, 5>& globalParams();

// The 4 master effect parameters (decision 23), global, in host list order: after channel 6
// (section 5.3), so the positions of the version 1 parameters stay as they were.
const std::array<ParamDef, 4>& masterParams();

// Value names of a list parameter (empty for a number parameter).
const std::vector<std::string>& listNames(int target);

// Other channel parameters the display of a value depends on.
struct DisplayContext
{
    int filterType = 0; // Noise Filter Freq depends on the filter type
    int noiseMode = 0;  // Noise Attack is a time (AD) or a rate (LFO, CLP)
    int distType = 0;   // Dist Amount shows a rate for S&H and RING
};

// Display text of a value (section 4), for example "C3 261.6 Hz", "499 ms", "T 20 / N 12".
std::string displayText(int target, int value, const DisplayContext& ctx = {});

// The value whose display text matches `text` (ignoring case and spaces); otherwise the leading
// number read as a stored value. Clamped to 0..maxValue.
int valueFromText(int target, int maxValue, std::string_view text, const DisplayContext& ctx = {});

// Formatting rules of section 4.
std::string formatTime(double seconds);
std::string formatHz(double hz);

// Engine-side timings and frequencies behind the display, in seconds or Hz.
double noiseDecaySeconds(int d);   // T_dec(d), also Tone Decay and the Dec Lo values
double noiseAttackSeconds(int a);  // T_att(a), AD mode
double lfoRateHz(int a);           // f_LFO(a), LFO and CLP modes
double bendTimeSeconds(int t);     // time constant of the bend envelope
double filterCutoffHz(int freq, int type);
double filterQ(int res);
double eqCentreHz(int f);
double echoBpm(int stored);
} // namespace syd::host
