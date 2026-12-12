// The re-trigger echo (docs/spec/echo.md): pending records and what happens when one is due.
// Timing lives in the engine; this file holds the two record stores:
//   EchoList  normal mode, exact due times on the frame grid (section 5)
//   EchoRing  reference mode, the original's ring of 256 with 16-bit tick due times (section 7)
#pragma once

#include <array>
#include <cstdint>
#include <vector>

namespace syd
{
// A repeat that is to start: channel, velocity (Q15) and pitch offset.
struct EchoTrigger
{
    int ch;
    int32_t vel;
    int32_t pitch;
};

// Echo parameters of a channel as the records read them when they are used.
struct EchoChannelParams
{
    int feedback = 0; // 0..29: 0..20 feedback mode, 21..29 REP1..9
    int amount = 0;   // 0..20
};

namespace echo
{
inline bool repeatMode(int feedback) { return feedback > 20; }
int32_t amountWord(int amount);
int bpm(int stored); // Echo Tempo stored 0..570 -> BPM
// Velocity and remaining count of the record a hit appends (section 4).
void recordForHit(int32_t v, int feedback, int32_t& vel, int32_t& rem);
// Processes a due record: returns true with `out` set when the channel is to be triggered, and
// sets `again` (with the new velocity / count in vel / rem) when the record is re-appended.
bool due(int ch, int32_t& vel, int32_t& rem, int32_t pitch, const EchoChannelParams& p, EchoTrigger& out, bool& again);
} // namespace echo

class EchoList
{
public:
    static constexpr size_t kCapacity = 256;

    struct Record
    {
        int ch;
        int32_t vel, rem, pitch;
        uint64_t due; // frame position, 32 fractional bits
    };

    EchoList()
    {
        list_.reserve(kCapacity);
        again_.reserve(kCapacity);
    }

    void append(const Record& r);
    void purge(int ch);
    bool anyDue(uint64_t now, int ch) const;
    // Processes all records due at `now` in append order; `interval` gives the re-append
    // interval (32 fractional bits) at the time of use. No allocation.
    template <typename Params, typename Interval, typename Fire>
    void process(uint64_t now, const Params& params, Interval interval, Fire fire)
    {
        size_t keep = 0;
        again_.clear();
        for (size_t i = 0; i < list_.size(); ++i)
        {
            Record r = list_[i];
            if (r.due > now)
            {
                list_[keep++] = r;
                continue;
            }
            EchoTrigger t {};
            bool more = false;
            if (echo::due(r.ch, r.vel, r.rem, r.pitch, params(r.ch), t, more))
                fire(t);
            if (more)
            {
                r.due += interval();
                again_.push_back(r);
            }
        }
        list_.resize(keep);
        for (auto& r : again_)
            append(r);
    }
    size_t size() const { return list_.size(); }
    const std::vector<Record>& records() const { return list_; }

private:
    std::vector<Record> list_, again_;
};

class EchoRing
{
public:
    struct Record
    {
        int ch = 6; // 6 = free
        int32_t rem = 0, pitch = 0, vel = 0;
        uint16_t due = 0;
    };

    void push(const Record& r)
    {
        ring_[wr_] = r;
        wr_ = uint8_t(wr_ + 1);
    }
    void purge(int ch);
    // One 400 Hz tick: looks at the record at the read position only.
    template <typename Params>
    bool tick(uint16_t t1, int interval, const Params& params, EchoTrigger& out)
    {
        Record r = ring_[rd_];
        if (r.ch == 6)
            return false;
        if (uint16_t(r.due - t1) < uint16_t(t1 - r.due))
            return false;
        ring_[rd_] = Record {};
        rd_ = uint8_t(rd_ + 1);
        bool again = false;
        const bool fire = echo::due(r.ch, r.vel, r.rem, r.pitch, params(r.ch), out, again);
        if (again)
        {
            r.due = uint16_t(t1 + interval);
            push(r);
        }
        return fire;
    }
    const Record& at(int i) const { return ring_[size_t(i)]; }
    int readPos() const { return rd_; }
    int writePos() const { return wr_; }

private:
    std::array<Record, 256> ring_ {};
    uint8_t wr_ = 0, rd_ = 0;
};
} // namespace syd
