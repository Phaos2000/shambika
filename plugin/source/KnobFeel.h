// Modified 2026 by Phaos: new file, part of Shambika (based on eureka).

#pragma once

#include <juce_core/juce_core.h>

#include <algorithm>
#include <cmath>

// How knobs, bars and number cells answer a drag and the wheel, in both
// themes (docs/review/20-control-types-review.md, part 3). Distances are in
// editor pixels and are never multiplied by the size setting. A drag adds up
// movement as it happens and is clamped at each end.
namespace ambika_plugin::knob_feel
{
    enum class Kind
    {
        Slow,     // up to 18 values: 14 px per value
        Range,    // oscillator RANGE: 10 px per value
        Smooth,   // more than 18 values: 250 px for the full range
        LfoRate   // 15 synced divisions, a gap, then 128 free rates
    };

    inline constexpr int kSlowMaxValues = 18;
    inline constexpr float kSlowPixels = 14.0f;
    inline constexpr float kRangePixels = 10.0f;
    inline constexpr float kFullRangePixels = 250.0f;
    inline constexpr float kHoldPixels = 2.0f;
    inline constexpr float kNoHoldBelow = 8.0f;   // px per value under which there is no hold band
    // Movement a drag ignores before any value changes, on every control, so a
    // selecting click with hand jitter never edits (UA-017, user decision 2026-11-29).
    inline constexpr float kDeadPixels = 3.0f;
    inline constexpr float kFine = 5.0f;          // Shift: new movement this much finer
    inline constexpr int kLfoSynced = 15;         // LFO rate 0-14 are the synced divisions
    inline constexpr float kLfoGapPixels = 10.0f;
    inline constexpr double kWheelPauseMs = 300.0; // the LFO border stop, and a wheel gesture's length

    inline Kind kindOf (const juce::String& parameterId, int values)
    {
        if (parameterId.endsWith ("_rate") && parameterId.startsWith ("lfo") && values > kLfoSynced)
            return Kind::LfoRate;
        if (parameterId.endsWith ("_range"))
            return Kind::Range;
        return values <= kSlowMaxValues ? Kind::Slow : Kind::Smooth;
    }

    // Pixels per value of a uniform kind (the LFO free zone for LfoRate).
    inline float pixelsPerValue (Kind kind, int values)
    {
        switch (kind)
        {
            case Kind::Slow:   return kSlowPixels;
            case Kind::Range:  return kRangePixels;
            case Kind::Smooth: return kFullRangePixels / (float) std::max (1, values - 1);
            case Kind::LfoRate: break;
        }
        return kFullRangePixels / (float) std::max (1, values - kLfoSynced - 1);
    }

    inline float holdFor (float ppv) { return ppv < kNoHoldBelow ? 0.0f : std::min (kHoldPixels, ppv * 0.25f); }

    // One drag: begin() at the pressed value, then move() with each new
    // movement (positive = up / right); move() returns the value to show.
    class Drag
    {
    public:
        void begin (Kind k, int numValues, int startIndex)
        {
            kind = k;
            values = std::max (1, numValues);
            index = juce::jlimit (0, values - 1, startIndex);
            ppv = pixelsPerValue (kind, values);
            pos = centre (index);
            travel = 0.0f;
            live = false;
        }

        // The value was set from outside mid-drag (a double-click reset):
        // carry on from it, so later movement does not write the old value back.
        void restart (int startIndex)
        {
            index = juce::jlimit (0, values - 1, startIndex);
            pos = centre (index);
            travel = 0.0f;
            live = false;
        }

        int move (float pixels, bool shift)
        {
            if (! live)
            {
                travel += pixels;
                if (std::abs (travel) < kDeadPixels)
                    return index;
                live = true;
                pixels = travel - std::copysign (kDeadPixels, travel);
            }
            if (shift && (kind == Kind::Smooth || (kind == Kind::LfoRate && ! inSyncZone (index))))
                pixels /= std::max (1.0f, std::min (kFine, kSlowPixels / ppv));
            pos = juce::jlimit (centre (0), centre (values - 1), pos + pixels);
            const int up = indexAt (pos - holdOf (index + 1));
            const int down = indexAt (pos + holdOf (index) - 1.0e-3f);
            if (up > index)
                index = up;
            else if (down < index)
                index = down;
            return index;
        }

