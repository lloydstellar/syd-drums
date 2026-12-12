#include "Echo.h"

#include "Fixed.h"
#include "Tables.h"

namespace syd
{
namespace echo
{
int32_t amountWord(int amount) { return fx::lin(amount, 20, 1638); }

int bpm(int r)
{
    if (r <= 470)
        return r + 30;
    if (r <= 520)
        return 2 * r - 440;
    if (r <= 540)
        return 5 * r - 2000;
    return 10 * r - 4700;
}

void recordForHit(int32_t v, int feedback, int32_t& vel, int32_t& rem)
{
    if (repeatMode(feedback))
    {
        vel = v;
        rem = feedback - 20;
    }
    else
    {
        vel = fx::qmul(v, Tables::get().echoFeedback[size_t(feedback)]);
        rem = -1;
    }
}

bool due(int ch, int32_t& vel, int32_t& rem, int32_t pitch, const EchoChannelParams& p, EchoTrigger& out, bool& again)
{
    again = false;
    if (vel <= 519)
        return false;
    bool fire = false;
    const int32_t o = fx::qmul(vel, amountWord(p.amount));
    if (o > 0)
    {
        out = { ch, o, pitch };
        fire = true;
    }
    if (rem < 0)
    {
        // feedback mode; the factor is read now (a mode change would have purged the record)
        const int32_t fb = repeatMode(p.feedback) ? 0 : Tables::get().echoFeedback[size_t(p.feedback)];
        const int32_t v2 = int32_t((int64_t(fb) * vel) >> 15);
        if (v2 > 519)
        {
            vel = v2;
            again = true;
        }
    }
    else if (rem - 1 > 0)
    {
        rem -= 1;
        again = true;
    }
    return fire;
}
} // namespace echo

void EchoList::append(const Record& r)
{
    if (list_.size() >= kCapacity)
        list_.erase(list_.begin()); // the oldest pending record makes room (echo.md 5)
    list_.push_back(r);
}

void EchoList::purge(int ch)
{
    size_t keep = 0;
    for (size_t i = 0; i < list_.size(); ++i)
        if (list_[i].ch != ch)
            list_[keep++] = list_[i];
    list_.resize(keep);
}

bool EchoList::anyDue(uint64_t now, int ch) const
{
    for (auto& r : list_)
        if (r.ch == ch && r.due <= now && r.vel > 519)
            return true;
    return false;
}

void EchoRing::purge(int ch)
{
    for (auto& r : ring_)
        if (r.ch == ch)
        {
            r.pitch = 0;
            r.vel = 0;
            r.rem = -1;
        }
}
} // namespace syd
