#include "Tone.h"
#include "ToneMath.h"

namespace syd
{
fx::Acc ToneChannel::processBank() { return 0; }
void ToneChannel::tickBankF2F4() {}
void ToneChannel::hitBank(int32_t, ToneRandom&, int) {}
void ToneChannel::recomputeBank(int what) {}
void ToneChannel::bankTimeWords() {}
} // namespace syd
