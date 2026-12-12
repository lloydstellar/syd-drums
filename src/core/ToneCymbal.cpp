#include "Tone.h"
#include "ToneMath.h"

namespace syd
{
fx::Acc ToneChannel::processCymbal() { return 0; }
void ToneChannel::tickCymbalF4() {}
void ToneChannel::hitCymbal(int32_t) {}
void ToneChannel::recomputeCymbal(int what) {}
} // namespace syd
