#include "Tone.h"
#include "ToneMath.h"

namespace syd
{
fx::Acc ToneChannel::processFmChain() { return 0; }
fx::Acc ToneChannel::processFmStack() { return 0; }
void ToneChannel::tickFmF2() {}
void ToneChannel::hitFm(int32_t, ToneRandom&, int) {}
void ToneChannel::recomputeFm(int what) {}
} // namespace syd
