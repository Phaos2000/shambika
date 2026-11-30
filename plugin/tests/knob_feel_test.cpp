// Modified 2026 by Phaos: new file, part of Shambika (based on eureka).
//
// The knob feel and wheel rules (source/KnobFeel.h) against the figures in
// docs/review/20-control-types-review.md, part 3.

#include <cstdio>
#include <cstdlib>

#include "KnobFeel.h"

using namespace ambika_plugin::knob_feel;

static int failures = 0;

#define CHECK(cond)                                                              \
    do {                                                                         \
        if (! (cond)) { std::printf ("FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond); ++failures; } \
    } while (0)

// Moves the drag one pixel at a time; returns the value after `pixels`.
static int dragBy (Drag& d, float pixels, bool shift = false)
{
    const float step = pixels > 0 ? 1.0f : -1.0f;
    for (int i = 0; i < (int) std::abs (pixels); ++i)
        d.move (step, shift);
    return d.value();
}

struct FakeParam
{
    int begins = 0, ends = 0;
    void beginChangeGesture() { ++begins; }
    void endChangeGesture() { ++ends; }
};

int main()
{
    // Kinds.
    CHECK (kindOf ("part_octave", 5) == Kind::Slow);
    CHECK (kindOf ("osc1_range", 49) == Kind::Range);
    CHECK (kindOf ("filter_cutoff", 128) == Kind::Smooth);
    CHECK (kindOf ("lfo1_rate", 143) == Kind::LfoRate);
    CHECK (kindOf ("unison", 18) == Kind::Slow);
    CHECK (kindOf ("x", 19) == Kind::Smooth);

    // Dead zone: the first 3 px of a drag change nothing (UA-017). Every
    // first move after begin() below adds those 3 px.
    {
        Drag d;
        d.begin (Kind::Range, 49, 24);
        CHECK (dragBy (d, 2) == 24);
        CHECK (dragBy (d, -4) == 24);  // back past the press: still within 3 px
        CHECK (dragBy (d, -9) == 23);  // 3 px dead, then 8 px down past the border (5 + 2)
        d.restart (30);
        CHECK (d.value() == 30);
        CHECK (dragBy (d, 2) == 30);   // restart() opens a new dead zone
        CHECK (dragBy (d, 8) == 31);   // 1 px to leave it, then 7 px up (5 + 2)
    }
    // Slow: 14 px per value, borders half a value from the start, 2 px hold.
    {
        Drag d;
        d.begin (Kind::Slow, 5, 2);
        CHECK (dragBy (d, 11) == 2);   // 7 px to the border, plus 2: not yet at 8
        CHECK (dragBy (d, 1) == 3);   // 9 px: changed
        CHECK (dragBy (d, -2) == 3);  // 7 px: back on the border, held
        CHECK (dragBy (d, -3) == 2);  // 4 px: 3 px before the border: changed back
        CHECK (dragBy (d, 100) == 4); // clamped at the top
        CHECK (dragBy (d, -9) == 3);  // reversing at the end acts at once (7 + 2)
        d.begin (Kind::Slow, 18, 0);
        CHECK (dragBy (d, 17 * 14 + 3) == 17); // 17 steps = 238 px
    }
    // Range: 10 px per value.
    {
        Drag d;
        d.begin (Kind::Range, 49, 24);
        CHECK (dragBy (d, 9) == 24);
        CHECK (dragBy (d, 1) == 25);  // 5 + 2
        CHECK (dragBy (d, 20) == 27);
    }
    // Smooth: 250 px for the full range, no hold band under 8 px per value.
    {
        Drag d;
        d.begin (Kind::Smooth, 128, 0);
        CHECK (dragBy (d, 253) == 127);
        d.begin (Kind::Smooth, 128, 64);
        CHECK (dragBy (d, 128) == 127);
        CHECK (dragBy (d, -125) == 63 || d.value() == 64);
        // Shift: 5 times finer, never slower than 14 px per value.
        d.begin (Kind::Smooth, 128, 0);
        const int fine = dragBy (d, 103, true);
        CHECK (fine >= 9 && fine <= 11);   // 100 / (5 * 1.97)
        d.begin (Kind::Smooth, 32, 0);     // 8.06 px per value: Shift finer by 1.74 only
        const int crush = dragBy (d, 143, true);
        CHECK (crush >= 9 && crush <= 10);
        CHECK (holdFor (250.0f / 127.0f) == 0.0f);
        CHECK (holdFor (8.06f) == 2.0f);
    }
    // LFO rate: 14 px per division, a 10 px gap, free over 250 px.
    {
        Drag d;
        d.begin (Kind::LfoRate, 143, 0);
        CHECK (dragBy (d, 14 * 14 + 3) == 14);
        CHECK (dragBy (d, 12) == 14);      // the gap
        CHECK (dragBy (d, 7) == 15);       // 2 px past the border at 220
        CHECK (d.length() > 465.0f && d.length() < 475.0f);
        d.begin (Kind::LfoRate, 143, 0);
        CHECK (dragBy (d, 103, true) == 7); // no fine mode in the synced zone
    }
    // Wheel.
    {
        double last = -1000.0;
        CHECK (wheelStride (Kind::Smooth, 128, false) == 4);
        CHECK (wheelStride (Kind::Smooth, 128, true) == 1);
        CHECK (wheelStride (Kind::Smooth, 32, false) == 1);
        CHECK (wheelStride (Kind::Slow, 5, false) == 1);
        CHECK (wheelTarget (Kind::Smooth, 128, 5, 1, false, 0, last) == 8);    // next multiple of 4
        CHECK (wheelTarget (Kind::Smooth, 128, 8, -1, false, 10, last) == 4);
        CHECK (wheelTarget (Kind::Smooth, 128, 126, 1, false, 20, last) == 127);
        CHECK (wheelTarget (Kind::Slow, 5, 4, 1, false, 30, last) == 4);       // stops at the end
        // LFO: synced 1 a notch; stops at the border until a 300 ms pause.
        last = -1000.0;
        CHECK (wheelTarget (Kind::LfoRate, 143, 13, 3, false, 0, last) == 14);
        CHECK (wheelTarget (Kind::LfoRate, 143, 14, 1, false, 100, last) == 14);
        CHECK (wheelTarget (Kind::LfoRate, 143, 14, 1, false, 350, last) == 14); // still within 300 ms of the last
        CHECK (wheelTarget (Kind::LfoRate, 143, 14, 1, false, 700, last) == 15); // paused: crosses
        CHECK (wheelTarget (Kind::LfoRate, 143, 15, 1, false, 710, last) == 19); // free: 4 a notch
        CHECK (wheelTarget (Kind::LfoRate, 143, 19, -2, false, 720, last) == 15);
        CHECK (wheelTarget (Kind::LfoRate, 143, 15, -1, false, 730, last) == 15);
        CHECK (wheelTarget (Kind::LfoRate, 143, 15, -1, false, 1100, last) == 14);
    }
    // Wheel bursts: one gesture until 300 ms after the last notch.
    {
        FakeParam a, b;
        {
            WheelBurst<FakeParam> w;
            w.touch (&a, 0);
            w.touch (&a, 100);
            w.expire (350);
            CHECK (a.begins == 1 && a.ends == 0);
            w.expire (400);
            CHECK (a.ends == 1);
            w.touch (&a, 500);
            w.touch (&b, 550);   // another control: the first gesture ends at once
            CHECK (a.begins == 2 && a.ends == 2 && b.begins == 1);
        }
        CHECK (b.ends == 1);     // the view went: the gesture ended
    }

    if (failures == 0)
        std::printf ("knob feel: all checks passed\n");
    return failures == 0 ? 0 : 1;
}