        int value() const { return index; }
        float position() const { return pos; }
        float length() const { return start (values); }

        // Where value i starts on the track, and the value at a point.
        float start (int i) const
        {
            if (kind != Kind::LfoRate)
                return (float) i * ppv;
            if (i <= kLfoSynced)
                return (float) i * kSlowPixels + (i == kLfoSynced ? kLfoGapPixels : 0.0f);
            return syncEnd() + (float) (i - kLfoSynced) * ppv;
        }
        int indexAt (float p) const
        {
            int i;
            if (kind != Kind::LfoRate)
                i = (int) std::floor (p / ppv);
            else if (p < syncEnd())
                i = std::min (kLfoSynced - 1, (int) std::floor (p / kSlowPixels));
            else
                i = kLfoSynced + (int) std::floor ((p - syncEnd()) / ppv);
            return juce::jlimit (0, values - 1, i);
        }

    private:
        float syncEnd() const { return (float) kLfoSynced * kSlowPixels + kLfoGapPixels; }
        float centre (int i) const { return 0.5f * (start (i) + start (i + 1)); }
        bool inSyncZone (int i) const { return kind == Kind::LfoRate && i < kLfoSynced; }
        // The hold band at the border below value i.
        float holdOf (int i) const
        {
            if (kind == Kind::LfoRate)
                return i <= kLfoSynced ? kHoldPixels : holdFor (ppv);
            return holdFor (ppv);
        }

        Kind kind = Kind::Slow;
        int values = 1, index = 0;
        float ppv = kSlowPixels, pos = 0.0f;
        float travel = 0.0f;  // movement so far, until it leaves the dead zone
        bool live = false;
    };

    // Values moved per wheel notch (Smooth: k, moving to the next multiple of k).
    inline int wheelStride (Kind kind, int values, bool shift)
    {
        if (shift || kind == Kind::Slow || kind == Kind::Range)
            return 1;
        if (kind == Kind::LfoRate)
            values -= kLfoSynced;
        return std::max (1, (int) std::lround ((double) (values - 1) / 32.0));
    }

    // The value after `notches` wheel notches from `index`. The LFO rate stops
    // at its synced/free border until the wheel has paused for kWheelPauseMs:
    // `lastNotchMs` is the time of the previous notch on this knob (updated).
    inline int wheelTarget (Kind kind, int values, int index, int notches, bool shift,
                            double nowMs, double& lastNotchMs)
    {
        const double sinceLast = nowMs - lastNotchMs;
        lastNotchMs = nowMs;
        if (notches == 0 || values < 2)
            return index;
        const int dir = notches > 0 ? 1 : -1;
        const bool lfo = kind == Kind::LfoRate;
        const int base = lfo && index >= kLfoSynced ? kLfoSynced : 0;
        if (lfo)
        {
            const bool atBorder = (dir > 0 && index == kLfoSynced - 1) || (dir < 0 && index == kLfoSynced);
            if (atBorder && sinceLast < kWheelPauseMs)
                return index;
            if (atBorder)
                return index + dir;
        }
        const int k = lfo && index < kLfoSynced ? 1 : wheelStride (kind, values, shift);
        int i = index - base;
        for (int n = 0; n < std::abs (notches); ++n)
            i = dir > 0 ? (i / k + 1) * k : ((i + k - 1) / k - 1) * k;
        int target = base + i;
        if (lfo)
            target = base == 0 ? std::min (target, kLfoSynced - 1) : std::max (target, kLfoSynced);
        return juce::jlimit (0, values - 1, target);
    }

    // One host gesture for a burst of wheel notches: it stays open until
    // kWheelPauseMs after the last notch, and ends at once when anything else
    // is touched (end()) or the view goes (call end() from its destructor).
    template <typename Param>
    struct WheelBurst
    {
        Param* param = nullptr;
        double lastMs = 0.0;

        void touch (Param* p, double nowMs)
        {
            if (p != param)
            {
                end();
                param = p;
                if (param != nullptr)
                    param->beginChangeGesture();
            }
            lastMs = nowMs;
        }
        void end()
        {
            if (param != nullptr)
                param->endChangeGesture();
            param = nullptr;
        }
        void expire (double nowMs)
        {
            if (param != nullptr && nowMs - lastMs >= kWheelPauseMs)
                end();
        }
        ~WheelBurst() { end(); }
    };
}
