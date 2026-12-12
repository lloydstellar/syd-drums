#include "Tone.h"
#include "ToneMath.h"

namespace syd
{
fx::Acc ToneChannel::processTBridge() { return 0; }
void ToneChannel::tickTBridgeF2() {}
void ToneChannel::tickTBridgeF16() {}
void ToneChannel::hitTBridge(int32_t) {}
void ToneChannel::recomputeTBridge(int what) {}
fx::Acc ToneChannel::processRing() { return 0; }
void ToneChannel::tickRingF4() {}
void ToneChannel::hitRing(int32_t, ToneRandom&, int) {}
void ToneChannel::recomputeRing(int what) {}
} // namespace syd
